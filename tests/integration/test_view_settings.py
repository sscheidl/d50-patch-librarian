from __future__ import annotations

import sys
import tkinter as tk

import pytest

from app import i18n
from app.settings import load_settings
from d50.bank_codec import parse_bank
from domain.project import BankProject
from gui import theme
from gui.main_window import MainWindow
from midi.operation_manager import MidiOperation

pytestmark = pytest.mark.skipif(sys.platform != "win32", reason="Windows desktop test")


@pytest.fixture
def app(monkeypatch, valid_bank_bytes: bytes, tk_root: tk.Tk):
    monkeypatch.setattr("gui.main_window.list_midi_output_ports", lambda: ("OUT A", "OUT B"))
    monkeypatch.setattr("gui.main_window.list_midi_input_ports", lambda: ("IN A", "IN B"))
    window = MainWindow(tk_root)
    window.editor.replace_project(BankProject.from_bank(parse_bank(valid_bank_bytes, label="View")))
    window.refresh("Test")
    tk_root.deiconify()
    tk_root.update()
    yield window
    tk_root.withdraw()
    tk_root.after_cancel(window._midi_poll_id)
    for child in tk_root.winfo_children():
        child.destroy()


def _switch(app: MainWindow, language: str, scheme: str) -> None:
    app.language_var.set(language)
    app.scheme_var.set(scheme)
    app._apply_view_settings()
    app.root.update()


def test_switching_keeps_work_and_inputs(app: MainWindow) -> None:
    app.editor.rename(3, "Changed")
    app.on_selection({3})
    app.bank_tab.details.category_var.set("Pad")
    app.bank_tab.details.notes.insert("1.0", "not applied yet")
    app.midi_tab.output_port_var.set("OUT B")
    app.midi_tab.input_port_var.set("IN A")
    app.midi_tab.device_id_var.set("05")
    app.diagnostics_tab.append("remember me")
    app.notebook.select(1)

    _switch(app, "en", "light")

    assert app.notebook.tab(2, "text") == "Diagnostics"
    assert app.bank_tab.reverb_var.get() == "Reverb set 17–32 complete"
    assert app.bank_tab.matrix.buttons[16].cget("background") == theme.LIGHT["REVERB_AVAILABLE"]
    menu = app.root.nametowidget(app.root.cget("menu"))
    assert menu.entrycget(1, "label") == "File"
    assert str(app.root.nametowidget(menu.entrycget(1, "menu")).cget("background")) == theme.LIGHT["SURFACE"]
    assert app.selection == {3} and app.bank_tab.matrix.selected == {3}
    assert app.bank_tab.details.draft() == ("Pad", "1", "not applied yet")
    assert app.midi_tab.selected_bank_settings() == ("OUT B", "IN A", 5)
    assert "remember me" in app.diagnostics_tab.text.get("1.0", "end")
    assert app.notebook.index("current") == 1
    assert app.editor.dirty
    app.undo()
    assert app.project.slots[3].patch.name == "Golden Patch 04"
    assert load_settings() == {"language": "en", "color_scheme": "light"}

    _switch(app, "de", "dark")
    assert app.notebook.tab(2, "text") == "Diagnose"
    assert app.bank_tab.matrix.buttons[16].cget("background") == theme.DARK["REVERB_AVAILABLE"]


def test_switching_keeps_the_window_size(app: MainWindow) -> None:
    app.root.geometry("1400x1000+40+20")
    app.root.update()
    before = app.root.geometry()
    for language, scheme in (("en", "light"), ("de", "light"), ("en", "dark"), ("de", "dark")):
        _switch(app, language, scheme)
        assert app.root.geometry() == before


def test_switching_is_refused_during_a_transfer(app: MainWindow) -> None:
    token = app.midi_operations.try_begin(MidiOperation.BANK_RECEIVE)
    tab = app.midi_tab
    _switch(app, "en", "light")
    assert (i18n.language(), theme.scheme()) == ("de", "dark")
    assert (app.language_var.get(), app.scheme_var.get()) == ("de", "dark")
    assert app.midi_tab is tab
    app.midi_operations.finish(token)


def test_wheel_and_arrows_only_move_the_selection(app: MainWindow) -> None:
    matrix = app.bank_tab.matrix
    before = [slot.patch.raw for slot in app.project.slots]
    matrix.set_selection({7}, notify=True)
    matrix.buttons[40].event_generate("<MouseWheel>", delta=-120)
    assert app.selection == {8}
    assert app.bank_tab.details.variables["name"].get() == "Golden Patch 09"
    matrix.buttons[40].event_generate("<MouseWheel>", delta=-60)
    assert app.selection == {8}
    matrix.buttons[40].event_generate("<MouseWheel>", delta=-60)
    assert app.selection == {9}
    matrix.event_generate("<MouseWheel>", delta=120 * 20)
    assert app.selection == {0}

    matrix.focus_force()
    app.root.update()
    for key, expected in (("Left", 0), ("Up", 0), ("Right", 1), ("Down", 9), ("Left", 8), ("Left", 8)):
        matrix.event_generate(f"<{key}>")
        assert app.selection == {expected}, key
    assert [slot.patch.raw for slot in app.project.slots] == before
    assert not app.editor.dirty
    assert not app.midi_operations.is_busy


def test_alt_arrow_still_moves_the_patch(app: MainWindow) -> None:
    matrix = app.bank_tab.matrix
    matrix.set_selection({0}, notify=True)
    for widget in (matrix, matrix.buttons[0]):
        widget.focus_force()
        app.root.update()
        widget.event_generate("<Alt-Right>")
        assert app.project.slots[1].patch.name == "Golden Patch 01"
        assert app.selection == {1}
        app.undo()
        matrix.set_selection({0}, notify=True)


def test_wheel_never_changes_midi_settings(app: MainWindow) -> None:
    tab = app.midi_tab
    app.notebook.select(1)
    app.root.update()
    tab.output_port_var.set("OUT A")
    for box in (tab.output_port_box, tab.input_port_box, tab.device_id_box, tab.preview_delay_box):
        before = box.get()
        box.event_generate("<MouseWheel>", delta=-120)
        app.root.update()
        assert box.get() == before


def test_shortcuts_work_with_caps_lock(app: MainWindow) -> None:
    app.bank_tab.matrix.focus_force()
    app.root.update()
    app.bank_tab.matrix.event_generate("<Control-A>")
    assert len(app.selection) == 64
