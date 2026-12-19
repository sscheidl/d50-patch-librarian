"""UI texts: German is the source language, English comes from a catalog."""

from __future__ import annotations

from functools import lru_cache
import re

from .catalog_en import MESSAGES, UI

LANGUAGES = {"de": "Deutsch", "en": "English"}
DEFAULT_LANGUAGE = "de"
_language = DEFAULT_LANGUAGE

STRINGS: dict[str, str] = {
    "app_title": "D-50 Patch Librarian",
    "tab_bank": "Bank Editor",
    "tab_midi": "MIDI / Transfer",
    "tab_diagnostics": "Diagnose",
    "new_bank": "Neue Bank",
    "open_bank": "Bank öffnen",
    "open_project": "Projekt öffnen",
    "save_project": "Projekt speichern",
    "export_bank": "Bank exportieren",
    "export_patches": "Patches exportieren",
    "undo": "Undo",
    "redo": "Redo",
    "import_patches": "Einzelpatches importieren",
    "import_folder": "Patchordner importieren",
    "import_bank_patches": "Patches aus Bank importieren",
    "take_reverbs": "Reverbs aus Bank übernehmen",
    "rename": "Umbenennen",
    "save_single": "Als Einzel-SysEx speichern…",
    "copy": "Kopieren",
    "cut": "Ausschneiden",
    "paste": "Einfügen",
    "duplicate": "Duplizieren nach…",
    "move": "Verschieben/Tauschen nach…",
    "clear": "Platz leeren (INIT SAW)",
    "delete_shift": "Löschen und nachrücken",
    "empty": "leer",
    "ready": "Bereit",
}


def language() -> str:
    return _language


def set_language(code: str) -> None:
    global _language
    _language = code if code in LANGUAGES else DEFAULT_LANGUAGE


def tr(text: str, **values: object) -> str:
    """Translate a short key or a German template and fill in its placeholders."""
    template = STRINGS.get(text, text)
    if _language == "en":
        template = UI.get(template, template)
    return template.format(**values) if values else template


@lru_cache(maxsize=1)
def _message_patterns() -> list[tuple[re.Pattern[str], str]]:
    patterns = []
    # Longest template first, so that a general one never hides a specific one.
    for german in sorted((key for key in MESSAGES if "{" in key), key=len, reverse=True):
        parts = re.split(r"\{(\w+)\}", german)
        expression = "".join(
            f"(?P<{part}>.+?)" if index % 2 else re.escape(part) for index, part in enumerate(parts)
        )
        patterns.append((re.compile(expression, re.DOTALL), MESSAGES[german]))
    return patterns


_CONTEXT = re.compile(r"(.+) \(((?:Nachricht \d+)?(?:, )?(?:Byte \d+)?)\)", re.DOTALL)


def translate_message(message: object) -> str:
    """Translate an error or progress text that lower layers produced in German."""
    text = str(message)
    if _language == "de":
        return text
    if text in MESSAGES:
        return MESSAGES[text]
    if text in UI:
        return UI[text]
    context = _CONTEXT.fullmatch(text)
    if context and context.group(2):
        place = context.group(2).replace("Nachricht", "message").replace("Byte", "byte")
        return f"{translate_message(context.group(1))} ({place})"
    for pattern, english in _message_patterns():
        match = pattern.fullmatch(text)
        if match:
            return english.format(**{name: translate_message(value) for name, value in match.groupdict().items()})
    return text
