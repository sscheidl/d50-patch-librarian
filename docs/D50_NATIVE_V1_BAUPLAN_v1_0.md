# Roland D-50 Patch Librarian — Native V1: Bauplan v1.0

**Datum:** 17.12.2026 · **Status:** Implementierungsauftrag, noch keine Freigabe
**Product Owner:** TAUREON · **Implementierung:** Claude Code (Fable, sofern ausgewählt) · **Unabhängige Prüfung:** Codex

## 1. Ziel, Produktgrenze und Entscheidungsrahmen

Der D-50 Librarian bleibt ein eigenständiges, offline nutzbares Windows-Desktopprodukt mit eigener EXE. Er wird von Python/Tkinter/Mido auf C++20, Qt 6 Widgets und CMake portiert. Die generische MIDI-/SysEx-Engine des TAUREON Synth Tool V4 wird als echte gemeinsame CMake-Abhängigkeit verwendet, nicht abgetippt, nicht geforkt und nicht durch einen zweiten MIDI-Stack ersetzt. D-50-spezifische Codec-, Bank-, Reverb- und Protokolllogik bleibt im Librarian. Die bestehende 8×8-Interaktion und Arbeitsabläufe bilden die funktionale Referenz, nicht zwingend das pixelgenaue Layout.

Nicht im Scope: universeller Patch-Editor, DAW, Firmware, D-550/D-05/VC-1 pauschal als kompatibel ausweisen, Neuentwicklung der TAUREON-Engine, Treiberinstallation, Konten, Cloud, SysexDB/API/OAuth, Veröffentlichung einer Release-Version. SysexDB ist höchstens eine spätere, optionale Importquelle; ohne Netzwerk muss das gesamte Kernprodukt funktionieren.

Zielversion: Native V1; erste prüfbare Software-Inkremente als 1.0.0-alpha.1 vorschlagen, keine öffentliche Veröffentlichung und keine Tags ohne Owner. Die Versionsnummer an nur einer Stelle pflegen. Die noch nicht freigegebene native Version darf nicht als stabil oder hardwareverifiziert dargestellt werden.

## 2. Verbindliche Ausgangspunkte (vor Beginn erneut gegen origin verifizieren)

| Quelle | Referenz | Bedeutung |
|---|---|---|
| D-50 main | 45771364ac0142a61522f9cf8791a2444774d09a | veröffentlichte Python 0.2.1; README-Preview aus Oktober |
| D-50 Release | v0.2.1-beta.1 | Windows-Beta ohne Senden/Empfangen, unsigned |
| D-50 Draft-PR #1 / agent/phase4-midi-bank-transfer | 608f76767ea9dfad5e6236acab275fffecd423cf | Python 0.4.2, funktionale und protokolltechnische Referenz; NICHT ungeprüft mergen |
| TAUREON Synth Tool V4 main | bb05a24e5c97ecf0cd1f48bdf6c2093fb56f9fc7 | gemeinsame Engine 0.3.0, WMS Preview 11, Stand 12.10.2026 |

Links:
- https://github.com/sscheidl/d50-patch-librarian/pull/1
- https://github.com/sscheidl/TAUREON-Synth-Tool-V4/blob/bb05a24e5c97ecf0cd1f48bdf6c2093fb56f9fc7/docs/engine/REUSE.md
- https://github.com/sscheidl/TAUREON-Synth-Tool-V4/blob/bb05a24e5c97ecf0cd1f48bdf6c2093fb56f9fc7/docs/architecture/adr/ADR-0003-export-generic-midi-engine.md
- Synth Tool an derselben Revision: AGENTS.md, docs/status/PROJECT_STATE.md, docs/status/WMS_PREVIEW11_20261012.md, docs/process/QUALITY_POLICY.md, relevante ADRs, include/taureon/transports/IMidiTransport.hpp, include/taureon/core/transfer/TransferEngine.hpp, tests/consumer.
- D-50: CODEX_Roland_D50_Patch_Librarian_Bauplan_v1_1.md, README, ROADMAP, CHANGELOG; auf 0.4.2 zusätzlich HARDWARE_TEST.md, BANK_TRANSFER_TEST.md; vollständig d50/, domain/, services/, midi/, tests/ lesen. Roland-Originaldokumentation als maßgeblicher Protokollbeleg heranziehen; Aussagen des alten Codes nicht blind als Gerätespezifikation behandeln.

