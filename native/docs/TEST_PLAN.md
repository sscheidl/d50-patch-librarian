# Testplan

## Automatisiert

Alle Tests laufen mit `ctest` und ohne MIDI-Hardware. Debug und Release laufen in `.github/workflows/native.yml`.

| Test | Prüft |
|---|---|
| `d50_codec_tests`, `d50_bank_tests` | Rahmen, Prüfsummen, Adressen, Wertebereiche, Klassifikation, Roundtrips, beschädigte Eingaben |
| `d50_application_tests` | Bearbeiten, Undo, Reverb-Herkunft, Freigabe für Export und Senden |
| `d50_storage_tests` | Projektdateien, ungültige Felder, atomares Schreiben, Sicherungskopie, Dateigrenzen |
| `d50_protocol_tests` | Zustandsautomaten mit vorgegebener Zeit: ACK, ERR, RJC, Fristen, Dubletten, Verlust, Abbruch |
| `d50_midi_tests` | Aufträge gegen einen simulierten D-50 im WinMM- und WMS-Nachrichtenformat, Freigabe der Ports |
| `d50_ui_tests` | Abläufe im Fenster (offscreen), Bestätigungen, Portauswahl, Schriftgrößen 100–200 % |
| `d50_app_starts` | Anwendung startet und beendet sich |
| `d50_python_differential` | 3.000 mutierte Dateien ergeben in Python 0.4.2 und nativ dasselbe Ergebnis |
| `d50_python_reads_native_project` | Python 0.4.2 liest native Projekte |
| `generate_fixtures.py --check` | Fixtures sind aus den beiden Python-Ständen reproduzierbar |

Die beiden Python-Tests gibt es nur, wenn `D50_PYTHON_REFERENCE` gesetzt ist. In der CI ist das der Fall.

Alle Testdaten sind erzeugt. Es sind keine fremden Klangbänke enthalten.

## Grenzen dieser Tests

- Der simulierte D-50 folgt der Roland-Dokumentation. Er beweist nicht, dass ein echtes Gerät sich so verhält.
- Die Simulation ersetzt `IMidiTransport`. Echte Treiber, Geräteverlust und Zeitverhalten sind nicht abgedeckt.
- Offscreen-Tests sehen weder native Dialoge noch den echten Windows-Stil.

## Manuelle Prüfung am Bildschirm (offen)

1. Portablen Ordner auf einem Windows ohne Qt und ohne Visual Studio starten.
2. Fenster bei 100, 150 und 200 % Skalierung und auf zwei Monitoren mit verschiedener Skalierung prüfen.
3. Bank öffnen, Patches ziehen, umbenennen, rückgängig machen, speichern, schließen, erneut öffnen.
4. Eine `.syx`- und eine `.d50proj`-Datei im Explorer auf die EXE ziehen.
5. Nur mit der Tastatur arbeiten; Screenreader-Namen der MIDI-Felder prüfen.
6. Speichern in einen schreibgeschützten Ordner versuchen. Die Bank muss ungespeichert, aber erhalten bleiben.
