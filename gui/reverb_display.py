"""Human-readable presentation of D-50 reverb dependency states."""

from __future__ import annotations

from dataclasses import dataclass

from domain.enums import ReverbStatus

from .theme import (
    REVERB_AVAILABLE,
    REVERB_CONFLICT,
    REVERB_FIXED,
    REVERB_MISSING,
    REVERB_RESOLVED,
)


@dataclass(frozen=True, slots=True)
class ReverbPresentation:
    label: str
    marker: str
    background: str


PRESENTATIONS = {
    ReverbStatus.FIXED_1_16: ReverbPresentation(
        "Fest im D-50 (Reverb 1–16)",
        "",
        REVERB_FIXED,
    ),
    ReverbStatus.SOURCE_AVAILABLE: ReverbPresentation(
        "Bank-Reverb vorhanden (17–32)",
        " ✓",
        REVERB_AVAILABLE,
    ),
    ReverbStatus.SOURCE_MISSING: ReverbPresentation(
        "Original-Reverb fehlt oder ist unbekannt",
        " !",
        REVERB_MISSING,
    ),
    ReverbStatus.RESOLVED: ReverbPresentation(
        "Bank-Reverb zugeordnet",
        " ✓",
        REVERB_RESOLVED,
    ),
    ReverbStatus.CONFLICT: ReverbPresentation(
        "Reverbkonflikt",
        " !!",
        REVERB_CONFLICT,
    ),
}


def present_reverb_status(status: ReverbStatus) -> ReverbPresentation:
    return PRESENTATIONS[status]