Der Vorab-Audit (Python 3.12 unter Linux, synthetische Fixtures) ergab 52 passed + 1 Windows-skip für 0.2.1 und 93 passed + 5 Windows-skips für 0.4.2, jeweils 0 failed. Kein realer D-50 getestet. Bestehende Tests sind wertvoll, aber kein Beleg für richtige Hardwaresemantik. Beide Quellstände und vorhandene Tags/Assets bleiben erhalten. Bei einem abweichenden Remote-HEAD die Differenz dokumentieren, nicht fremde Arbeit überschreiben; die Referenz-SHAs sind reproduzierbare Baselines.

## 3. GitHub- und Arbeitsorganisation

- Implementierung ausschließlich auf claude/native-v1-port (von main abgezweigt); zuerst aktuellen Remote-Branch holen, Arbeitsbaum/AGENTS.md prüfen. Kein force-push, keine Änderungen an main oder Repo-Einstellungen, kein Auto-Merge. PR #1 bleibt unangetastet.
- Neue native Anwendung zunächst in native/ (eigenes CMake-Projekt, native/README.md usw.); vorhandene Python-Dateien nicht entfernen oder umbauen. Root-README darf nach Implementierung lediglich sauber zwischen bestehender Beta und experimentellem Native-Projekt unterscheiden. Archivierung/Default-Umstellung erst nach Review/Owner-Entscheidung.
- 0.4.2-Referenz z.B. mit git worktree in getrenntem *lokalem* Arbeitsverzeichnis prüfen; nicht in den neuen Branch hineinmergen. Nur rechtmäßig nutzbare, nachweislich synthetische Fixtures übernehmen; keine kommerziellen Soundbänke, fremden Dumps, binären proprietären Assets, Nutzerpfade oder Geheimnisse committen. Lizenz des D-50 ist noch TBD; die MIT-Lizenz/Notices der übernommenen Engine erhalten. Keine neue Gesamtprojektlizenz eigenmächtig festlegen.
- Je Phase überschaubare, konsistente Commits und Tests, push auf denselben Branch. Kein paralleler Zugriff zweier schreibender Agenten. Draft-PR gegen main aufmachen bzw. bestehenden Draft weiterführen; Issue verlinken; keine Freigabe/Merge durch Claude.
- native/docs/STATUS.md: fortlaufend Gate, HEAD, Befunde, reale Befehle, Exit-Codes, Testanzahl, skips, Risiken, nächste Arbeit, offene Entscheidungen und Reviewer-Hinweise. Jeden erreichten Gate-Stand als Issue/PR-Kommentar zusammenfassen. Kein ungeprüfter Erfolgsclaim, keine privaten Diagnosedaten.
- Kompilierbarkeit ist nach jedem implementierenden Schritt Ziel; bei Blockade native/docs/STATUS.md mit genauem fehlenden Tool/SDK und Fortsetzungsanweisung aktualisieren; unabhängige Phasen weiterarbeiten, wenn sicher möglich. Nicht aufgrund fehlender Hardware die gesamte Implementation stoppen.

## 4. Architektur und Abhängigkeiten

