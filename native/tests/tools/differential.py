"""Compare the native codec with Python 0.4.2 on a deterministic mutated corpus.

Both implementations inspect the same files. Every accepted file has to yield the
same content and the same canonical bytes. Differences in classification are only
allowed where docs/PROTOCOL_EVIDENCE.md lists them as deliberate.
"""

from __future__ import annotations

import argparse
from collections import Counter
import hashlib
from pathlib import Path
import random
import subprocess
import sys
import tempfile

FIXTURES = Path(__file__).resolve().parent.parent / "fixtures"
LEGACY_FIXTURES = Path(__file__).resolve().parents[3] / "tests" / "fixtures"
REJECTED_TYPES = {"D50_CORRUPT", "FOREIGN_SYSEX", "ROLAND_OTHER_MODEL", "D50_VALID_OTHER"}


def frame(address: int, data: bytes, device: int = 0) -> bytes:
    body = bytes((address >> 14, address >> 7 & 0x7F, address & 0x7F)) + data
    return bytes((0xF0, 0x41, device, 0x14, 0x12)) + body + bytes((-sum(body) % 128, 0xF7))


def split(data: bytes) -> list[bytes]:
    return [part + b"\xf7" for part in data.split(b"\xf7") if part]


def mutate(rng: random.Random, data: bytes) -> bytes:
    kind = rng.randrange(12)
    out = bytearray(data)
    position = rng.randrange(len(out))
    if kind == 0:
        out[position] ^= 1 << rng.randrange(8)
    elif kind == 1:
        del out[position:]
    elif kind == 2:
        out.insert(position, rng.choice((0xF8, 0xFA, 0xFE, 0xFF)))
    elif kind == 3:
        out.insert(position, rng.randrange(256))
    elif kind == 4:
        del out[position]
    elif kind == 5:
        frames = split(data)
        rng.shuffle(frames)
        out = bytearray(b"".join(frames))
    elif kind == 6:
        frames = split(data)
        del frames[rng.randrange(len(frames))]
        out = bytearray(b"".join(frames))
    elif kind == 7:
        out += rng.choice(split(data))
    elif kind == 8:
        out += frame(rng.choice((0, 448, 0x7FFF, 0x8000, 0x8000 + 34_687, 0x8000 + 34_688, 2_097_151)),
                     bytes(rng.randrange(128) for _ in range(rng.choice((1, 2, 64, 256)))))
    elif kind == 9:
        out = bytearray(bytes(rng.randrange(256) for _ in range(rng.randrange(64)))) + out
    elif kind == 10:
        out[0:0] = rng.choice((b"\xf0\xf7", b"\xf0\x41\xf7", b"\xf0\x41\x00\x14\x43\xf7", b"\xf0\x41\x00\x16\x12\xf7"))
    else:  # checksum-correct content change that reaches the decoder
        frames = split(data)
        index = rng.randrange(len(frames))
        body = bytearray(frames[index][5:-2])
        if len(body) > 3:
            body[rng.randrange(3, len(body))] = rng.randrange(128)
            frames[index] = frames[index][:5] + bytes(body) + bytes((-sum(body) % 128, 0xF7))
        out = bytearray(b"".join(frames))
    return bytes(out)


