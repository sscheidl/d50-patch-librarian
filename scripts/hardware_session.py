"""Step-by-step hardware test of the D-50 connection, with a written log.

Each subcommand does one step and appends what happened to protokoll.txt in
the output folder. Commands that write to the D-50 need --ja; sending a full
bank also needs the start of the bank file's SHA-256, so the wrong file cannot
be sent by accident. A full bank is only sent after it was compared with a
backup received from the same device.

    python scripts/hardware_session.py ports
    python scripts/hardware_session.py listen --in "IN" --seconds 20
    python scripts/hardware_session.py receive --in "IN" --out "OUT" --name backup-1
    python scripts/hardware_session.py compare backup-1.syx backup-2.syx
    python scripts/hardware_session.py readback --in "IN" --out "OUT"
    python scripts/hardware_session.py preview --out "OUT" --bank backup-1.syx --slot 1-5 --ja
    python scripts/hardware_session.py send-bank --in "IN" --out "OUT" --bank backup-1.syx \\
        --backup backup-2.syx --sha256 1a2b3c4d5e6f --ja
"""

from __future__ import annotations

import argparse
from collections.abc import Callable
from dataclasses import dataclass
from datetime import date, datetime
import hashlib
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from d50.addresses import address_to_linear, format_address, linear_to_address  # noqa: E402
from d50.bank_codec import bank_payload, serialize_bank  # noqa: E402
from d50.checksum import roland_checksum  # noqa: E402
from d50.constants import (  # noqa: E402
    D50_MODEL_ID,
    PATCH_SIZE,
    ROLAND_MANUFACTURER_ID,
    TEMP_PATCH_START,
)
from d50.sysex_frames import parse_dt1_frame  # noqa: E402
from domain.bank import D50Bank  # noqa: E402
from domain.project import BankProject  # noqa: E402
from midi.bank_transfer import receive_full_bank_handshake, send_full_bank_handshake  # noqa: E402
from midi.temporary_sender import (  # noqa: E402
    DEFAULT_MESSAGE_DELAY_MS,
    MidiBackend,
    MidiTransferError,
    MidoBackend,
    send_temporary_patch,
)
from services.bank_file_service import load_bank_file  # noqa: E402
from services.file_service import atomic_write_bytes  # noqa: E402
from services.project_service import save_project  # noqa: E402

RQ1_COMMAND_ID = 0x11
REVERB_SIZE = 376
PATCH_AREA_SIZE = 64 * PATCH_SIZE
EXPECTED_DAT_BLOCKS = 136
EXPECTED_BYTES = 34_688


class SessionError(RuntimeError):
    """A step failed; the message says why and nothing further was sent."""


class Log:
    def __init__(self, folder: Path, *, echo: Callable[[str], None] = print) -> None:
        self.folder = folder
        self.path = folder / "protokoll.txt"
        self.echo = echo

    def __call__(self, text: str) -> None:
        self.echo(text)
        self.folder.mkdir(parents=True, exist_ok=True)
        stamp = datetime.now().isoformat(timespec="seconds")
        with self.path.open("a", encoding="utf-8") as file:
            for line in text.splitlines() or [""]:
                file.write(f"{stamp}  {line}\n")


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def slot_index(text: str) -> int:
    """Accept 1-5 (bank-number) or 1 to 64."""
    text = text.strip()
    if "-" in text:
        bank, number = (int(part) for part in text.split("-", 1))
        if not (1 <= bank <= 8 and 1 <= number <= 8):
            raise argparse.ArgumentTypeError("Slot als 1-1 bis 8-8 oder 1 bis 64 angeben")
        return (bank - 1) * 8 + number - 1
    value = int(text)
    if not 1 <= value <= 64:
        raise argparse.ArgumentTypeError("Slot als 1-1 bis 8-8 oder 1 bis 64 angeben")
    return value - 1


def slot_label(index: int) -> str:
    return f"{index // 8 + 1}-{index % 8 + 1}"