Vorgeschlagene Struktur (kleine, begründete Anpassungen zulässig):
- native/CMakeLists.txt, CMakePresets.json: C++20, MSVC x64 (v143 oder verifizierter kompatibler Toolchainstand), Qt 6 Widgets, CTest, dokumentierte Abhängigkeiten, Warnungen und Tests. Offline-Core auch ohne Qt/Windows baubar machen, sofern möglich.
- native/include/d50/, src/d50/: pure D-50-Core-Library; Adressarithmetik, Checksumme, Klassifikation, Codec, Domänenmodelle, Reverb-Abhängigkeiten; keine Widgets, native MIDI-API, Dateidialoge oder Netzlogik.
- native/src/application/: Projekt-/Dateiservices, Undo/Redo, Import-/Export-Transaktionen, Port-/Operationscontroller, UI-unabhängige Geschäftslogik.
- native/src/protocol/: D-50 Handshake/Temporary-Area-Session, explizite Zustandsautomaten und Fristen. Über generischen Transport/Capture, nicht direkt auf WinMM/WMS. Eventquelle und Uhr injizierbar für deterministische Tests.
- native/src/ui/: Qt Model/View für 8×8-Bank und Auswahl, Controller/Dialogs, Details, MIDI-/Diagnoseansicht; keine SysEx-Byteoperationen oder Handshake-Logik in Widgets; responsive GUI, klare Fehlermeldungen, Fortschritt, Abbruch.
- native/tests/: unit, codec golden, project, protocol fake-transport, GUI offscreen, consumer/package, eigenständige opt-in hardware-Pläne. Fixtures und Herkunftsmanifest.
- native/docs/: ADR(s), Architektur, Protokollbelege, STATUS.md, Test- und Hardwareplan, Build-/Installationsanleitung, Changelog.

**TAUREON Midi Engine:** Paket 0.3.0 EXACT und exakte Git-Revision unveränderlich pinnen. Das interne CMake-Paket ist explizit kein stabiler öffentlicher SDK/ABI-Vertrag. Zielnamen TaureonMidiEngine::MidiEngine, ::WinmmTransport (Komponente WinMM) und optional ::WmsTransport (Komponente WMS). Consumer ohne Qt beim Engine-Build nachweisen; derselbe MSVC/STL, Runtime und Architektur in statischer Engine und Consumer. Keine Mido-, python-rtmidi-, PortMidi-, midi.exe-, IPC- oder selbstentwickelte native MIDI-Backends. Python ist nur optional als Referenz/Testgenerator außerhalb des Produkt-Runtimes zulässig.

Engine aus gepinntem, separat ausgechecktem Synth Tool nach dessen REUSE.md installieren (oder reproduzierbar denselben Pin als Source-Build konsumieren); D-50-CMake nimmt ein dokumentiertes CMAKE_PREFIX_PATH/Toolchain-Preset. Keine lokale absolute Pfadvorgabe, kein Git-Submodule-/FetchContent-Autodownload eines beweglichen main; keine temporären Hardcodes. Optionaler reproducible bootstrap darf nur exakte Revision und verifizierte Dependencies benutzen. Der Offline-Editor muss ohne verfügbare native Ports und ggf. ohne WMS nutzbar bleiben. Native Windows-Integration mit mindestens WinMM; WMS separater Build-Preset/CI-Job mit der für den Pin dokumentierten Preview-11-Akquisition/Hashprüfung. Keine Änderung oder stillschweigende Aktualisierung der Engine selbst. Falls der Consumer-Vertrag nicht genügt, Befund mit minimalem reproduzierbarem Test als separate Engine-Issue melden, D-50-Seite sauber entkoppeln; kein fremder Engine-Patch ohne Auftrag.

**Transport und D-50-Protokoll bewusst unterscheiden:** Die Engine stellt IMidiTransport, SysExStreamParser/SysExCaptureSession, Loss-Marker, SysEx7/UMP-Umsetzung und TransferEngine (geordnetes Senden, Pacing, Progress, Cancellation) bereit. TransferEngine ist ein one-shot Worker; ein angenommenes send() ist weder ein physischer Hardware-ACK noch Readback. Für bidirektionales Roland-WSD/DAT/EOD/ACK/ERR/RJC ist ein eigener D-50-Protokollautomat oberhalb desselben IMidiTransport nötig, nicht blind generische Liste aller Frames senden. Transport-Owner serialisiert enumerate/open/send/close/destruction; callbacks können worker/synchron sein, nur in bounded Queue übernehmen, niemals send/close/wait/destruction werfen/blockieren aus callback; gecaptureter Zustand über Callback-Quieszenz/Destruktion hinaus korrekt halten. Kein reentrantes UI-Abhängigkeitsmodell, kein detach-and-forget Thread; eindeutige Job-ID, sichere Abbruch-/Join-/Close-Reihenfolge. Ein blockierendes natives send() kann Engine-Timeout verlängern; nicht mit unbedingtem Hard-Timeout werben.