def build_corpus(folder: Path, count: int, seed: int) -> None:
    rng = random.Random(seed)
    originals = [path.read_bytes() for path in sorted(LEGACY_FIXTURES.glob("*.syx"))]
    bank = (FIXTURES / "documented_bank.syx").read_bytes()
    originals.append(bank)
    payload = b"".join(part[8:-2] for part in split(bank))
    for chunk in (1, 3, 64, 100, 256):
        originals.append(b"".join(frame(0x8000 + offset, payload[offset : offset + chunk])
                                  for offset in range(0, len(payload), chunk)))
    for slot in (0, 1, 63):
        start = slot * 448
        originals.append(frame(0x8000 + start, payload[start : start + 224])
                         + frame(0x8000 + start + 224, payload[start + 224 : start + 448]))
        originals.append(b"".join(frame(offset, payload[start + offset : start + offset + 64])
                                  for offset in range(0, 448, 64)))
    for index, data in enumerate(originals):
        (folder / f"original_{index:03d}.syx").write_bytes(data)
    small = [data for data in originals if len(data) < 2_000]
    for index in range(count):
        data = rng.choice(small if rng.random() < 0.8 else originals)
        for _ in range(rng.choice((1, 1, 1, 2, 3))):
            if data:
                data = mutate(rng, data)
        (folder / f"mutated_{index:05d}.syx").write_bytes(data)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def reference_result(data: bytes) -> tuple[str, ...]:
    from d50.bank_codec import parse_bank, serialize_bank
    from d50.classifier import classify
    from d50.single_patch_codec import parse_single_patch, serialize_single_patch

    result = classify(data)
    content = canonical = "-"
    if result.is_supported:
        try:
            if result.dump_type.value == "D50_FULL_BANK":
                bank = parse_bank(data)
                content = sha256(b"".join(item.raw for item in (*bank.patches, *bank.reverbs)))
                canonical = sha256(serialize_bank(bank))
            else:
                patch = parse_single_patch(data)
                content = patch.sha256
                canonical = sha256(serialize_single_patch(patch, device_id=result.device_id))
        except ValueError:
            pass  # classified as supported, but rejected by the decoder
    device = "-" if result.device_id is None else str(result.device_id)
    return result.dump_type.value, str(result.message_count), str(result.data_byte_count), device, content, canonical


def deviation(native: tuple[str, ...], issue: str, python: tuple[str, ...]) -> str | None:
    """Name a deliberate difference, or return None for an unexpected one."""
    if native[4:] != python[4:] or native[4] != "-":
        return None  # accepted content never has an excuse
    if issue in {"unsupported_container", "too_many_issues"}:
        return f"new diagnostic: {issue}"
    if python[0] == "NOT_SYSEX" and native[0] in REJECTED_TYPES:
        return f"incomplete frames classified by their header: {native[0]}"
    if native[0] in REJECTED_TYPES and python[0] in REJECTED_TYPES:
        return f"rejected by both: {python[0]} -> {native[0]} ({issue})"
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True, help="source tree of Python 0.4.2")
    parser.add_argument("--tool", type=Path, required=True, help="d50_inspect executable")
    parser.add_argument("--count", type=int, default=3000)
    parser.add_argument("--seed", type=int, default=50)
    arguments = parser.parse_args()
    sys.path.insert(0, str(arguments.reference.resolve()))
    sys.dont_write_bytecode = True

    failures = accepted = 0
    types: Counter[str] = Counter()
    deviations: Counter[str] = Counter()
    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        build_corpus(folder, arguments.count, arguments.seed)
        output = subprocess.run([str(arguments.tool.resolve()), name], check=True, capture_output=True, text=True)
        rows = [line.split("\t") for line in output.stdout.splitlines()]
        if len(rows) != len(list(folder.iterdir())):
            raise SystemExit("native tool skipped files")
        for file_name, *fields, issue in rows:
            native = tuple(fields)
            python = reference_result((folder / file_name).read_bytes())
            types[native[0]] += 1
            accepted += native[4] != "-"
            if native == python:
                continue
            reason = deviation(native, issue, python)
            if reason:
                deviations[reason] += 1
                continue
            failures += 1
            if failures <= 10:
                print(f"MISMATCH {file_name}\n  native {native} {issue}\n  python {python}")
    print(f"{len(rows)} files, {accepted} accepted, {failures} mismatches")
    for title, counter in (("native classification", types), ("deliberate deviations", deviations)):
        print(title)
        for key, value in counter.most_common():
            print(f"  {value:6d}  {key}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