def describe_differences(first: bytes, second: bytes) -> list[str]:
    """Name every patch slot and reverb in which two bank payloads differ."""
    if len(first) != len(second):
        return [f"Unterschiedliche Länge: {len(first)} und {len(second)} Byte"]
    differing = [index for index, (a, b) in enumerate(zip(first, second)) if a != b]
    areas: dict[str, list[int]] = {}
    for offset in differing:
        if offset < PATCH_AREA_SIZE:
            area = f"Patch {slot_label(offset // PATCH_SIZE)}"
            local = offset % PATCH_SIZE
        else:
            area = f"Reverb {17 + (offset - PATCH_AREA_SIZE) // REVERB_SIZE}"
            local = (offset - PATCH_AREA_SIZE) % REVERB_SIZE
        areas.setdefault(area, []).append(local)
    return [
        f"{area}: {len(offsets)} Byte abweichend, erstes bei Offset {offsets[0]}"
        for area, offsets in areas.items()
    ]


# --- Steps -------------------------------------------------------------------


def list_ports(log: Log, backend: MidiBackend) -> tuple[tuple[str, ...], tuple[str, ...]]:
    outputs, inputs = backend.output_names(), backend.input_names()
    log("MIDI-Ausgänge: " + (", ".join(repr(name) for name in outputs) or "keine"))
    log("MIDI-Eingänge: " + (", ".join(repr(name) for name in inputs) or "keine"))
    failed = []
    for kind, names, opener in (("Ausgang", outputs, backend.open_output), ("Eingang", inputs, backend.open_input)):
        for name in names:
            try:
                opener(name).close()
            except Exception as error:
                failed.append(name)
                log(f"  {kind} {name!r} lässt sich nicht öffnen (belegt oder ohne Treiber): {error}")
    log(
        ("Alle Ports ließen sich öffnen und schließen." if not failed else f"{len(failed)} Port(s) nicht zu öffnen.")
        + " Es wurden keine MIDI-Daten gesendet."
    )
    return outputs, inputs


def listen(
    log: Log,
    input_name: str,
    seconds: float,
    *,
    open_input: Callable[[str], object] | None = None,
    clock: Callable[[], float] = time.monotonic,
    sleeper: Callable[[float], None] = time.sleep,
) -> list[str]:
    """Show every incoming message, to tell which input and channel the D-50 uses."""
    if open_input is None:
        import mido

        open_input = mido.open_input
    port = open_input(input_name)
    seen: list[str] = []
    log(f"Höre {seconds:g} s auf {input_name!r}. Bitte jetzt einige Tasten am D-50 spielen.")
    try:
        end = clock() + seconds
        while clock() < end:
            message = port.poll()
            if message is None:
                sleeper(0.01)
                continue
            text = str(message) if message.type != "sysex" else f"SysEx {len(message.bytes())} Byte"
            seen.append(text)
            log(f"  {text}")
    finally:
        port.close()
    channels = sorted({int(text.split("channel=")[1].split()[0]) + 1 for text in seen if "channel=" in text})
    if channels:
        log(f"{len(seen)} Nachrichten, MIDI-Kanal {', '.join(map(str, channels))}.")
    else:
        log(f"{len(seen)} Nachrichten, keine mit MIDI-Kanal.")
    return seen


def receive_bank(
    log: Log,
    *,
    input_name: str,
    output_name: str,
    device_id: int,
    name: str,
    backend: MidiBackend,
    initial_timeout: float = 120.0,
    **transfer_options: object,
) -> Path:
    target = log.folder / f"{name}.syx"
    if target.exists():
        raise SessionError(f"{target} gibt es schon; bitte einen anderen Namen wählen")
    log(f"Warte bis {initial_timeout:g} s auf den Bank-Dump. Jetzt am D-50 DATA TRANSFER → B.Dump starten.")
    last = [0]

    def progress(phase: str, current: int, total: int) -> None:
        if current - last[0] >= 34 or current == total:
            last[0] = current
            print(f"  {phase}: {current} / {total}", flush=True)

    report = receive_full_bank_handshake(
        output_port_name=output_name,
        input_port_name=input_name,
        device_id=device_id,
        label=name,
        backend=backend,
        initial_timeout_seconds=initial_timeout,
        progress=progress,
        **transfer_options,
    )
    data = serialize_bank(report.bank, device_id=device_id)
    atomic_write_bytes(target, data)
    save_project(BankProject.from_bank(report.bank, source_path=target), log.folder / f"{name}.d50proj", overwrite=False)
    complete = report.unique_data_block_count == EXPECTED_DAT_BLOCKS and report.data_byte_count == EXPECTED_BYTES
    log(
        f"Bank empfangen in {report.elapsed_ms / 1000:.1f} s: {report.unique_data_block_count} DAT-Blöcke, "
        f"{report.data_byte_count} Byte, {report.duplicate_data_message_count} Dubletten, "
        f"{report.discarded_input_message_count} verworfene Nachrichten vor dem Start"
        + ("" if complete else "  << UNVOLLSTÄNDIG")
    )
    names = [patch.name for patch in report.bank.patches]
    log(f"Patches 1-1 / 1-8 / 8-1 / 8-8: {names[0]!r} / {names[7]!r} / {names[56]!r} / {names[63]!r}")
    log(f"Gespeichert: {target.name} (SHA-256 {sha256(data)}) und {name}.d50proj")
    if not complete:
        raise SessionError("Die Bank ist nicht vollständig")
    return target