## 5. Funktionsumfang und Datenvertrag

### 5.1 Codec & Dateiformate

Aus alter 0.4.2 und Original-Roland-Belegen verifizieren; Begriffe/Offsets nicht aus Erinnerung raten. Baseline: Roland Manufacturer 41h, Modell 14h, Device 00h–1Fh, DT1 12h; F0/F7, 7-bit Adressen/Databytes, Roland-Checksumme; Realtime-Verarbeitung nach MIDI-Regeln. Vollbank: 64 × 448 Byte Patches + 16 × 376 Byte Reverbs 17–32 = 34.688 Byte Nutzdaten; Speicher 02 00 00–04 0E 7F; kanonisch 136 DT1-Frames, 36.048 Byte Dateilänge. Einzelpatch: 7 × 64 Byte, Temporary-Area 00 00 00–00 03 3F, kanonisch 518 Byte, Patch-Common zuletzt. Import auch exakt slot-ausgerichteter Memory-Patches; Adressrekonstruktion statt Dateigrößenheuristik. Vollständigkeit, Grenzen, Device-ID-Konsistenz, Prüfsummen, identische/widersprüchliche Überlappungen, korrekter D-50-6-Bit-Namenszeichensatz, Umbenennung nur der Namensbytes. Alternative Segmentierung/Reihenfolge muss bei identischem adressiertem Inhalt gleich dekodieren. Dokumentiere Raw-SysEx vs Handshake-Frame und unterstützte Importvarianten; .mid, Archive und Teilbanken zunächst als nicht unterstützt diagnostizieren, nicht still reparieren.

Zwei Ebenen: strukturell gültig != semantisch für exakt dieses Ziel sicher sendbar. Prüfe belegte Wertebereiche und reservierte Bits/Felder anhand Originaldokumentation; unbekannte/unbelegte Bytes bytegenau erhalten, niemals spekulativ normalisieren. Unsichere Semantik im Inspektions-/Importmodus klar kennzeichnen, Hardware-Senden blockieren, bis Regeln verifiziert sind. Ein Klassifikator darf keine voll unterstützte, importierbare Datei behaupten, wenn notwendige Dekodierung fehlschlägt. Fehler mit Byte-/Frame-/Adresskontext. Harte, dokumentierte Obergrenzen für Dateigröße, Anzahl Frames, Queue-/RAM-Zuwachs und Projekt-JSON/Base64; begrenzte Ressourcen auch bei bösartig großen oder abgeschnittenen Eingaben. Keine automatische MIDI-Aktion beim Dateiöffnen.

Beispiele aus Audit: synthetischer Patch mit Key Mode 127 und Reverb Balance 127 ging durch alten Codec; gespeicherter Reverb Type 127 wurde als supported klassifiziert, dann beim Import abgelehnt. Neue Tests für die bestätigten Wertebereiche und konsistente Diagnose einbauen; Spezifikationslücken ausdrücklich kennzeichnen.

### 5.2 Bankprojekt und Reverb-Kontext

64 Slots, echte freie Slots getrennt von belegtem INIT SAW; neue/leere, importieren/single/Folder/aus Bank (Auswahl, nicht still erste N bei Teilauswahl), Bank öffnen, umbenennen, Kategorien, Bewertungen, Notizen, Originalreihenfolge, Drag/Drop move/swap, Keyboard, Sort/Copy/Cut/Paste/Duplicate, Clear/Init und Delete+Shift bewusst getrennt, Undo/Redo min. 100, Dirty-State, Save/Save As, Export ausgewählter/aller Patches und vollständiger Bank. Operationen transaktional/undoable, keine stillen Teiländerungen oder Datenverluste, Konflikt-/Kapazitätsvorschau, Zielname bei Kollision/Overwrite bestätigen.

