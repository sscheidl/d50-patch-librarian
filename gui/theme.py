"""Graphite and gold palette from the Kawai K5000 Library Editor, plus a light variant.

Use the colours as ``theme.NAME``: ``set_scheme`` replaces them at run time.
"""

from __future__ import annotations

import tkinter as tk
from tkinter import ttk

BACKGROUND = "#111317"
PANEL = "#171a20"
SURFACE = "#1d2128"
CARD = "#222730"
FIELD = "#101318"
BORDER = "#303640"
CONTROL_BORDER = "#3a414c"
HOVER = "#2a3039"
PRESSED = "#343c47"
TEXT = "#eef1f5"
MUTED = "#929aa7"
DISABLED = "#78818f"
GOLD = "#d7b36b"
ACCENT_TEXT = "#d7b36b"
GOLD_HOVER = "#e4c582"
GOLD_PRESSED = "#c5a05a"
INK = "#171717"
SELECTION = "#514229"
BLUE = "#8da6c4"
RED = "#f38b93"
WARNING_SURFACE = "#30281e"
# Reverb status fills on the dark theme (Bank Editor matrix and legend).
REVERB_FIXED = "#222730"
REVERB_AVAILABLE = "#1f2c23"
REVERB_MISSING = "#30281e"
REVERB_RESOLVED = "#1d2c2a"
REVERB_CONFLICT = "#3a2228"

DARK = {name: value for name, value in globals().items() if name.isupper()}
LIGHT = {
    "BACKGROUND": "#dfe2e7",
    "PANEL": "#f3f4f6",
    "SURFACE": "#e6e9ed",
    "CARD": "#ffffff",
    "FIELD": "#ffffff",
    "BORDER": "#c3c8d0",
    "CONTROL_BORDER": "#a3aab5",
    "HOVER": "#e3e7ec",
    "PRESSED": "#cdd3db",
    "TEXT": "#1b1e24",
    "MUTED": "#59616d",
    "DISABLED": "#858d99",
    "GOLD": "#c99a3c",
    "ACCENT_TEXT": "#7a5510",
    "GOLD_HOVER": "#d7ad57",
    "GOLD_PRESSED": "#b5862b",
    "INK": "#171717",
    "SELECTION": "#f5dfae",
    "BLUE": "#33597f",
    "RED": "#b3261e",
    "WARNING_SURFACE": "#f6e5cf",
    "REVERB_FIXED": "#ffffff",
    "REVERB_AVAILABLE": "#dcefe0",
    "REVERB_MISSING": "#f3dfc6",
    "REVERB_RESOLVED": "#d5ecea",
    "REVERB_CONFLICT": "#f6d3d6",
}
SCHEMES = {"dark": DARK, "light": LIGHT}
DEFAULT_SCHEME = "dark"
_scheme = DEFAULT_SCHEME


def scheme() -> str:
    return _scheme


def set_scheme(name: str) -> None:
    global _scheme
    _scheme = name if name in SCHEMES else DEFAULT_SCHEME
    globals().update(SCHEMES[_scheme])


