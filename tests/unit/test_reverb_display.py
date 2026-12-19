from domain.enums import ReverbStatus
from gui.reverb_display import present_reverb_status
from gui.theme import REVERB_AVAILABLE, REVERB_CONFLICT, REVERB_MISSING


def test_reverb_status_presentations_are_explicit() -> None:
    fixed = present_reverb_status(ReverbStatus.FIXED_1_16)
    available = present_reverb_status(ReverbStatus.SOURCE_AVAILABLE)
    missing = present_reverb_status(ReverbStatus.SOURCE_MISSING)
    conflict = present_reverb_status(ReverbStatus.CONFLICT)

    assert fixed.marker == ""
    assert "vorhanden" in available.label
    assert available.background == REVERB_AVAILABLE
    assert "fehlt" in missing.label
    assert missing.background == REVERB_MISSING
    assert conflict.background == REVERB_CONFLICT