Bestehendes .d50proj JSON-Schema v1 aus 0.2.1 und 0.4.2 einlesen; Raw Base64, Metadaten, Device ID, Quelle, Sequenz, Reverb-Bytes etc. erhalten. Alte Bewertung 0 und Skala der 0.2.1 eindeutig migrieren (0.4.2 mappt 0 auf 1; verlustarme transparente Policy dokumentieren und testen). Die Statusberechnung nicht fremdem gespeicherten Status blind glauben; Original-Reverb-Hash/Provenienz von der Zielbank trennen; alte Datei ohne Hash konservativ SOURCE_MISSING bei nicht nachweisbarem Original, nicht aus aktueller Zielbank erfinden. Neue Version nur bei nötiger Schema-Erweiterung, vor Migration Original bewahren; Roundtrip und Importvalidierung definieren, keine stillen Änderungen an alten Dateien. Atomare Speicherung (z.B. QSaveFile mit direct-write-fallback aus, Fehler sauber behandeln), bestehendes Projekt bei Fehlschlag erhalten, sichere Dateinamen und expliziter Overwrite. Keine persistenten sensiblen absoluten Pfade in geteilten Diagnosen.

Reverb 1–16 fest; 17–32 globale bankabhängige Daten. Missing/Conflict/Resolved anhand tatsächlicher Quelle und Hash. Konflikte und fehlende Quellen bei Export **und** Hardware-Send gleich behandeln; nicht beim Speichern/Reload oder Rename löschen. Kein unbemerkter Reverbwechsel, fehlende Basis verhindert Vollbankexport. Bytegenaues Reverb-Memory. INIT SAW aus 0.4.2 erst auf Basis der dokumentierten Parameter und unabhängigen Tests übernehmen; hörbare Funktion auf realer Hardware bleibt unbestätigt. Beim Füllen leerer Slots expliziten Modus/Bestätigung, nicht still Daten überschreiben.

### 5.3 GUI

Eigenständiges, aufgeräumtes Qt-6-Desktopfenster mit klarer 8×8-Bank als Hauptansicht, links Quellen/Projekt/Import, rechts Patchdetails und Reverb-Status, Menü/Toolbar mit bekannten Aktionen, MIDI-Verbindung/Transfer und Diagnose in eigenen Ansichten. Dichte, lesbare Qt-Widgets, sinnvolle Tastaturbedienung, Mehrfachauswahl, klarer disabled state, barriereärmere Statussymbole plus Text (nicht nur Farbcodes); 100/125/150/200 % Skalierung, Minimumgröße und Scroll-/Resizeregeln. Keine riesige MainWindow-Controllerklasse. Keep GUI controls and menus aligned with domain commands. Language: zunächst Deutsch analog der alten App, String-Ressourcen/Qt tr() für spätere Übersetzung. Keine dekorativen oder inaktiven Funktionen, keine ungewollte Änderung des gewohnten Arbeitsablaufs. Abweichungen notieren. Keine externe Website, kein Auto-Login.

### 5.4 MIDI-Port- und Session-Konzept

Generic Engine demonstrierbar im ausführbaren Consumer; genaue backend-spezifische RouteIdentity statt Namens-/Index-Matching, RX und TX separat wählbar, Backend explizit sichtbar, keine automatische Portöffnung/Fallback auf falschen Port. WMS optional; Auto darf nur das Backend enumerierend wählen und bei Fehler/keinen Routen WinMM anbieten, nie verbinden. Routen persistiert über Enginevertrag; Unverfügbarkeit/Mehrdeutigkeit -> explicit reselect, kein stilles Fallback. Device-ID explizit 00h–1Fh mit verständlicher Zuordnung zum Basic Channel laut Originalmanual. Öffnen/Schließen, Diagnose und Busy-Gating zentral, bei falscher Device-ID vor Portöffnung validieren. Fehlerpfade schließen beide Ports; keine native Endpoints außerhalb des expliziten Nutzerworkflows öffnen. Keine Port-, Treiber-, Registry-, Dienst- oder Firmwareänderungen. Diagnostik: Zeit, Job-ID, Transportstatus, Nachrichten-/Byte-/Drop-Counts, Adressen/Checksummen, Timeout/ACK/ERR, RX/TX, keine privaten Endpoints/Dateien in öffentlich hochgeladenen Logs.

### 5.5 Temporary Buffer und Bulk-Transfer

