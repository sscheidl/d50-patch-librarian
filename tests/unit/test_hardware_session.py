from __future__ import annotations

from importlib import util
import sys
from pathlib import Path

import time

import mido
import pytest

from d50.addresses import add_to_address, address_to_linear
from d50.bank_codec import bank_payload, parse_bank, serialize_bank
from d50.constants import DAT_COMMAND_ID, TEMP_PATCH_BLOCK_ADDRESSES, TEMP_PATCH_START
from d50.handshake import parse_handshake_frame
from d50.sysex_frames import build_dt1_frame, parse_dt1_frame
from services.bank_file_service import load_bank_file

from tests.unit.test_midi_bank_transfer import FakeDuplexBackend, _handshake_dump

ROOT = Path(__file__).resolve().parents[2]
spec = util.spec_from_file_location("hardware_session", ROOT / "scripts" / "hardware_session.py")
session = util.module_from_spec(spec)
sys.modules[spec.name] = session
spec.loader.exec_module(session)


class RespondingBackend(FakeDuplexBackend):
    """Answers RQ1 requests for the temporary patch like a D-50 would, in two DT1 messages."""

    def __init__(self, memory: bytes | None) -> None:
        super().__init__()
        self.memory = memory
        original = self.output.send_sysex

        def send(frame: bytes) -> None:
            original(frame)
            if frame[4] == session.RQ1_COMMAND_ID and self.memory is not None:
                self.input.frames.append(build_dt1_frame(TEMP_PATCH_START, self.memory[:256], device_id=0))
                self.input.frames.append(build_dt1_frame(add_to_address(TEMP_PATCH_START, 256), self.memory[256:], device_id=0))

        self.output.send_sysex = send


class DelayedDump(FakeDuplexBackend):
    """Starts the dump shortly after the ports open, as when B.Dump is pressed."""

    def __init__(self, frames: tuple[bytes, ...], delay: float = 0.6) -> None:
        super().__init__()
        self.pending, self.delay, self.opened = frames, delay, None
        poll = self.input.poll_sysex

        def delayed() -> bytes | None:
            if self.pending and time.monotonic() - self.opened >= self.delay:
                self.input.frames.extend(self.pending)
                self.pending = ()
            return poll()

        self.input.poll_sysex = delayed

    def open_input(self, name: str):
        self.opened = time.monotonic()
        return super().open_input(name)


def run(tmp_path: Path, backend, *argv: str) -> int:
    return session.main(["--dir", str(tmp_path), *argv], backend=backend)


def log_text(tmp_path: Path) -> str:
    return (tmp_path / "protokoll.txt").read_text(encoding="utf-8")


@pytest.fixture
def bank_file(tmp_path: Path, valid_bank_bytes: bytes) -> Path:
    path = tmp_path / "backup-1.syx"
    path.write_bytes(valid_bank_bytes)
    return path


def test_slot_numbers() -> None:
    assert [session.slot_index(text) for text in ("1-1", "1-8", "8-8", "1", "64")] == [0, 7, 63, 0, 63]
    for wrong in ("0", "65", "9-1", "1-0"):
        with pytest.raises(Exception):
            session.slot_index(wrong)


def test_ports_are_listed_without_sending(tmp_path: Path) -> None:
    backend = FakeDuplexBackend()
    assert run(tmp_path, backend, "ports") == 0
    assert backend.output.frames == []
    assert "'D-50 OUT'" in log_text(tmp_path) and "keine MIDI-Daten gesendet" in log_text(tmp_path)


def test_a_busy_port_does_not_stop_the_list(tmp_path: Path) -> None:
    backend = FakeDuplexBackend()
    backend.output_names = lambda: ("Busy", "D-50 OUT")

    def open_output(name: str):
        if name == "Busy":
            raise RuntimeError("in use")
        return backend.output

    backend.open_output = open_output
    assert run(tmp_path, backend, "ports") == 0
    text = log_text(tmp_path)
    assert "'Busy' lässt sich nicht öffnen" in text and "1 Port(s) nicht zu öffnen" in text


def test_receive_saves_bank_project_and_log(tmp_path: Path, valid_bank_bytes: bytes) -> None:
    payload = bank_payload(parse_bank(valid_bank_bytes))
    backend = DelayedDump(_handshake_dump(payload))
    assert run(tmp_path, backend, "receive", "--in", "D-50 IN", "--out", "D-50 OUT", "--name", "backup-1") == 0
    assert bank_payload(load_bank_file(tmp_path / "backup-1.syx")) == payload
    assert (tmp_path / "backup-1.d50proj").is_file()
    text = log_text(tmp_path)
    assert "136 DAT-Blöcke, 34688 Byte" in text and "UNVOLLSTÄNDIG" not in text
    # An existing backup is never overwritten.
    assert run(tmp_path, DelayedDump(_handshake_dump(payload)), "receive", "--in", "I", "--out", "O", "--name", "backup-1") == 2


def test_receive_timeout_is_reported(tmp_path: Path) -> None:
    code = run(tmp_path, FakeDuplexBackend(), "receive", "--in", "I", "--out", "O", "--name", "x", "--timeout", "0.2")
    assert code == 2
    assert "ABBRUCH" in log_text(tmp_path)
    assert not (tmp_path / "x.syx").exists()


