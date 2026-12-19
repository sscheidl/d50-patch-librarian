"""Human-readable presentation of D-50 reverb dependency states."""

from __future__ import annotations

from dataclasses import dataclass

from app.i18n import tr
from domain.enums import ReverbStatus

from . import theme


@dataclass(frozen=True, slots=True)
class ReverbPresentation:
    label: str
    marker: str
    background: str


# German label, marker and the name of the colour in gui.theme.
PRESENTATIONS = {
    ReverbStatus.FIXED_1_16: ("Fest im D-50 (Reverb 1–16)", "", "REVERB_FIXED"),
    ReverbStatus.SOURCE_AVAILABLE: ("Bank-Reverb vorhanden (17–32)", " ✓", "REVERB_AVAILABLE"),
    ReverbStatus.SOURCE_MISSING: ("Original-Reverb fehlt oder ist unbekannt", " !", "REVERB_MISSING"),
    ReverbStatus.RESOLVED: ("Bank-Reverb zugeordnet", " ✓", "REVERB_RESOLVED"),
    ReverbStatus.CONFLICT: ("Reverbkonflikt", " !!", "REVERB_CONFLICT"),
}


def present_reverb_status(status: ReverbStatus) -> ReverbPresentation:
    """Look up colour and language at call time, since both can be switched."""
    label, marker, color = PRESENTATIONS[status]
    return ReverbPresentation(tr(label), marker, getattr(theme, color))