Temporary Preview: ausschließlich verifizierte sieben Temporary-Adressen, expliziter Trigger, validierte Patchdaten, niemals Reverb-Memory oder Patch-Memory, einstellbares dokumentiertes konservatives Pacing (alte Referenz min. 20 ms, keine aggressive Optimierung), letzter Frame/settle, kein automatisches Note-On. Keine behauptete akustische Korrektheit ohne D-50-Test; sichtbarer Status experimentell / Transport angenommen != am Gerät bestätigt. Reverb 17–32 wird nicht mitgesendet; klare Statusinfo. RQ1-Readback der Temporary-Area nur nach Beleg für den D-50, adressbegrenzt und read-only, erst als optionale diagnostische Erweiterung; nicht automatisch raten. Vergleiche bei späterem Hardwaretest Paketfolge, Device-ID, Header/Checksummen, Transfer-Timing, Zustand/Partials, Split/Layer und Readback; keine voreiligen Ursachenbehauptungen.

Full bank: explizite Zustandsmaschine für WSD/DAT/EOD/ACK/ERR/RJC nach Roland-Dokumentation und 0.4.2. Bei senden: erwarteten ACK pro Block, bounded retries bei belegter ERR-Semantik, monotone deadlines inkl. Gesamtzeitlimit, Cancellation, Filter auf genaues Gerät/Command/Phase, stale input/echo unterscheiden, unerwartete Nachrichten und Dubletten sauber protokollieren; kein ACK aus fremder Session akzeptieren. Bei empfangen: validiere angekündigten Adressraum/Größe, je Frame Checksumme, Begrenzung auf Bankbereich, eindeutige vollständige 34.688 Bytes, bounded duplicates/Overlaps, Loss-Marker -> Fehler; validiere Vollbank vor Übergabe. Hardwareprotokoll-ACK kann Datenannahme bestätigen, nicht klangliche Übereinstimmung. Abbruch/RJC/Timeout: fehlsicher beenden, keine automatische Wiederholung oder erneutes Senden; Risiko möglicherweise teilweise überschriebener Hardwarebank deutlich kommunizieren.
- Receive staged in separate result; keine Ersetzung aktueller Arbeitsbank während Operation. Bei Abschluss nur auf unverändertem Bestandsprojekt und expliziter Übernahme; bei zwischenzeitlichen Änderungen Konflikt/Save As/Import neuer Bank; Undo-Historie nicht still verlieren. Sperre neue Edit-Sessions/Dateiwechsel während destruktiver Übernahme oder tracke Projektgeneration. Während Transfers keine konkurrierende MIDI-Aktion, keine Reentranz über Hotkeys, close nur nach sauberer Beendigung.
- Send only immutable snapshot; deutliche Warnung 64 Patches UND Reverbs, richtige Ports/Device ID, fehlende/inkonsistente Reverb-Abhängigkeiten, verifiziertes Backup/Memory Protect und B.Load. Software darf keine Speicher- oder Schutzfunktion selbst toggeln. Destruktive reale Test-MIDI-Ausgabe ist NICHT Teil dieses Auftrags.

## 6. Phasen und Gates

