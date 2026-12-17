# Status Native V1

Stand: 2026-12-17 · Branch `claude/native-v1-port` · Draft-PR #4 · Issue #3

Der geprüfte Commit und der Link zum CI-Lauf stehen in der Beschreibung des PR.

| Gate | Stand | Nachweis |
|---|---|---|
| 0 Inventar und Architektur | umgesetzt | ADR 0001, `PROTOCOL_EVIDENCE.md`, CMake-Gerüst, Engine-Pin |
| 1 Core und Codec | umgesetzt | `d50_codec_tests`, `d50_bank_tests`, `d50_python_differential` |
| 2 Projekt und Anwendung | umgesetzt | `d50_application_tests`, `d50_storage_tests`, `d50_python_reads_native_project` |
| 3 Qt-Desktop | umgesetzt, Sichtprüfung am Bildschirm offen | `d50_ui_tests` (offscreen), `d50_app_starts` |
| 4 Engine-Integration | umgesetzt, nur simuliert | `d50_midi_tests`, Builds mit WinMM und WMS |
| 5 D-50-Protokoll | umgesetzt, nur simuliert | `d50_protocol_tests`, `d50_midi_tests` |
| 6 Release Engineering | umgesetzt, kein Release | `.github/workflows/native.yml`, portabler Ordner mit SHA-256-Liste |
| 7 Hardware und Review | **offen** | Codex und Owner, siehe `HARDWARE_TEST_PLAN.md` |

## Verifizierte Ausgangspunkte

- `main` 45771364, Python 0.4.2 608f7676, Branch-Start cc54c083, Engine bb05a24e
- Referenztests Python 0.4.2 unter Windows: 98 bestanden
- Engine am Pin mit MSVC 2022 x64 gebaut, mit und ohne WMS

## Hardware

Es wurde kein realer MIDI-Port geöffnet, enumeriert oder beschrieben.

## Durchsicht vor der Übergabe

Eine zweite, unabhängige Durchsicht des Codes durch einen KI-Agenten fand acht Punkte und eine Lücke zum Bauplan. Alle
sind behoben, darunter:

| Befund | Behebung | Regressionstest |
|---|---|---|
| Ungespeicherte Notizen gingen bei Änderung von Bankname oder Device ID verloren | Details werden zuerst übernommen | `pending_details_survive_other_changes` |
| Nach Rückgängig einer Übernahme konnte Speichern die falsche Datei überschreiben | Datei gehört zum Dokumentstand | `undoing_an_adopted_bank_returns_to_its_own_file` |
| Empfangene Bank wurde verworfen, obwohl das Schließen abgebrochen wurde | Verwerfen ist der letzte Schritt | `a_received_bank_waits_for_the_user` |
| Qt-Fehlertexte konnten Ordnernamen ins Protokoll bringen | Ordner werden entfernt | `messages_about_locked_files_name_no_directory` |
| Porttest meldete Erfolg trotz Fehler beim Schließen | eigener Fehler | `a port test fails if a port cannot be closed` |

Das ersetzt nicht das Review durch Codex.

## Offen und bekannte Grenzen

1. **Kein Hardwarenachweis.** Alle Transferfunktionen sind als experimentell gekennzeichnet.
2. **Vorhören:** Python 0.4.2 zeigte am Gerät fehlende Partials und falsche Splits. Ursache unbekannt, nativ ungeprüft.
3. **Protokollquelle** ist die Anleitung des D-05. Fristen und Wiederholungsgrenzen sind eigene Wahl.
4. **Oberfläche** nur offscreen geprüft: native Dialoge, Skalierung auf mehreren Monitoren und Screenreader sind offen.
5. **WMS** wird gebaut, ist aber nicht im portablen Ordner, weil die Preview-Dateien nicht weitergegeben werden dürfen.
6. Lässt sich ein WinMM-Port nicht schließen, bleibt er laut Engine bis zum Programmende belegt.
7. Eine empfangene Bank liegt bis zur Übernahme oder zum Speichern nur im Arbeitsspeicher.
8. Programm nicht signiert; Projektlizenz noch nicht gewählt.

## Fortsetzung

1. Review durch Codex am Commit aus dem PR. Schwerpunkte: `src/protocol`, `src/midi/jobs.cpp`,
   `src/application/bank_release.cpp`, `src/storage/project_document.cpp`.
2. Manuelle Prüfung nach `TEST_PLAN.md`.
3. Hardwaretest nach `HARDWARE_TEST_PLAN.md`, Empfang zuerst, nur mit Freigabe des Owners.
4. Danach entscheidet der Owner über Lizenz, Signatur und Veröffentlichung.
