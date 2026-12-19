"""Add the licences of all bundled third-party software to a finished build.

Usage: python scripts/collect_licenses.py dist/D50PatchLibrarian

The package itself is inspected, so the result covers exactly what is shipped.
Anything that cannot be matched to a licence stops the build.
"""

from __future__ import annotations

from collections.abc import Iterable
from importlib import metadata
from pathlib import Path
import re
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
TEXTS = ROOT / "packaging" / "licenses"
OWN_PACKAGES = {"app", "d50", "domain", "gui", "main", "midi", "services"}

# Shared libraries that are not Python modules: name pattern -> component.
PYTHON_LICENSE = "python/LICENSE.txt"
INCORPORATED = "python/incorporated-software.txt"
NATIVE_LIBRARIES = {
    r"python3\d*\.dll": ("Python", PYTHON_LICENSE),
    r"lib(crypto|ssl)-3.*\.dll": ("OpenSSL (Apache License 2.0)", PYTHON_LICENSE),
    r"libffi-8\.dll": ("libffi", PYTHON_LICENSE),
    r"(tcl|tk)86t\.dll": ("Tcl/Tk", PYTHON_LICENSE),
    r"zlib1\.dll": ("zlib", INCORPORATED),
    r"(msvcp140|vcruntime140(_1)?|ucrtbase|api-ms-win-.*)\.dll": (
        "Microsoft Visual C++ / Universal C Runtime",
        PYTHON_LICENSE,
    ),
}
# Libraries compiled into Python's own extension modules.
BUILT_IN = {
    "_bz2": ("bzip2", PYTHON_LICENSE),
    "_decimal": ("libmpdec", INCORPORATED),
    "_lzma": ("XZ Utils / liblzma", "xz.txt"),
    "pyexpat": ("Expat", "expat.txt"),
}


class MissingLicense(RuntimeError):
    """Something is shipped whose licence is unknown."""


VENDORED = "setuptools._vendor."


def module_owners() -> dict[str, metadata.Distribution]:
    """Map every installed module, including those inside setuptools, to its package."""
    owners: dict[str, metadata.Distribution] = {}

    def add(distributions: Iterable[metadata.Distribution], prefix: str = "") -> None:
        for distribution in distributions:
            for file in distribution.files or ():
                if file.suffix in {".py", ".pyd"}:
                    parts = [*file.parts[:-1], file.name.split(".")[0]]
                    if parts[-1] == "__init__":
                        parts.pop()
                    owners.setdefault(prefix + ".".join(parts), distribution)

    # Copies inside setuptools have their own version and licence, so they go first.
    vendor = metadata.distribution("setuptools").locate_file("setuptools/_vendor")
    add(metadata.distributions(path=[str(vendor)]), VENDORED)
    add(metadata.distributions())
    return owners


def license_text(distribution: metadata.Distribution) -> str:
    files = [
        file
        for file in distribution.files or ()
        if file.parts[0].endswith(".dist-info")
        and re.match(r"(licen[cs]e|copying|notice|copyright)", file.name, re.IGNORECASE)
    ]
    texts = [Path(distribution.locate_file(file)).read_text(encoding="utf-8") for file in sorted(files)]
    if not texts:
        raise MissingLicense(f"{distribution.metadata['Name']} has no licence file")
    return ("\n\n" + "=" * 78 + "\n\n").join(text.strip() for text in texts) + "\n"


def distributions_for(modules: Iterable[str]) -> list[metadata.Distribution]:
    """Return the packages that the given non-standard modules come from."""
    owners = module_owners()
    result: dict[tuple[str, str], metadata.Distribution] = {}
    for module in modules:
        top = module.split(".")[0]
        if top in OWN_PACKAGES or top in sys.stdlib_module_names:
            continue
        owner = owners.get(module)
        if owner is None:
            # Namespace packages such as "jaraco" have no code of their own.
            if any(name.startswith(module + ".") for name in owners):
                continue
            raise MissingLicense(f"No installed package provides the bundled module {module}")
        result[owner.metadata["Name"].lower(), owner.version] = owner
    return [owner for _, owner in sorted(result.items())]


def native_components(names: Iterable[str]) -> set[tuple[str, str]]:
    """Return (component, licence file) for DLLs and standard extension modules."""
    found = set()
    for name in names:
        module = name.split(".")[0]
        if name.lower().endswith(".pyd") and module in sys.stdlib_module_names:
            if module in BUILT_IN:
                found.add(BUILT_IN[module])
            continue
        for pattern, component in NATIVE_LIBRARIES.items():
            if re.fullmatch(pattern, name, re.IGNORECASE):
                found.add(component)
                break
        else:
            raise MissingLicense(f"Unknown bundled library {name}")
    return found


def collect(package: Path) -> Path:
    from PyInstaller.archive.readers import CArchiveReader

    executables = list(package.glob("*.exe"))
    if len(executables) != 1:
        raise SystemExit(f"Expected exactly one EXE in {package}")
    modules = set(CArchiveReader(str(executables[0])).open_embedded_archive("PYZ.pyz").toc)
    internal = package / "_internal"
    natives = []
    for file in internal.rglob("*"):
        if file.suffix.lower() not in {".dll", ".pyd"}:
            continue
        if file.suffix.lower() == ".pyd" and file.parent != internal:
            modules.add(".".join([*file.relative_to(internal).parts[:-1], file.name.split(".")[0]]))
        else:
            natives.append(file.name)

    components = native_components(natives)
    texts = {
        PYTHON_LICENSE: Path(sys.base_prefix, "LICENSE.txt").read_text(encoding="utf-8"),
        INCORPORATED: (TEXTS / "python-incorporated-software.txt").read_text(encoding="utf-8"),
    }
    rows = {(f"Python {sys.version.split()[0]}", PYTHON_LICENSE), ("Software incorporated into Python", INCORPORATED)}
    rows |= {row for row in components if row[0] != "Python"}
    for _, name in components:
        if name not in texts:
            texts[name] = (TEXTS / name).read_text(encoding="utf-8")
    # The PyInstaller bootloader is part of the EXE.
    for distribution in [*distributions_for(modules), metadata.distribution("pyinstaller")]:
        label = f"{distribution.metadata['Name']} {distribution.version}"
        name = label.replace(" ", "-") + ".txt"
        texts[name] = license_text(distribution)
        rows.add((label, name))

    target = package / "licenses"
    if target.exists():
        shutil.rmtree(target)
    for name, text in texts.items():
        path = target / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    width = max(len(label) for label, _ in rows) + 2
    overview = "".join(f"{label:<{width}}{name}\n" for label, name in sorted(rows, key=lambda row: row[0].lower()))
    (target / "README.txt").write_text(
        "D-50 Patch Librarian steht unter der MIT-Lizenz (siehe LICENSE im Programmordner).\n"
        "Das Programmpaket enthält die folgende Software Dritter. Die vollständigen\n"
        "Lizenztexte liegen in diesem Ordner.\n\n"
        "D-50 Patch Librarian is licensed under the MIT License (see LICENSE in the\n"
        "program folder). The package contains the following third-party software. The\n"
        "full licence texts are in this folder.\n\n" + overview,
        encoding="utf-8",
    )
    return target


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    try:
        print(f"Lizenzhinweise: {collect(Path(sys.argv[1]))}")
    except MissingLicense as error:
        raise SystemExit(f"Lizenz fehlt: {error}")
