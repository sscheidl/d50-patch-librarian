"""Small per-user settings file for the appearance of the application."""

from __future__ import annotations

import json
import os
from pathlib import Path

DEFAULTS = {"language": "de", "color_scheme": "dark"}


def settings_path() -> Path:
    override = os.environ.get("D50_SETTINGS_FILE")
    if override:
        return Path(override)
    return Path(os.environ.get("APPDATA") or Path.home()) / "D50PatchLibrarian" / "settings.json"


def load_settings() -> dict[str, str]:
    """Return the stored settings; a missing or damaged file means defaults."""
    try:
        stored = json.loads(settings_path().read_text(encoding="utf-8"))
    except (OSError, ValueError):
        stored = {}
    if not isinstance(stored, dict):
        stored = {}
    return {key: stored[key] if isinstance(stored.get(key), str) else value for key, value in DEFAULTS.items()}


def save_settings(settings: dict[str, str]) -> None:
    path = settings_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    temporary.replace(path)
