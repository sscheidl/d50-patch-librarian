"""Check that Python 0.4.2 reads a natively saved project without losing data."""

from __future__ import annotations

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

FIXTURE = Path(__file__).resolve().parent.parent / "fixtures" / "project_v0_4_2.d50proj"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--tool", type=Path, required=True)
    arguments = parser.parse_args()
    sys.path.insert(0, str(arguments.reference.resolve()))
    sys.dont_write_bytecode = True
    from services.project_service import load_project

    with tempfile.TemporaryDirectory() as folder:
        target = Path(folder) / "native.d50proj"
        subprocess.run([str(arguments.tool.resolve()), str(FIXTURE), str(target)], check=True)
        native = load_project(target)
    original = load_project(FIXTURE)
    original.source_bank_path = Path(original.source_bank_path).name  # deliberately shortened
    original.project_path = native.project_path = None
    if native.snapshot() != original.snapshot():
        print("project content differs after the native round trip")
        return 1
    print(f"{native.occupied_count} patches and {len(native.reverbs)} reverbs identical")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