| Phase | Ergebnis / Abnahmekriterien |
|---|---|
| 0 Inventory & Architecture | Remote-SHAs verifiziert; alte Tests/Fixtures/Features und Lizenz-/Provenienz inventarisiert, Toolchain geprüft, ADR mit Ziel-/Engine-Grenze und risikoarmen Entscheidungen, Architekturdiagramm, Testmatrix, native CMake-Skeleton. Alte App unverändert. |
| 1 Core/Codec | Golden fixtures und Byte-Parität Python↔C++ für unterstützte validierte Formate. Negative/abweichend segmentierte Tests, unabhängige Roland-Spezifikationschecks; deterministische Fehler; baubarer CTest-Core ohne GUI/MIDI-Hardware. |
| 2 Project/application | .d50proj v1 Imports beider Python-Stände, verlustarme Migration, Undo/Redo, Atomizität, Fehlersicherheit, Reverbkontext/INIT, alle Offline-Workflows. Geschäftslogik außerhalb Widgets. |
| 3 Qt Desktop | Native EXE startet ohne Gerät; Bankmatrix und vollständige Offline-Bedienung, offscreen Smoke/Widget-/Modeltests, UI-Fokus/-Skalierung dokumentiert. Native visuelle Prüfung später ausdrücklich offen, Screenshots falls verfügbar mit Testdaten. |
| 4 Shared MIDI Engine integration | Pin/Vertrags-Consumer belegt, WinMM und optional WMS gebaut sofern Voraussetzungen; FakeTransport-Simulation und Portidentitäts-/Lifetime-/Cancel-/Failure-Tests. Kein eigener Transport. |
| 5 D-50 protocol | Fake-D-50 für Preview und Bulk TX/RX mit echten Protokollframes, Fehler-/Deadline-/Loss-/Duplicate-/Resource-Lifetime-Tests. Receive/Send Save-Safety + Reverbwarnung. Read-only hardware plan, keine echten Übertragungen. |
| 6 Release engineering | Windows-MSVC-CI (Debug/Release oder dokumentierter Scope), CTest, Release-Build und portable Qt-Paket probeweise, Dependency-/Lizenznachweise, SHA256-Manifest, Dokumentation, Open blockers. Kein Release-Upload/Tag. |
| 7 Realhardware/Review | Codex unabhängige Prüfung des exakten PR-HEAD; Owner entscheidet über visuelle Windows- und physische D-50-Hardwaretests. Nicht nachts automatisieren. |
| 8 optional future | SysexDB/API nur nach separatem Auftrag und Risiko-/Lizenzprüfung; Architekturgrenze für beliebige Importquellen. Nicht implementieren. |

Phasen nacheinander in funktionsfähigen Inkrementen umsetzen. Gates sind belegte Ergebnisse, keine bloßen Checkboxen. Wenn Windows/Qt/WMS lokal fehlt, Linux-Core separat belegen und Windows-CI für Software nutzen; Hardware/visuell nicht als bestanden verbuchen. Wenn unklarer protokollrelevanter Datenbereich, fail closed und gezielten Blocker notieren; übrige sichere Arbeit weiterführen.

## 7. Testmatrix / Akzeptanz

- Golden: unabhängiger Fixturegenerator aus Altprojekt, 64-Patch/16-Reverb-Bytevergleich, Canonicalisierung 36.048/518 Byte, Adresse/Carry-Grenzen, Patchname/6-bit, Einzelpatch vs Memory-slot, alternative Frameaufteilung, Realtime, unterschiedliche Devices, Fremdmodell, unvollständig, invalid checksum, Überschneidungen, Bounds; Raw Bytes nicht aus UI regenerieren. Roundtrips dürfen gemeinsame Implementierungsfehler nicht maskieren: unabhängige Golden-Bytes, Datenblätter und Python-Differenztest kombinieren. Keine unlizenzierte Presetdistribution.
- Regressionen: Klassifikator/Decoder konsistent; falsche nachgewiesene Parameterbereiche blockieren; overlong input/value/JSON; 0.2.1 Reverbkonflikt nicht vergessen, 0.4.2 Hash über Save/Reload; Backwards-Compatibility, Metadaten/Rating, Rename Byte-only, Exportname-Kollision, Disk Error, Undo/Redo, Kapazitätsgrenze und Dirty State.
- FakeTransport/Protokoll: Autonutzung nie, konsistente Portidentität, Receive-first, ACK/ERR/RJC/Retry, falsche Device/Adresse/Größe/Checksumme, stale/late/foreign/echo inputs, Overlap/Duplicate/Queue overflow, fehlendes EOD/ACK, Gesamttimeout, Cancel in jeder Phase, Portfehler in open/send/close, keine Portlecks bei Preflight-Fehlkonfiguration, keine fremden oder veralteten Callback-Jobs, GUI in-flight edits nicht überschreiben, Busy-Sperre inklusive shortcuts. Tests deterministisch ohne reale Wartezeiten, kein fragiler sleeps-only Ansatz.
- GUI: Model/View Tests und Qt offscreen (nicht native visuell), unsaved changes Confirm/Cancel, 64er Matrix, Mehrfachauswahl, Drag/Drop und Keyboard, Import/Export, Reverbkonflikte, Status. Native DPI/GUI und tatsächliche MIDI-Nutzung als offene Owner-Tests.
- CI: prüft exakten HEAD, status/logs ansehen, CTest-Zählungen und übersprungene Tests dokumentieren; WMS fehlt -> eigener expliziter Skip/HOLD, nicht falscher PASS. Nur gepinnte, rechtmäßig redistributierbare Laufzeitbestandteile; WMS-API DLL/PRI im Release gemäß REUSE.md NICHT redistribuieren. WinMM native Windows-Basis. Keine Installation oder Treiberkonfiguration durch CI.
- Qualitätsziel: Fehler über Result/Error, RAII, value semantics/immutable payloads, std::span/checked sizes, bounded queues, klare Module, Compilerwarnungen prüfen, keine Catch-all-Verschleierung, keine ignored returns, statische Analyse/Sanitizer soweit verfügbar. Unit-Tests für neue Logik, Regressionsnachweis mit Test vor/zu Fix, kein Überspringen bestehender Tests zum Grünfärben.

