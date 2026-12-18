# Implementierungsauftrag für Claude Code — D-50 Patch Librarian Native V1

**Auftraggeber:** TAUREON · **Datum:** 17.12.2026
**Rolle:** Claude Code implementiert (gewünschtes Modell Fable, falls im Client verfügbar/ausgewählt). Codex prüft danach unabhängig. Keine gemeinsame Schreibarbeit auf demselben Branch.
**Repo:** https://github.com/sscheidl/d50-patch-librarian
**Branch:** claude/native-v1-port (vorhanden; nicht neu erstellen)
**Verbindlicher Bauplan:** docs/D50_NATIVE_V1_BAUPLAN_v1_0.md
**Scope dieser Arbeit:** Portierung und Softwarevalidierung inklusive Protokollsimulation; kein echter MIDI-Sende-/Empfangstest, kein Release, keine SysexDB-Anbindung.

## Start

1. Im bestehenden lokalen D-50-Repository arbeiten oder einen neuen Clone in einem klar getrennten Projektverzeichnis erstellen. Zunächst git status, origin, existierende lokale Änderungen und AGENTS.md prüfen. Bei ungesichertem fremdem Arbeitsstand nicht resetten/stashen/überschreiben, ggf. eigener Worktree.
2. git fetch origin; vorhandenen Branch claude/native-v1-port auschecken bzw. mit Tracking aufsetzen. Prüfe den tatsächlichen Branch-HEAD und den Ausgangspunkt aus dem Bauplan. Den Zweig agent/phase4-midi-bank-transfer bzw. 608f76767ea9dfad5e6236acab275fffecd423cf nur lesend als Python-0.4.2-Referenz in einen separaten Worktree holen.
3. Bauplan vollständig lesen (nicht nur Zusammenfassung); zusätzlich Originalbauplan, alte Tests und die 0.4.2-Hardwarebefunde lesen. Synth Tool V4 an bb05a24e5c97ecf0cd1f48bdf6c2093fb56f9fc7 lesen: AGENTS, REUSE.md, ADR-0003, relevante andere ADRs/Qualitätsregeln, Header und Consumer-Tests; die präzisen Engine-Voraussetzungen verifizieren.
4. Existierende Windows-Entwicklungsumgebung nutzen (C++20/MSVC x64, CMake, Qt6 Widgets; ggf. bereits verfügbare Engine-Dependencies). Keine lokale Installation/Änderung von Treibern, Registry, WMS-Dienst/-API-Mode oder Windows-Konfiguration. Fehlendes SDK/Qt/MSVC dokumentieren, keine systemweiten Änderungen ohne Freigabe. Cloud/Ersatzumgebung: Core auf verfügbarer Plattform entwickeln, Windows-MSVC-Softwaretests über GitHub Actions; kein fingierter nativer Windows-Test.
5. Schreib als erste Umsetzung native/docs/STATUS.md und eine kurze ADR: Architektur, exakter Dependency-Pin, Ist-/Soll-Inventar, Gate-Plan, explizite Hardware-Grenze. Nicht nach dem Plan stehen bleiben.

## Umsetzung

Arbeite die Phasen 0–6 des Bauplans als tatsächliche Implementierung ab. Native Anwendung unter native/ neben dem unangetasteten Python-Projekt. Die alte 0.4.2 ist Referenzcode und Testquelle, nicht automatisch Wahrheit noch Produktions-Runtime. Qt-Model/View, domain/application/protocol/tranport getrennt halten, keine monolithischen Widgets/Controller. Nutze das CMake-Reuse-Paket TaureonMidiEngine 0.3.0 EXACT, revision-gepinnt, mit Core + WinMM und optional WMS; keine doppelte generische MIDI- oder SysEx-Implementierung, kein Python/Mido/RtMidi in der neuen App. D-50 Handshake bleibt explizites eigenes Protokoll oberhalb der Engine.

Beginne mit Core/Golden-Tests; dann Projekt/Datensicherheit/Offlineditor; erst danach nativer Engine-Anschluss und experimentelle Protokolle mit FakeTransport. Keine Annahme aus Tests heraus als Hardwarefähigkeit verkaufen. Implementiere Regressionen für alle audit findings und verifizierte Parametergrenzen. Vermeide Scope-Wachstum. Falls vollständige Hardware-/Windows-Validierung nicht möglich: sichere Softwareimplementierung fortsetzen, verbleibende Gate-Lücken mit konkreten Kommandos/Repro offenlegen.

