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

## Review durch Codex

Das erste Review an `890afba` endete mit HOLD. Alle sieben Befunde sind behoben. Die Regressionstests schlugen am alten
Code fehl und bestehen jetzt.

| Befund | Behebung | Regressionstest |
|---|---|---|
| P1-01 Wartendes ACK bestätigte den nächsten Block | Reihenfolge des Eingangs statt Uhrzeit | `an ACK that was already waiting never confirms the next block`, `a late duplicate ACK is never reported as success` |
| P1-02 Nach Ablauf der Gesamtfrist ging noch ein Block hinaus | Prüfung vor jeder eigenen Nachricht | `no bank data leaves once the total time is up`, `the total limit also holds when the driver blocks while sending` |
| P1-03 Übernahme einer empfangenen Bank ohne Frage nach ungespeicherten Änderungen | Speichern, Verwerfen oder Abbrechen | `adopting_asks_for_unsaved_changes` |
| P2-01 Abbruch vor Beginn sendete WSD und RJC | Prüfung auch vor der ersten Nachricht | `cancelling before the first message sends nothing at all`, `lost input before the first message sends nothing` |
| P2-02 Sendeauftrag prüfte die Wertebereiche nicht selbst | Ablehnung vor dem Öffnen der Ports | `a bank with undocumented values is refused before any transport exists` |
| P2-03 Hoher Sequenzwert ergab nach dem Speichern eine unlesbare Datei | Neunummerierung, Probelesen vor dem Schreiben | `accepted_sequences_survive_editing`, `an_unreadable_result_never_replaces_the_file` |
| P2-04 Unbekannte Felder in Reverb-Einträgen gingen ohne Hinweis verloren | Hinweis und Sicherung | `unknown_reverb_fields_are_reported_and_backed_up` |

Dazu zwei kleine Punkte aus der Übergabe: „Speichern unter“ nennt die angelegte Sicherung, und ein altes Projekt lässt
sich auch dann am selben Ort speichern, wenn seine Datei inzwischen fehlt.

Das zweite Review an `8290ecd` bestätigte sechs Behebungen und endete wegen drei neuer Befunde erneut mit HOLD. Auch sie
sind behoben, mit Regressionstests, die vorher fehlschlugen.

| Befund | Behebung | Regressionstest |
|---|---|---|
| R2-P1-01 Geteiltes altes ACK bestätigte den nächsten Block | der Beginn einer Nachricht entscheidet, nicht ihr Ende | `an ACK that began before a block was sent never confirms it`, `an ACK and the start of the next one in a single driver buffer are told apart` |
| R2-P1-02 Wartendes RJC hielt den nächsten Block nicht auf | erst allen Eingang auswerten, dann höchstens eine Nachricht senden | `a rejection that is already waiting stops the next block` |
| R2-P2-01 Verspätetes ACK umging die Antwortfrist | Zeitpunkt des Eingangs wird mitgeführt | `the answer timeout holds even if the job is late`, `an answer counts by the time it arrived` |

Das dritte Review an `a0304ae` bestätigte alle zehn Behebungen und endete wegen eines P2-Befunds mit HOLD. Er ist behoben,
ebenso eine verwandte Lücke beim Empfang, die bei der Korrektur auffiel. Das Ergebnis des vierten Reviews steht noch aus.

| Befund | Behebung | Regressionstest |
|---|---|---|
| R3-P2-01 Eigenes RJC ging hinaus, obwohl ein RJC des D-50 schon wartete | es ersetzt den eigenen, noch nicht gesendeten Abbruch | `a waiting rejection also replaces an abort of our own`, `a rejection voids our own one as long as it has not left` |
| Beim Empfang wurde ein RJC direkt nach der Ankündigung ignoriert | die Sitzung beginnt mit der Ankündigung | `a dump that is announced and rejected at once is not answered`, `a rejection counts from the announcement of a dump on` |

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

1. Viertes Review durch Codex am Commit aus dem PR. Schwerpunkte: `src/protocol`, `src/midi/jobs.cpp`,
   `src/application/bank_release.cpp`, `src/storage/project_document.cpp`.
2. Manuelle Prüfung nach `TEST_PLAN.md`.
3. Hardwaretest nach `HARDWARE_TEST_PLAN.md`, Empfang zuerst, nur mit Freigabe des Owners.
4. Danach entscheidet der Owner über Lizenz, Signatur und Veröffentlichung.