def compare_banks(log: Log, first: Path, second: Path) -> bool:
    a, b = load_bank_file(first), load_bank_file(second)
    differences = describe_differences(bank_payload(a), bank_payload(b))
    if not differences:
        log(f"{first.name} und {second.name}: alle {EXPECTED_BYTES} Byte gleich.")
        return True
    log(f"{first.name} und {second.name} unterscheiden sich:")
    for line in differences:
        log(f"  {line}")
    return False


def build_rq1(address: tuple[int, int, int], size: int, *, device_id: int) -> bytes:
    size_bytes = linear_to_address(size)
    body = [*address, *size_bytes]
    return bytes(
        [0xF0, ROLAND_MANUFACTURER_ID, device_id, D50_MODEL_ID, RQ1_COMMAND_ID, *body, roland_checksum(address, size_bytes), 0xF7]
    )


def read_temporary_patch(
    log: Log,
    *,
    input_name: str,
    output_name: str,
    device_id: int,
    backend: MidiBackend,
    timeout: float = 3.0,
    clock: Callable[[], float] = time.monotonic,
    sleeper: Callable[[float], None] = time.sleep,
) -> bytes | None:
    """Ask the D-50 for its temporary patch with RQ1; None if it does not answer."""
    start = address_to_linear(TEMP_PATCH_START)
    received: dict[int, bytes] = {}
    input_port = backend.open_input(input_name)
    try:
        while input_port.poll_sysex() is not None:
            pass
        output = backend.open_output(output_name)
        try:
            output.send_sysex(build_rq1(TEMP_PATCH_START, PATCH_SIZE, device_id=device_id))
        finally:
            output.close()
        end = clock() + timeout
        while clock() < end and sum(map(len, received.values())) < PATCH_SIZE:
            frame = input_port.poll_sysex()
            if frame is None:
                sleeper(0.005)
                continue
            try:
                message = parse_dt1_frame(frame)
            except Exception:
                log(f"  Andere SysEx-Nachricht ignoriert ({len(frame)} Byte)")
                continue
            offset = address_to_linear(message.address) - start
            if 0 <= offset < PATCH_SIZE:
                received[offset] = message.data
                end = clock() + timeout
    finally:
        input_port.close()
    if not received:
        log("Der D-50 hat auf die Leseanfrage (RQ1) nicht geantwortet.")
        return None
    data = b"".join(received[offset] for offset in sorted(received))[:PATCH_SIZE]
    if len(data) < PATCH_SIZE:
        raise SessionError(f"Nur {len(data)} von {PATCH_SIZE} Byte zurückgelesen")
    log(f"Temporary-Bereich zurückgelesen: {len(received)} DT1-Nachricht(en), {len(data)} Byte")
    return data


def preview(
    log: Log,
    *,
    output_name: str,
    bank: D50Bank,
    index: int,
    device_id: int,
    delay_ms: int,
    backend: MidiBackend,
    sleeper: Callable[[float], None] = time.sleep,
) -> bytes:
    patch = bank.patches[index]
    report = send_temporary_patch(
        patch, port_name=output_name, device_id=device_id, delay_ms=delay_ms, backend=backend, sleeper=sleeper
    )
    log(
        f"Patch {slot_label(index)} {patch.name!r} in den Temporary-Bereich gesendet: "
        f"{report.message_count} DT1-Nachrichten, {report.data_byte_count} Byte, {report.elapsed_ms} ms"
    )
    return patch.raw


