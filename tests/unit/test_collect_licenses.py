from __future__ import annotations

from importlib import metadata, util
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
spec = util.spec_from_file_location("collect_licenses", ROOT / "scripts" / "collect_licenses.py")
licenses = util.module_from_spec(spec)
spec.loader.exec_module(licenses)


def test_modules_are_matched_to_their_packages() -> None:
    pytest.importorskip("rtmidi")
    found = licenses.distributions_for({"mido.ports", "rtmidi._rtmidi", "gui.theme", "json.decoder"})
    assert [item.metadata["Name"] for item in found] == ["mido", "python-rtmidi"]
    text = licenses.license_text(found[1])
    assert "Christopher Arndt" in text and "Gary P. Scavone" in text


def test_unknown_contents_stop_the_build() -> None:
    with pytest.raises(licenses.MissingLicense):
        licenses.distributions_for({"unheard_of_module"})
    with pytest.raises(licenses.MissingLicense):
        licenses.native_components({"unheard_of.dll"})


def test_a_package_without_licence_file_is_rejected(tmp_path: Path) -> None:
    info = tmp_path / "bare-1.0.dist-info"
    info.mkdir()
    (info / "METADATA").write_text("Name: bare\nVersion: 1.0\n", encoding="utf-8")
    (info / "RECORD").write_text("bare-1.0.dist-info/METADATA,,\n", encoding="utf-8")
    with pytest.raises(licenses.MissingLicense):
        licenses.license_text(metadata.Distribution.at(info))


def test_every_referenced_text_is_in_the_repository() -> None:
    components = licenses.native_components(
        {"python312.dll", "libssl-3.dll", "tk86t.dll", "zlib1.dll", "VCRUNTIME140_1.dll", "_lzma.pyd", "pyexpat.pyd",
         "_decimal.pyd", "_socket.pyd"}
    )
    assert len(components) == 8
    for name in {name for _, name in components} - {licenses.PYTHON_LICENSE, licenses.INCORPORATED}:
        assert (licenses.TEXTS / name).is_file()
    incorporated = (licenses.TEXTS / "python-incorporated-software.txt").read_text(encoding="utf-8")
    assert "Stefan Krah" in incorporated and "Jean-loup Gailly" in incorporated