## 8. Hardwareabnahme — später durch Owner (gesonderte Freigabe)

1. Read-only Portenumeration und Verfügbarkeit, keine Portöffnung automatisch; richtigen D-50, Firmware, Routing und Gerät-ID dokumentieren.
2. Bestehende 64er-Bank mit unabhängig bewährtem Tool sichern und Rücklesbarkeit prüfen. Ohne valides Backup keine Schreibversuche.
3. Empfang zuerst; Datei-/Payloadvergleich und mehrere Namen/Reverbs. Keine Veränderung der Hardware bei geschlossenem/abgebrochenem Empfang.
4. Temporary Preview in gezielt gewähltem Test mit Reverb 1–16, manuell spielen; Layer/Splits/Partials, Timing, falls spezifikationskonform Readback. Keine direkte Banküberschreibung.
5. Vollbank-Schreibtest erst nach erfolgreich geprüftem Empfang und Backup, explizite Hardwarefreigabe, korrekter B.Load/Memory Protect, Rücklesen und Bytevergleich des gesamten Bankinhalts. Bei Fehler Stopp, nicht automatisch retry.
6. Nur reale protokollierte Ergebnisse sind Hardware-PASS; andernfalls Feature klar als experimentell kennzeichnen bzw. Schreibfunktion gesperrt lassen.

## 9. Definition of Done / Übergabe an Codex

- Native V1 reproduzierbar baubar und offline startbar ohne Python-Runtime, mit dokumentierten, wiederholbaren Befehlen. Altes Produkt/Release bleibt funktional und unverändert.
- Softwarephasen mit Commit-/Testbelegen, aussagekräftigem Testumfang, konkreten fehlenden Checks und offener Hardwarefreigabe. Status, Architektur, Daten-/Protokollregeln, Migrations-/Build-Hinweise und Release-Entwurf im Repo.
- Engine-Pin und CMake-Linkage nachgewiesen; keine zweite generische Transport- oder SysEx-Engine. Protokoll-State-Machine, Datenintegrität, atomare Speicheroperationen, Thread-/Callback-Lifetime, Reverbkontext und Tests aktiv geprüft.
- Draft-PR mit Summary, Änderungsliste, Verweis auf Issue, exaktem finalen HEAD und CI-Links, bekannten Schwächen, manuell offenen Tests, nicht implementierten Punkten und Review-Fokus. Keine Self-Approval, keinerlei main-Merge, Release, WMS-/Hardware-/Systemänderung.
- Unabhängiger Codex-Review: Code und Tests am exakten PR-HEAD selbst prüfen, P0/P1/P2/P3-Findings mit Datei/Zeile/Repro und Schwere; bevorzugt Reviewer-Kommentare ohne parallele Änderungen, abschließendes PASS/HOLD. Kritische Befunde vor Freigabe beheben, unabhängig nachprüfen. Owner entscheidet über Merge und spätere physische Tests.

**Qualität vor Vollständigkeitsbehauptungen:** Eine saubere, belegte Teilimplementierung ist besser als ein vorgetäuschtes vollständiges Produkt. Der Auftrag fordert Umsetzung, keine bloße Konzeptausarbeitung; scope-konforme sichere Phasen möglichst vollständig abschließen, offen gebliebene Arbeit präzise übergeben.