def compare_readback(log: Log, sent: bytes, read: bytes) -> bool:
    differing = [offset for offset in range(PATCH_SIZE) if sent[offset] != read[offset]]
    if not differing:
        log("Zurückgelesener Patch ist byte-gleich mit dem gesendeten.")
        return True
    log(f"Zurückgelesener Patch weicht in {len(differing)} Byte ab:")
    for offset in differing[:40]:
        log(f"  Offset {offset:3d} ({format_address(linear_to_address(offset))}): gesendet {sent[offset]:02X}, gelesen {read[offset]:02X}")
    return False


def send_bank(
    log: Log,
    *,
    input_name: str,
    output_name: str,
    device_id: int,
    bank_path: Path,
    backup_path: Path,
    sha_prefix: str,
    backend: MidiBackend,
    **transfer_options: object,
) -> None:
    data = bank_path.read_bytes()
    digest = sha256(data)
    if len(sha_prefix) < 12 or not digest.startswith(sha_prefix.lower()):
        raise SessionError(
            f"Die SHA-256 von {bank_path.name} beginnt mit {digest[:12]}, angegeben war {sha_prefix!r}. Nichts gesendet."
        )
    if not backup_path.is_file():
        raise SessionError(f"Sicherung {backup_path} fehlt. Nichts gesendet.")
    bank = load_bank_file(bank_path)
    backup = load_bank_file(backup_path)
    differences = describe_differences(bank_payload(backup), bank_payload(bank))
    log(
        f"Sende {bank_path.name} (SHA-256 {digest}) an {output_name!r}, Device ID {device_id:02X}h. "
        + ("Inhalt gleich der Sicherung." if not differences else f"Abweichend von der Sicherung: {'; '.join(differences)}")
    )
    log("Der D-50 muss in DATA TRANSFER → B.Load bereitstehen und Memory Protect aus sein.")
    report = send_full_bank_handshake(
        bank, output_port_name=output_name, input_port_name=input_name, device_id=device_id, backend=backend,
        **transfer_options,
    )
    log(
        f"Bank gesendet in {report.elapsed_ms / 1000:.1f} s: {report.data_message_count} DAT-Blöcke, "
        f"{report.data_byte_count} Byte, jeder vom D-50 bestätigt."
    )


# --- Command line ------------------------------------------------------------


@dataclass
class Context:
    log: Log
    backend: MidiBackend


def parser() -> argparse.ArgumentParser:
    root = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    root.add_argument(
        "--dir", type=Path, default=ROOT / ".work" / f"hardware-test-{date.today():%Y%m%d}",
        help="Ordner für Protokoll und empfangene Banken",
    )
    commands = root.add_subparsers(dest="command", required=True)

    def ports(command: argparse.ArgumentParser, *, needs_input: bool = True) -> None:
        command.add_argument("--out", required=True, dest="output", help="MIDI-Ausgang zum D-50")
        if needs_input:
            command.add_argument("--in", required=True, dest="input", help="MIDI-Eingang vom D-50")
        command.add_argument("--device", type=lambda text: int(text, 16), default=0, help="Device ID hex, Standard 00")

    commands.add_parser("ports", help="Ports auflisten und testweise öffnen (sendet nichts)")
    listen_command = commands.add_parser("listen", help="Eingehende Nachrichten anzeigen (sendet nichts)")
    listen_command.add_argument("--in", required=True, dest="input")
    listen_command.add_argument("--seconds", type=float, default=20)
    receive = commands.add_parser("receive", help="Bank per B.Dump empfangen und speichern")
    ports(receive)
    receive.add_argument("--name", required=True, help="Dateiname ohne Endung, z. B. backup-1")
    receive.add_argument("--timeout", type=float, default=120, help="Sekunden bis zum Start des Dumps")
    compare = commands.add_parser("compare", help="Zwei Bankdateien byteweise vergleichen")
    compare.add_argument("first", type=Path)
    compare.add_argument("second", type=Path)
    readback = commands.add_parser("readback", help="Temporary-Patch per RQ1 lesen (nur lesend)")
    ports(readback)
    readback.add_argument("--bank", type=Path, help="Mit diesem Bankpatch vergleichen")
    readback.add_argument("--slot", type=slot_index)
    preview_command = commands.add_parser("preview", help="Patch in den Temporary-Bereich senden")
    ports(preview_command, needs_input=False)
    preview_command.add_argument("--in", dest="input", help="Zusätzlich per RQ1 zurücklesen und vergleichen")
    preview_command.add_argument("--bank", type=Path, required=True)
    preview_command.add_argument("--slot", type=slot_index, required=True, action="append")
    preview_command.add_argument("--delay", type=int, default=DEFAULT_MESSAGE_DELAY_MS)
    preview_command.add_argument("--pause", type=float, default=3.0, help="Sekunden zwischen mehreren Slots")
    preview_command.add_argument("--ja", action="store_true", help="Senden ausdrücklich bestätigen")
    send = commands.add_parser("send-bank", help="Komplette Bank per B.Load senden (überschreibt den D-50!)")
    ports(send)
    send.add_argument("--bank", type=Path, required=True)
    send.add_argument("--backup", type=Path, required=True, help="Vom selben D-50 empfangene Sicherung")
    send.add_argument("--sha256", required=True, help="Mindestens 12 Zeichen der SHA-256 der Bankdatei")
    send.add_argument("--ja", action="store_true", help="Überschreiben ausdrücklich bestätigen")
    return root


