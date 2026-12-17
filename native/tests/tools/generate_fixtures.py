"""Generate the synthetic fixtures of the native tests.

The bank is written without any codec of either implementation. Project files and
expected values come from the real Python releases, which therefore have to be
available as source trees:

    git worktree / git archive 608f76767ea9dfad5e6236acab275fffecd423cf  -> --reference-042
    git worktree / git archive 4577136 (0.2.1)                           -> --reference-021

With --check nothing is written; the script fails if a committed fixture differs.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

FIXTURES = Path(__file__).resolve().parent.parent / "fixtures"
CHARACTERS = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-"
DEVICE_ID = 0x00
BANK_START = 0x02 * 16384

# Second, independent transcription of the documented maxima (minimum is always 0).
# The C++ table lives in src/d50/parameter_spec.cpp; a typo in one of them fails.
PARTIAL = [
    72, 100, 16, 3, 2, 2, 1, 99, 100, 14, 5, 100, 14, 100, 30, 14,
    127, 14, 100, 100, 4, 4, 100, 100, 100, 100, 100, 100, 100, 100, 100, 1,
    5, 100, 14, 100, 100, 127, 12, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    1, 4, 4, 5, 100, 14, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
]
COMMON = [
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 6, 2, 4, 50, 50, 50,
    50, 100, 100, 100, 100, 100, 100, 100, 100, 3, 100, 100, 2, 3, 100, 100,
    1, 3, 100, 100, 1, 15, 24, 21, 8, 24, 7, 100, 100, 100, 3, 100,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
]
PATCH = [
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63,
    63, 63, 8, 60, 2, 2, 48, 48, 100, 100, 12, 24, 100, 3, 31, 100,
    100, 100, 2, 100, 100, 16, 16, 100, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
]
MAXIMA = PARTIAL * 2 + COMMON + PARTIAL * 2 + COMMON + PATCH


def name_bytes(text: str, length: int) -> bytes:
    return bytes(CHARACTERS.index(character) for character in text).ljust(length, b"\0")


def documented_patch(slot: int) -> bytes:
    if slot == 1:  # every parameter at its maximum, names are "-" only
        return bytes(MAXIMA)
    rng = random.Random(0xD50_0000 + slot)
    # random.random() has a stable sequence; randint does not promise one.
    data = bytearray(0 if slot == 0 else int(rng.random() * (maximum + 1)) for maximum in MAXIMA)
    data[128:138] = name_bytes(f"Upper {slot + 1:02d}", 10)
    data[320:330] = name_bytes(f"Lower {slot + 1:02d}", 10)
    data[384:402] = name_bytes(f"Synthetic {slot // 8 + 1}-{slot % 8 + 1}", 18)
    data[414] = slot % 32
    return bytes(data)


def documented_reverb(number: int) -> bytes:
    rng = random.Random(0xD50_1000 + number)
    return bytes(int(rng.random() * 16) for _ in range(376))


def dt1(linear: int, data: bytes) -> bytes:
    body = bytes((linear >> 14, linear >> 7 & 0x7F, linear & 0x7F)) + data
    return bytes((0xF0, 0x41, DEVICE_ID, 0x14, 0x12)) + body + bytes((-sum(body) % 128, 0xF7))


def documented_bank() -> bytes:
    payload = b"".join(documented_patch(slot) for slot in range(64))
    payload += b"".join(documented_reverb(number) for number in range(17, 33))
    return b"".join(
        dt1(BANK_START + offset, payload[offset : offset + 256]) for offset in range(0, len(payload), 256)
    )


# Runs inside the reference source tree, with that tree as the import root.
REFERENCE_SCRIPT = r'''
import inspect, json, sys
from pathlib import Path
from d50.bank_codec import parse_bank
from domain.project import BankProject
from services.bank_editor_service import BankEditorService
from services.project_service import serialize_project

bank = parse_bank(Path(sys.argv[1]).read_bytes(), source_path=Path(sys.argv[1]))
out = Path(sys.argv[2])
rows = ["# slot\tname\tupper\tlower\treverb\tsha256"]
for patch in bank.patches:
    rows.append("\t".join((str(patch.source_slot), patch.name, patch.upper_tone_name,
                           patch.lower_tone_name, str(patch.reverb_type), patch.sha256)))
for reverb in bank.reverbs:
    rows.append("\t".join(("R", str(reverb.number), "", "", "", reverb.sha256)))
(out / "expected.tsv").write_bytes(("\n".join(rows) + "\n").encode())

project = BankProject.from_bank(bank)
project.label = "Synthetische Bank \u00e4\u00f6\u00fc \U0001f3b9"
project.source_bank_path = "C:/Synthetic/documented_bank.syx"
editor = BankEditorService(project)
editor.clear([4, 60])
editor.move_or_swap(0, 4)
editor.rename(5, "Renamed-5")
editor.update_metadata(2, category="Fl\u00e4chen", rating=5, notes="Zeile 1\nZeile 2 \u20ac")
editor.update_metadata(3, category="", rating=1, notes="")
editor.duplicate(2, 60)
(out / "project.d50proj").write_bytes(serialize_project(editor.project))
'''


def run_reference(tree: Path, bank: bytes) -> tuple[bytes, bytes]:
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        (work / "documented_bank.syx").write_bytes(bank)
        script = work / "reference.py"
        script.write_text(REFERENCE_SCRIPT, encoding="utf-8")
        environment = dict(os.environ, PYTHONPATH=str(tree.resolve()), PYTHONUTF8="1",
                           PYTHONDONTWRITEBYTECODE="1")
        subprocess.run([sys.executable, str(script), str(work / "documented_bank.syx"), str(work)],
                       check=True, env=environment, cwd=tree)
        return (work / "expected.tsv").read_bytes(), normalise((work / "project.d50proj").read_bytes())


def normalise(project: bytes) -> bytes:
    """Keep the released layout but use one line ending."""
    json.loads(project)
    return project.replace(b"\r\n", b"\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference-042", type=Path, required=True)
    parser.add_argument("--reference-021", type=Path, required=True)
    parser.add_argument("--check", action="store_true")
    arguments = parser.parse_args()

    bank = documented_bank()
    expected, project_042 = run_reference(arguments.reference_042, bank)
    expected_021, project_021 = run_reference(arguments.reference_021, bank)
    if expected != expected_021:
        raise SystemExit("Python 0.2.1 and 0.4.2 decode the bank differently")
    files = {
        "documented_bank.syx": bank,
        "documented_bank.expected.tsv": expected,
        "project_v0_4_2.d50proj": project_042,
        "project_v0_2_1.d50proj": project_021,
    }
    different = [name for name, data in files.items()
                 if not (FIXTURES / name).is_file() or (FIXTURES / name).read_bytes() != data]
    if arguments.check:
        print("fixtures up to date" if not different else f"outdated fixtures: {', '.join(different)}")
        return 1 if different else 0
    FIXTURES.mkdir(exist_ok=True)
    for name in different:
        (FIXTURES / name).write_bytes(files[name])
        print(f"wrote {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
