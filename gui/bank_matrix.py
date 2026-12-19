"""Keyboard- and mouse-operable 8×8 D-50 patch matrix."""

from __future__ import annotations

from collections.abc import Callable
import tkinter as tk
from tkinter import ttk

from app.i18n import tr
from domain.project import BankProject

from . import theme
from .reverb_display import present_reverb_status

SelectionCallback = Callable[[set[int]], None]
IndexCallback = Callable[[int], None]
MoveCallback = Callable[[int, int], None]


class BankMatrix(ttk.Frame):
    DRAG_THRESHOLD_PIXELS = 6
    WHEEL_NOTCH = 120

    def __init__(
        self,
        master: tk.Misc,
        *,
        on_selection: SelectionCallback,
        on_activate: IndexCallback,
        on_context: Callable[[int, int, int], None],
        on_move: MoveCallback,
    ) -> None:
        super().__init__(master, padding=4, takefocus=True)
        self.on_selection = on_selection
        self.on_activate = on_activate
        self.on_context = on_context
        self.on_move = on_move
        self.selected: set[int] = {0}
        self.anchor = 0
        self.drag_source: int | None = None
        self.drag_origin: tuple[int, int] | None = None
        self.drag_active = False
        self.drag_target: int | None = None
        self._occupied_indices: set[int] = set()
        self._wheel_delta = 0
        self.buttons: list[tk.Button] = []
        # A native Windows button draws no highlight ring, so each slot sits in a
        # frame whose background is the visible border (gold when selected).
        self.frames: list[tk.Frame] = []
        self._widget_indices: dict[tk.Misc, int] = {}

        for column in range(8):
            self.columnconfigure(column, weight=1, uniform="slots")
        for row in range(8):
            self.rowconfigure(row, weight=1, uniform="slots")
            for column in range(8):
                index = row * 8 + column
                frame = tk.Frame(self, background=theme.BORDER, borderwidth=0, highlightthickness=0)
                frame.grid(row=row, column=column, sticky="nsew", padx=2, pady=2)
                frame.rowconfigure(0, weight=1)
                frame.columnconfigure(0, weight=1)
                button = tk.Button(
                    frame,
                    text="",
                    font=("Segoe UI", 9),
                    anchor="nw",
                    justify="left",
                    wraplength=88,
                    relief=tk.FLAT,
                    borderwidth=0,
                    highlightthickness=0,
                    padx=7,
                    pady=6,
                    takefocus=True,
                )
                button.grid(row=0, column=0, sticky="nsew", padx=2, pady=2)
                button.bind("<ButtonPress-1>", lambda event, i=index: self._press(event, i))
                button.bind("<B1-Motion>", lambda event, i=index: self._motion(event, i))
                button.bind("<ButtonRelease-1>", lambda event, i=index: self._release(event, i))
                button.bind("<Double-Button-1>", lambda _event, i=index: self.on_activate(i))
                button.bind("<Button-3>", lambda event, i=index: self._context(event, i))
                self.buttons.append(button)
                self.frames.append(frame)
                self._widget_indices[button] = index
                self._widget_indices[frame] = index
        # The wheel and arrow keys only change the selection, never the bank or MIDI.
        for widget in (self, *self.buttons, *self.frames):
            widget.bind("<MouseWheel>", self._wheel)
            for key, row_step, column_step in (("Up", -1, 0), ("Down", 1, 0), ("Left", 0, -1), ("Right", 0, 1)):
                widget.bind(f"<{key}>", lambda _event, r=row_step, c=column_step: self._arrow(r, c))
                # "<Up>" alone would also catch Alt+Up, which moves the patch.
                widget.bind(f"<Alt-{key}>", lambda _event: None)

    def set_selection(self, indices: set[int] | list[int] | tuple[int, ...], *, notify: bool = True) -> None:
        normalized = {index for index in indices if 0 <= index < 64}
        self.selected = normalized or {0}
        self.anchor = min(self.selected)
        if notify:
            self.on_selection(set(self.selected))

    def _wheel(self, event: tk.Event) -> str:
        if self.drag_source is not None:
            return "break"
        # Touchpads report fractions of a notch; collect them.
        if self._wheel_delta * event.delta < 0:
            self._wheel_delta = 0
        self._wheel_delta += event.delta
        notches = int(self._wheel_delta / self.WHEEL_NOTCH)
        if notches:
            self._wheel_delta -= notches * self.WHEEL_NOTCH
            self._select_single(self.anchor - notches)
        return "break"

    def _arrow(self, row_step: int, column_step: int) -> str:
        row, column = divmod(self.anchor, 8)
        row, column = row + row_step, column + column_step
        if 0 <= row < 8 and 0 <= column < 8:
            self._select_single(row * 8 + column)
        return "break"

    def _select_single(self, index: int) -> None:
        index = max(0, min(63, index))
        if self.selected == {index}:
            return
        self.focus_set()
        self.anchor = index
        self.selected = {index}
        self.on_selection(set(self.selected))

    def select_all(self) -> None:
        self.selected = set(range(64))
        self.on_selection(set(self.selected))

    def _press(self, event: tk.Event, index: int) -> str:
        self.focus_set()
        ctrl = bool(event.state & 0x0004)
        shift = bool(event.state & 0x0001)
        if shift:
            start, end = sorted((self.anchor, index))
            self.selected = set(range(start, end + 1))
        elif ctrl:
            if index in self.selected and len(self.selected) > 1:
                self.selected.remove(index)
            else:
                self.selected.add(index)
            self.anchor = index
        else:
            self.selected = {index}
            self.anchor = index
        can_drag = len(self.selected) == 1 and index in self._occupied_indices
        self.drag_source = index if can_drag else None
        self.drag_origin = (event.x_root, event.y_root) if can_drag else None
        self.drag_active = False
        self._set_drag_target(None)
        self.on_selection(set(self.selected))
        return "break"

    def _motion(self, event: tk.Event, _index: int) -> str:
        if self.drag_source is None or self.drag_origin is None:
            return "break"
        delta_x = event.x_root - self.drag_origin[0]
        delta_y = event.y_root - self.drag_origin[1]
        if not self.drag_active and delta_x * delta_x + delta_y * delta_y < self.DRAG_THRESHOLD_PIXELS**2:
            return "break"
        self.drag_active = True
        target_widget = self.winfo_containing(event.x_root, event.y_root)
        target = self._index_for_widget(target_widget)
        self._set_drag_target(target if target != self.drag_source else None)
        return "break"

    def _release(self, event: tk.Event, index: int) -> str:
        target_widget = self.winfo_containing(event.x_root, event.y_root)
        target = self._index_for_widget(target_widget)
        source = self.drag_source
        active = self.drag_active
        self.drag_source = None
        self.drag_origin = None
        self.drag_active = False
        self._set_drag_target(None)
        if active and source is not None and target is not None and source != target:
            self.on_move(source, target)
        return "break"

    def _set_drag_target(self, index: int | None) -> None:
        if self.drag_target == index:
            return
        previous = self.drag_target
        self.drag_target = index
        # The slot frame is the visible border (a native Windows button draws no
        # highlight ring): blue for the drop target, gold when selected.
        if previous is not None:
            self.frames[previous].configure(background=theme.GOLD if previous in self.selected else theme.BORDER)
        if index is not None:
            self.frames[index].configure(background=theme.BLUE)

    def _index_for_widget(self, widget: tk.Misc | None) -> int | None:
        current = widget
        while current is not None:
            if current in self._widget_indices:
                return self._widget_indices[current]
            if current == self:
                break
            current = getattr(current, "master", None)
        return None

    def _context(self, event: tk.Event, index: int) -> str:
        if index not in self.selected:
            self.selected = {index}
            self.anchor = index
            self.on_selection(set(self.selected))
        self.on_context(index, event.x_root, event.y_root)
        return "break"

    def refresh(self, project: BankProject) -> None:
        self._occupied_indices = set(project.occupied_indices())
        for index, button in enumerate(self.buttons):
            slot = project.slots[index]
            row, column = divmod(index, 8)
            slot_label = f"{row + 1}-{column + 1}"
            if slot is None:
                text = tr("{slot_label}\n— leer —", slot_label=slot_label)
                background = theme.PANEL
                foreground = theme.MUTED
            else:
                presentation = present_reverb_status(slot.patch.reverb_status)
                text = (
                    f"{slot_label}  R{slot.patch.reverb_type:02d}{presentation.marker}\n"
                    f"{slot.patch.name or tr('(ohne Namen)')}"
                )
                background = presentation.background
                foreground = theme.TEXT
            selected = index in self.selected
            button.configure(
                text=text,
                background=theme.SELECTION if selected else background,
                activebackground=theme.SELECTION if selected else theme.HOVER,
                foreground=foreground,
                activeforeground=foreground,
            )
            if index == self.drag_target:
                frame_color = theme.BLUE
            else:
                frame_color = theme.GOLD if selected else theme.BORDER
            self.frames[index].configure(background=frame_color)