def apply_theme(root: tk.Tk) -> ttk.Style:
    root.configure(background=BACKGROUND)
    # Tk defaults cover classic widgets used by the app and its dialogs.
    for widget, options in {
        "Toplevel": {"background": PANEL},
        "Frame": {"background": PANEL},
        "Label": {"background": PANEL, "foreground": TEXT},
        "Button": {
            "background": CARD, "foreground": TEXT, "activeBackground": HOVER,
            "activeForeground": TEXT, "disabledForeground": DISABLED,
            "highlightBackground": PANEL, "highlightColor": GOLD,
        },
        "Entry": {
            "background": FIELD, "foreground": TEXT, "insertBackground": TEXT,
            "selectBackground": GOLD, "selectForeground": INK,
            "highlightBackground": CONTROL_BORDER, "highlightColor": GOLD,
        },
        "Listbox": {
            "background": FIELD, "foreground": TEXT,
            "selectBackground": GOLD, "selectForeground": INK,
            "highlightBackground": CONTROL_BORDER, "highlightColor": GOLD,
        },
        "Text": {
            "background": FIELD, "foreground": TEXT, "insertBackground": TEXT,
            "selectBackground": GOLD, "selectForeground": INK,
            "highlightBackground": CONTROL_BORDER, "highlightColor": GOLD,
        },
        "Menu": {
            "background": SURFACE, "foreground": TEXT, "activeBackground": SELECTION,
            "activeForeground": TEXT, "disabledForeground": DISABLED,
        },
        "Scrollbar": {
            "background": PRESSED, "activeBackground": HOVER,
            "troughColor": FIELD, "highlightBackground": PANEL,
        },
    }.items():
        for option, color in options.items():
            root.option_add(f"*{widget}.{option}", color)

    style = ttk.Style(root)
    style.theme_use("clam")
    style.configure(
        ".", background=PANEL, foreground=TEXT, bordercolor=BORDER,
        lightcolor=PANEL, darkcolor=PANEL, troughcolor=FIELD,
        selectbackground=GOLD, selectforeground=INK, focuscolor=GOLD,
    )
    style.configure("TNotebook", background=BACKGROUND, bordercolor=BORDER)
    # clam gives the selected tab more padding than the others, so the tab row
    # jumped on every switch. Same padding and no expansion for every state.
    style.configure("TNotebook.Tab", background=SURFACE, padding=(10, 4))
    style.map(
        "TNotebook.Tab",
        background=[("selected", CARD), ("active", HOVER)],
        foreground=[("disabled", DISABLED), ("selected", ACCENT_TEXT), ("!selected", TEXT)],
        lightcolor=[("selected", GOLD)],
        padding=[("selected", (10, 4))],
        expand=[("selected", (0, 0, 0, 0))],
    )
    style.configure("TLabelframe", bordercolor=BORDER, borderwidth=1)
    style.configure("TLabelframe.Label", foreground=BLUE)
    style.configure("TSeparator", background=BORDER)

    style.configure("TButton", background=CARD, bordercolor=CONTROL_BORDER,
                    lightcolor=CARD, darkcolor=CARD)
    style.map(
        "TButton",
        background=[("disabled", SURFACE), ("pressed", PRESSED), ("active", HOVER)],
        foreground=[("disabled", DISABLED)],
        bordercolor=[("focus", GOLD), ("active", DISABLED)],
        lightcolor=[("pressed", PRESSED)],
        darkcolor=[("pressed", PRESSED)],
    )
    style.configure("Primary.TButton", background=GOLD, foreground=INK,
                    bordercolor=GOLD, lightcolor=GOLD, darkcolor=GOLD, focuscolor=INK)
    style.map(
        "Primary.TButton",
        background=[("disabled", SURFACE), ("pressed", GOLD_PRESSED), ("active", GOLD_HOVER)],
        bordercolor=[("disabled", CONTROL_BORDER), ("focus", TEXT), ("!disabled", GOLD)],
        lightcolor=[("disabled", SURFACE), ("!disabled", GOLD)],
        darkcolor=[("disabled", SURFACE), ("!disabled", GOLD)],
    )

    for name in ("TEntry", "TCombobox"):
        style.configure(name, background=CARD, fieldbackground=FIELD,
                        bordercolor=CONTROL_BORDER, insertcolor=TEXT, arrowcolor=TEXT)
        style.map(
            name,
            fieldbackground=[("disabled", PANEL), ("readonly", FIELD)],
            foreground=[("disabled", DISABLED), ("readonly", TEXT)],
            bordercolor=[("focus", GOLD)],
            lightcolor=[("focus", GOLD)],
        )
    style.configure("TScrollbar", background=PRESSED, arrowcolor=TEXT)
    style.map("TScrollbar", background=[("pressed", DISABLED), ("active", HOVER)])
    style.configure("Horizontal.TProgressbar", background=GOLD, troughcolor=FIELD)
    # By default the wheel silently changes the drop-down under the pointer, which
    # could switch the MIDI port or device ID right before a transfer.
    for sequence in ("<MouseWheel>", "<Shift-MouseWheel>"):
        root.unbind_class("TCombobox", sequence)
    return style