def resolve(context: Context, path: Path) -> Path:
    return path if path.is_absolute() or path.exists() else context.log.folder / path


def run(arguments: argparse.Namespace, context: Context) -> int:
    log, backend = context.log, context.backend
    log(f"--- {arguments.command}: {' '.join(sys.argv[1:]) if sys.argv[1:] else ''}".rstrip())
    command = arguments.command
    if command in {"preview", "send-bank"} and not arguments.ja:
        raise SessionError("Dieser Schritt schreibt in den D-50 und braucht --ja. Nichts gesendet.")
    if command == "ports":
        list_ports(log, backend)
    elif command == "listen":
        listen(log, arguments.input, arguments.seconds)
    elif command == "receive":
        receive_bank(
            log, input_name=arguments.input, output_name=arguments.output, device_id=arguments.device,
            name=arguments.name, backend=backend, initial_timeout=arguments.timeout,
        )
    elif command == "compare":
        return 0 if compare_banks(log, resolve(context, arguments.first), resolve(context, arguments.second)) else 1
    elif command == "readback":
        data = read_temporary_patch(
            log, input_name=arguments.input, output_name=arguments.output, device_id=arguments.device, backend=backend
        )
        if data is None:
            return 1
        if arguments.bank and arguments.slot is not None:
            sent = load_bank_file(resolve(context, arguments.bank)).patches[arguments.slot].raw
            return 0 if compare_readback(log, sent, data) else 1
    elif command == "preview":
        bank = load_bank_file(resolve(context, arguments.bank))
        ok = True
        for position, index in enumerate(arguments.slot):
            if position:
                time.sleep(arguments.pause)
            sent = preview(
                log, output_name=arguments.output, bank=bank, index=index, device_id=arguments.device,
                delay_ms=arguments.delay, backend=backend,
            )
            if arguments.input:
                read = read_temporary_patch(
                    log, input_name=arguments.input, output_name=arguments.output, device_id=arguments.device,
                    backend=backend,
                )
                ok = ok and read is not None and compare_readback(log, sent, read)
        return 0 if ok else 1
    elif command == "send-bank":
        send_bank(
            log, input_name=arguments.input, output_name=arguments.output, device_id=arguments.device,
            bank_path=resolve(context, arguments.bank), backup_path=resolve(context, arguments.backup),
            sha_prefix=arguments.sha256, backend=backend,
        )
    return 0


def main(argv: list[str] | None = None, *, backend: MidiBackend | None = None) -> int:
    arguments = parser().parse_args(argv)
    log = Log(arguments.dir)
    try:
        return run(arguments, Context(log, backend or MidoBackend()))
    except (SessionError, MidiTransferError, ValueError, OSError) as error:
        log(f"ABBRUCH: {error}")
        return 2
    except KeyboardInterrupt:
        log("ABBRUCH: mit Strg+C beendet")
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
