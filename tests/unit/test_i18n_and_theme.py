from __future__ import annotations

import ast
from pathlib import Path
import re
import string

import pytest

from app import i18n
from app.catalog_en import MESSAGES, UI
from app.settings import load_settings, save_settings, settings_path
from gui import theme

ROOT = Path(__file__).resolve().parents[2]


def _literals(node: ast.AST):
    """Yield whole string literals; placeholders of f-strings become a number."""
    inner = {
        id(child)
        for parent in ast.walk(node)
        if isinstance(parent, ast.JoinedStr)
        for child in ast.walk(parent)
        if child is not parent
    }
    for child in ast.walk(node):
        if id(child) in inner:
            continue
        if isinstance(child, ast.Constant) and isinstance(child.value, str):
            yield child.value
        elif isinstance(child, ast.JoinedStr):
            yield "".join(part.value if isinstance(part, ast.Constant) else "7" for part in child.values)


def _calls(directory: str, names: set[str]):
    for path in sorted((ROOT / directory).rglob("*.py")):
        for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
            if isinstance(node, ast.Call):
                name = node.func.id if isinstance(node.func, ast.Name) else getattr(node.func, "attr", "")
                if name in names or name.endswith("Error"):
                    yield path, node


def test_every_gui_text_has_an_english_version() -> None:
    missing = []
    for path, call in _calls("gui", {"tr"}):
        if getattr(call.func, "id", "") == "tr" and call.args:
            for text in _literals(call.args[0]):
                german = i18n.STRINGS.get(text, text)
                # Names such as "Undo" are the same in both languages.
                if german not in UI and german not in {"light", "D-50 Patch Librarian", "MIDI / Transfer", "Undo", "Redo"}:
                    missing.append((path.name, german))
    assert missing == []


def test_every_error_message_has_an_english_version() -> None:
    i18n.set_language("en")
    missing = []
    for directory in ("d50", "domain", "services", "midi"):
        for path, call in _calls(directory, {"ValidationIssue"}):
            for text in _literals(ast.Module(body=[ast.Expr(argument) for argument in call.args], type_ignores=[])):
                if " " in text.strip() and not text.startswith("D-50 address outside"):
                    if i18n.translate_message(text) == text:
                        missing.append((path.name, text))
    assert missing == []


def test_both_languages_use_the_same_placeholders() -> None:
    def fields(text: str) -> set[tuple[str, str | None, str | None]]:
        return {(name, spec, conversion) for _, name, spec, conversion in string.Formatter().parse(text) if name}

    for catalog in (UI, MESSAGES):
        for german, english in catalog.items():
            assert fields(german) == fields(english), german


def test_error_context_and_nested_messages_are_translated() -> None:
    i18n.set_language("en")
    assert i18n.translate_message("Patchname ist länger als 18 Zeichen") == "Patch name is longer than 18 characters"
    assert (
        i18n.translate_message("Keine vollständige D-50-Bank: Keine SysEx-Datei (Nachricht 3, Byte 17)")
        == "Not a full D-50 bank: Not a SysEx file (message 3, byte 17)"
    )
    assert i18n.translate_message("Unbekannter Text {x}") == "Unbekannter Text {x}"


def _contrast(first: str, second: str) -> float:
    def luminance(color: str) -> float:
        channels = [int(color[index : index + 2], 16) / 255 for index in (1, 3, 5)]
        linear = [value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4 for value in channels]
        return 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]

    high, low = sorted((luminance(first), luminance(second)), reverse=True)
    return (high + 0.05) / (low + 0.05)


@pytest.mark.parametrize("name", ["dark", "light"])
def test_scheme_is_complete_and_readable(name: str) -> None:
    colors = theme.SCHEMES[name]
    assert set(colors) == set(theme.DARK)
    assert all(re.fullmatch(r"#[0-9a-f]{6}", value) for value in colors.values())
    for foreground, backgrounds in {
        "TEXT": ("PANEL", "CARD", "FIELD", "SURFACE", "HOVER", "SELECTION", "REVERB_FIXED", "REVERB_AVAILABLE",
                 "REVERB_MISSING", "REVERB_RESOLVED", "REVERB_CONFLICT"),
        "MUTED": ("PANEL",),
        "BLUE": ("PANEL",),
        "RED": ("PANEL",),
        "ACCENT_TEXT": ("PANEL", "CARD"),
        "INK": ("GOLD", "GOLD_HOVER", "GOLD_PRESSED"),
    }.items():
        for background in backgrounds:
            assert _contrast(colors[foreground], colors[background]) >= 4.5, (foreground, background)


def test_settings_survive_and_damaged_files_fall_back() -> None:
    assert load_settings() == {"language": "de", "color_scheme": "dark"}
    save_settings({"language": "en", "color_scheme": "light"})
    assert load_settings() == {"language": "en", "color_scheme": "light"}
    for damaged in ("{", "[]", '{"language": 5}'):
        settings_path().write_text(damaged, encoding="utf-8")
        assert load_settings() == {"language": "de", "color_scheme": "dark"}
