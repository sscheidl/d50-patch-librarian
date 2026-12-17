# Status Native V1

Stand: 2026-12-17 · Branch `claude/native-v1-port` · Draft-PR #4 · Issue #3

| Gate | Stand | Nachweis |
|---|---|---|
| 0 Inventar und Architektur | umgesetzt | ADR 0001, `PROTOCOL_EVIDENCE.md`, CMake-Gerüst, Engine-Pin |
| 1 Core und Codec | umgesetzt | `d50_codec_tests`, `d50_bank_tests`, `d50_python_differential` |
| 2 Projekt und Anwendung | umgesetzt | `d50_application_tests`, `d50_storage_tests`, `PROJECT_FORMAT.md` |
| 3 Qt-Desktop | in Arbeit | – |
| 4 Engine-Integration | offen | – |
| 5 D-50-Protokoll | offen | – |
| 6 Release Engineering | offen | – |
| 7 Hardware und Review | **nicht Teil dieses Auftrags** | Codex/Owner |

## Verifizierte Ausgangspunkte

- `main` 45771364, Python 0.4.2 608f7676, Branch-Start cc54c083, Engine bb05a24e
- Referenztests Python 0.4.2 unter Windows: 98 bestanden
- Engine am Pin mit MSVC 2022 x64 gebaut und installiert (Debug und Release, WinMM, ohne WMS)

## Hardware

Es wurde kein realer MIDI-Port geöffnet, enumeriert oder beschrieben.