def test_compare_names_the_differing_slot(tmp_path: Path, bank_file: Path, valid_bank_bytes: bytes) -> None:
    same = tmp_path / "backup-2.syx"
    same.write_bytes(valid_bank_bytes)
    assert run(tmp_path, None, "compare", "backup-1.syx", "backup-2.syx") == 0
    changed = bytearray(bank_payload(parse_bank(valid_bank_bytes)))
    changed[4 * 448 + 20] ^= 1
    assert session.describe_differences(bytes(bank_payload(parse_bank(valid_bank_bytes))), bytes(changed)) == [
        "Patch 1-5: 1 Byte abweichend, erstes bei Offset 20"
    ]
    changed[64 * 448 + 376 + 3] ^= 1
    assert session.describe_differences(bytes(bank_payload(parse_bank(valid_bank_bytes))), bytes(changed))[1].startswith("Reverb 18")


def test_rq1_request_is_a_valid_roland_frame() -> None:
    frame = session.build_rq1(TEMP_PATCH_START, 448, device_id=0)
    assert frame.hex(" ") == "f0 41 00 14 11 00 00 00 00 03 40 3d f7"


def test_readback_compares_the_temporary_patch(tmp_path: Path, bank_file: Path, valid_bank_bytes: bytes) -> None:
    raw = parse_bank(valid_bank_bytes).patches[4].raw
    assert run(tmp_path, RespondingBackend(raw), "readback", "--in", "I", "--out", "O", "--bank", "backup-1.syx", "--slot", "1-5") == 0
    assert "byte-gleich" in log_text(tmp_path)
    altered = bytearray(raw)
    altered[300] ^= 1
    assert run(tmp_path, RespondingBackend(bytes(altered)), "readback", "--in", "I", "--out", "O", "--bank", "backup-1.syx", "--slot", "1-5") == 1
    assert "Offset 300" in log_text(tmp_path)


def test_readback_without_answer(tmp_path: Path) -> None:
    backend = RespondingBackend(None)
    data = session.read_temporary_patch(
        session.Log(tmp_path, echo=lambda _text: None), input_name="I", output_name="O", device_id=0,
        backend=backend, timeout=0.05,
    )
    assert data is None
    assert "nicht geantwortet" in log_text(tmp_path)
    assert len(backend.output.frames) == 1


def test_preview_needs_confirmation_and_only_writes_the_temporary_area(tmp_path: Path, bank_file: Path, valid_bank_bytes: bytes) -> None:
    backend = RespondingBackend(None)
    assert run(tmp_path, backend, "preview", "--out", "O", "--bank", "backup-1.syx", "--slot", "1-5") == 2
    assert backend.output.frames == []
    assert run(tmp_path, backend, "preview", "--out", "O", "--bank", "backup-1.syx", "--slot", "1-5", "--slot", "2", "--pause", "0", "--ja") == 0
    addresses = [parse_dt1_frame(frame).address for frame in backend.output.frames]
    assert addresses == list(TEMP_PATCH_BLOCK_ADDRESSES) * 2
    sent = b"".join(parse_dt1_frame(frame).data for frame in backend.output.frames[:7])
    assert sent == parse_bank(valid_bank_bytes).patches[4].raw


def test_preview_with_readback(tmp_path: Path, bank_file: Path, valid_bank_bytes: bytes) -> None:
    backend = RespondingBackend(parse_bank(valid_bank_bytes).patches[4].raw)
    assert run(tmp_path, backend, "preview", "--out", "O", "--in", "I", "--bank", "backup-1.syx", "--slot", "1-5", "--ja") == 0
    assert "byte-gleich" in log_text(tmp_path)


def test_send_bank_checks_file_and_backup_before_sending(tmp_path: Path, bank_file: Path) -> None:
    digest = session.sha256(bank_file.read_bytes())
    base = ["send-bank", "--in", "I", "--out", "O", "--bank", "backup-1.syx"]
    for extra in (
        ["--backup", "backup-1.syx", "--sha256", digest[:12]],  # no --ja
        ["--backup", "backup-1.syx", "--sha256", "0" * 12, "--ja"],  # wrong file
        ["--backup", "backup-1.syx", "--sha256", digest[:8], "--ja"],  # too short
        ["--backup", "missing.syx", "--sha256", digest[:12], "--ja"],
    ):
        backend = FakeDuplexBackend(acknowledge_sends=True)
        assert run(tmp_path, backend, *base, *extra) == 2
        assert backend.output.frames == []
    backend = FakeDuplexBackend(acknowledge_sends=True)
    assert run(tmp_path, backend, *base, "--backup", "backup-1.syx", "--sha256", digest[:12], "--ja") == 0
    commands = [parse_handshake_frame(frame).command for frame in backend.output.frames]
    assert commands.count(DAT_COMMAND_ID) == 136
    assert "Inhalt gleich der Sicherung" in log_text(tmp_path)


def test_listen_reports_channel(tmp_path: Path) -> None:
    messages = [mido.Message("note_on", channel=0, note=60), None, mido.Message("note_off", channel=0, note=60)]

    class Port:
        closed = False

        def poll(self):
            return messages.pop(0) if messages else None

        def close(self):
            self.closed = True

    port = Port()
    ticks = iter(range(100))
    seen = session.listen(
        session.Log(tmp_path, echo=lambda _text: None), "IN", 5, open_input=lambda _name: port,
        clock=lambda: next(ticks) * 0.1, sleeper=lambda _seconds: None,
    )
    assert len(seen) == 2 and port.closed
    assert "MIDI-Kanal 1" in log_text(tmp_path)
