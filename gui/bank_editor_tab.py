"""Three-pane Phase-2 bank editor composition."""

from __future__ import annotations

from collections.abc import Callable
import tkinter as tk
from tkinter import ttk

from app.i18n import tr
from domain.project import BankProject

from . import theme
from .bank_matrix import BankMatrix
from .patch_details import PatchDetails


class BankEditorTab(ttk.Frame):
    def __init__(
        self,
        master: tk.Misc,
        *,
        on_selection,
        on_activate,
        on_context,
        on_move,
        on_metadata,
        on_rename,
        on_save_single,
        on_preview,
        on_new_patch: Callable[[], None],
        on_import_singles: Callable[[], None],
        on_import_bank: Callable[[], None],
        on_take_reverbs: Callable[[], None],
    ) -> None:
        super().__init__(master, padding=8)
        self.columnconfigure(0, weight=0)
        self.columnconfigure(1, weight=1)
        self.columnconfigure(2, weight=0)
        self.rowconfigure(0, weight=1)

        source = ttk.LabelFrame(self, text=tr("Arbeitsbank / Quellen"), padding=10, width=230)
        source.grid(row=0, column=0, sticky="nsew", padx=(0, 8))
        source.grid_propagate(False)
        self.project_name_var = tk.StringVar(value=tr("Neue Bank"))
        self.patch_count_var = tk.StringVar(value=tr("0 belegt / 64"))
        self.reverb_var = tk.StringVar(value=tr("Reverb-Basis fehlt"))
        self.source_var = tk.StringVar(value=tr("Keine Quelldatei"))
        ttk.Label(source, textvariable=self.project_name_var, font=("Segoe UI Semibold", 13), wraplength=205).pack(
            anchor="w"
        )
        ttk.Label(source, textvariable=self.patch_count_var).pack(anchor="w", pady=(8, 0))
        ttk.Label(source, textvariable=self.reverb_var, wraplength=205).pack(anchor="w", pady=(4, 0))
        ttk.Label(source, textvariable=self.source_var, foreground=theme.MUTED, wraplength=205).pack(
            anchor="w", pady=(4, 14)
        )
        ttk.Separator(source).pack(fill="x", pady=4)
        ttk.Button(source, text=tr("Einzelpatches importieren…"), command=on_import_singles).pack(fill="x", pady=3)
        ttk.Button(source, text=tr("Patches aus Bank…"), command=on_import_bank).pack(fill="x", pady=3)
        ttk.Button(source, text=tr("Reverbs aus Bank…"), command=on_take_reverbs).pack(fill="x", pady=3)
        ttk.Button(source, text=tr("INIT SAW einsetzen"), command=on_new_patch).pack(fill="x", pady=(10, 3))
        ttk.Separator(source).pack(fill="x", pady=10)
        ttk.Label(source, text=tr("Reverbstatus"), font=("Segoe UI Semibold", 10)).pack(anchor="w")
        legend = (
            (
                theme.REVERB_FIXED,
                tr("Weiß: Reverb 1–16 fest" if theme.scheme() == "light" else "Grau: Reverb 1–16 fest"),
            ),
            (theme.REVERB_AVAILABLE, tr("Grün: Bank-Reverb vorhanden")),
            (theme.REVERB_MISSING, tr("Braun: Bank-Reverb fehlt")),
            (theme.REVERB_CONFLICT, tr("Rot: Reverbkonflikt")),
        )
        for color, text in legend:
            row = ttk.Frame(source)
            row.pack(fill="x", pady=1)
            tk.Label(row, background=color, width=2, relief="solid", borderwidth=1).pack(side="left")
            ttk.Label(row, text=text).pack(side="left", padx=(6, 0))
        ttk.Separator(source).pack(fill="x", pady=10)
        ttk.Label(
            source,
            text=(
                tr(
                    "Tipp:\nStrg/Shift = Mehrfachauswahl\n"
                    "Ziehen = Verschieben/Tauschen\nF2 = Umbenennen\nEntf = auf INIT SAW setzen"
                )
            ),
            foreground=theme.MUTED,
            justify="left",
        ).pack(anchor="w")

        matrix_container = ttk.LabelFrame(self, text=tr("64 Patchslots"), padding=4)
        matrix_container.grid(row=0, column=1, sticky="nsew")
        matrix_container.rowconfigure(0, weight=1)
        matrix_container.columnconfigure(0, weight=1)
        self.matrix = BankMatrix(
            matrix_container,
            on_selection=on_selection,
            on_activate=on_activate,
            on_context=on_context,
            on_move=on_move,
        )
        self.matrix.grid(row=0, column=0, sticky="nsew")

        self.details = PatchDetails(
            self,
            on_apply=on_metadata,
            on_rename=on_rename,
            on_save_single=on_save_single,
            on_preview=on_preview,
        )
        self.details.grid(row=0, column=2, sticky="nsew", padx=(8, 0))
        self.details.configure(width=330)
        self.details.grid_propagate(False)

    def refresh_summary(self, project: BankProject) -> None:
        self.project_name_var.set(project.label)
        self.patch_count_var.set(tr(
            "{occupied_count} belegt / {empty_count} leer",
            occupied_count=project.occupied_count,
            empty_count=project.empty_count,
        ))
        reverb_summary = (
            tr("Reverb-Basis 17–32 vollständig") if project.has_complete_reverbs else tr("Reverb-Basis 17–32 fehlt")
        )
        if project.reverb_conflict_count:
            reverb_summary += tr(
                " · {reverb_conflict_count} Konflikt(e)",
                reverb_conflict_count=project.reverb_conflict_count,
            )
        if project.reverb_missing_count:
            reverb_summary += tr(
                " · {reverb_missing_count} Quelle(n) unbekannt",
                reverb_missing_count=project.reverb_missing_count,
            )
        self.reverb_var.set(reverb_summary)
        self.source_var.set(project.source_bank_path or project.project_path or tr("Keine Quelldatei"))

    def set_midi_busy(self, busy: bool) -> None:
        self.details.set_midi_busy(busy)