Die wichtigsten Stop/Ask-Regeln:
- NIE reale MIDI-Ports öffnen/verbinden oder Nachrichten senden während unbeaufsichtigter Entwicklung; Tests ausschließlich isolierte Simulatoren bzw. offline. Keine automatische Hardwareproben, keine firmware-/treiber-/registry-/dienstbezogenen Schritte. Read-only Enumeration realer Ports nur nach separater Owner-Freigabe; CI ohne physisches MIDI.
- Keine irreversiblen Aktionen: kein main-Push, Merge, Force-Push, Löschen/Rebase fremder Branches, Tag, Release, Paketveröffentlichung, Änderung an Synth Tool V4 oder Repo-Einstellungen. Keine produktiven Secrets/privaten Dateien/Endpunktnamen in CI, Issues oder Commits.
- Keine Kosten verursachen, keine neuen externen Dienste/API-Keys, keine Freigabedialoge umgehen. Lokale Toolchain-/Dependency-Pfade prüfen, reproduzierbar dokumentieren. Lizenz- und Protokollunsicherheiten nicht raten; sichere Alternative oder BLOCKED dokumentieren. Stop nur an der konkret blockierten Aktion, unabhängige sichere Arbeiten fortführen.
- Kein Test-Hack, kein Deaktivieren relevanter Tests, kein erfundener GUI-/Hardware-Erfolg, kein übermäßig großzügiges catch-all, kein stilles Reparieren oder Normalisieren.
- Bei einem Architekturkonflikt oder erforderlicher Engine-Änderung begründet STOP/ASK für diesen Teil; einen kleinen Repro-Case berichten, keine Änderung an Engine-Repo.

## GitHub-Kommunikation (verbindlich)

- Einen bestehenden Draft-PR für claude/native-v1-port -> main verwenden; falls keiner existiert, einen eröffnen. Die Übergabe-Issue und den Bauplan verlinken. Keine weiteren konkurrierenden PRs auf main eröffnen, PR #1 unangetastet lassen.
- Pro Gate fokussierter Commit, push auf origin/claude/native-v1-port, native/docs/STATUS.md und kurzer Issue- oder PR-Kommentar: Phase, Ergebnis, Tests/Skips/Fehler, Commit-SHA, nächste Arbeit, Risiko. Keine vertraulichen lokalen Logs.
- Windows-CI am exakten HEAD prüfen, bei roten Runs Logs lesen und beheben, nicht nur Badge. Windows-CI auf Push/PR gezielt auslösen und Doppelruns/unnötigen Ressourcenbedarf vermeiden; Workflow mit minimalen Berechtigungen.
- Wenn der Agent unterbrochen wird oder das Kontingent endet, bis zum letzten sicheren, getesten Stand pushen und Übergabe im PR dokumentieren. Markiere PARTIAL/BLOCKED, nicht PASS. Der Auftrag ist umfangreich; Vollständigkeit in einer Nacht ist nicht garantiert.
- Am Ende Draft-PR aktualisieren: exakter HEAD, Testcommands, tatsächliche Resultate, Artefakt-/CI-Links, Architekturentscheidungen, offene Schwächen/Nachweise, Status der Phasen 0–6. Hardware/Gates 7 und SysexDB bleiben offen. Keine Selbstabnahme; Codex macht unabhängig Review. Hinterlasse eine klare Fortsetzungsanweisung.

## Review-Prioritäten für Codex (nach Claude)

1. Korrektheit/Protokollbelege: D-50 Adresse, Checksumme, Parameter, Frame-Klassifikation, Golden-Byte-Parität, Reverb- und Projektintegrität.
2. Shared Engine: tatsächlicher gepinnter Consumer und keine versteckte zweite generische Engine; native API/Callback/Lifetime, exakt gewählte Ports.
3. Datenverlust: staged Receive, dirty-state und Undo-Historie, Send nur Snapshot und ausdrückliche Bestätigung, Reverbwarnung, atomare Dateien.
4. Protokoll-Sicherheit: Handshake, ACK/ERR/RJC/Duplicate/Loss/Timeout, cancel/cleanup, adversariale Eingaben und FakeTransport.
5. GUI/Architektur/Wartbarkeit, native Build/CI und Paket-/Lizenznachweise. Windows-GUI und physische Hardware ausdrücklich separat.
6. Software-Review-Verdikt PASS/HOLD, P0–P3 mit Datei/Zeile/Repro; keine Änderungen am Claude-Branch, solange Claude läuft. Fixes/Retest nach Abstimmung über PR.

Beginne jetzt mit der Umsetzung. Nicht nur einen Plan oder Designentwurf liefern. Beende die Arbeit mit einem überprüfbaren Draft-PR, nicht mit einem automatischen Merge.
