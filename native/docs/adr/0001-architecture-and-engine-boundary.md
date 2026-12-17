# ADR 0001 – Architektur, Engine-Pin und Hardwaregrenze

Status: angenommen für die Implementierung auf `claude/native-v1-port`, Review durch Codex offen
Datum: 2026-12-17

## Ausgangslage

Die Python-Anwendung (0.2.1 veröffentlicht, 0.4.2 auf `agent/phase4-midi-bank-transfer`) liefert Funktionsumfang,
Dateiformat und Testdaten, ist aber weder Laufzeitbestandteil noch automatisch fachliche Wahrheit. Für MIDI
gibt es mit der TAUREON MIDI Engine bereits eine geprüfte gemeinsame Basis.

## Entscheidung

### Schichten

```text
d50_app (EXE) ─> d50_ui (Qt Widgets) ─> d50_midi ─> d50_protocol ─┐
                      │                    │                      │
                      └─> d50_storage ─> d50_application ─> d50_core
                                           │                      │
                        TaureonMidiEngine::{MidiEngine, WinmmTransport, WmsTransport}
```

| Ziel | Aufgabe | Abhängigkeiten |
|---|---|---|
| `d50_core` | Adressen, Prüfsumme, Rahmen, Codec, Parameterbereiche | Engine nur als privater SysEx-Stream-Parser; kein Qt |
| `d50_application` | Arbeitsbank, Transaktionen, Undo, Reverb-Kontext, Transferfreigabe | `d50_core`; kein Qt |
| `d50_protocol` | Zustandsautomaten für Preview, Banksenden und Bankempfang | `d50_core`; keine Uhr, kein Thread, kein Transport |
| `d50_midi` | Transportwahl, Routen, Arbeitsthread, Verbindung Automat ↔ `IMidiTransport` | Protokoll, Engine; kein Qt |
| `d50_storage` | `.d50proj`, atomares Schreiben, Dateigrenzen | QtCore |
| `d50_ui`, `d50_app` | Bedienung und Anzeige | Qt Widgets |

Abhängigkeiten zeigen nur nach innen. Widgets enthalten keine SysEx- oder Handshake-Logik. Alles außer Speicher-
und UI-Schicht ist ohne Qt baubar (`D50_BUILD_APP=OFF`).

### Engine

- Paket `TaureonMidiEngine 0.3.0 EXACT` **und** Git-Revision
  `bb05a24e5c97ecf0cd1f48bdf6c2093fb56f9fc7` (`cmake/engine-revision.txt`). Die Version allein ist nicht eindeutig,
  deshalb hinterlegt `tools/AcquireEngine.ps1` einen Revisionsstempel, den CMake prüft. Ein abweichender oder
  fehlender Stempel bricht die Konfiguration ab.
- WinMM ist die Pflichtkomponente, Windows MIDI Services (WMS) eine getrennte Buildvariante.
- Verwendet werden Transportvertrag, Routenidentität und -persistenz, SysEx-Stream-Parser, Capture-Session, SysEx7/UMP
  und für die Preview die `TransferEngine`. Es gibt keinen zweiten Parser und kein zweites Backend.
- Der quittierte Roland-Handshake ist bewusst ein eigener Automat über `IMidiTransport`: `TransferEngine` sendet nur
  eine geordnete Liste und kennt keine Antworten.

### Fehler und Daten

- Erwartbare Fehler laufen über `Result<T>` mit stabilem Code und Byte-, Nachrichten- und Adresskontext. Ausnahmen
  sind Programmierfehlern vorbehalten.
- Patches und Reverbs sind unveränderliche Werte. Unbekannte Bytes bleiben exakt erhalten.
- „Strukturell dekodierbar“ und „innerhalb der dokumentierten Parameterbereiche“ sind getrennte Aussagen. Nur die
  zweite erlaubt ein Hardware-Senden.

### Hardwaregrenze

Entwicklung, Tests und CI öffnen, enumerieren oder beschreiben keinen realen MIDI-Port. Die Anwendung enumeriert erst
nach ausdrücklicher Nutzeraktion und öffnet Ports nur innerhalb eines bestätigten Auftrags. Alle Transferfunktionen
gelten als experimentell, bis der Owner den Plan `HARDWARE_TEST_PLAN.md` an einem echten D-50 durchgeführt hat.

## Folgen

- Vor dem ersten Build muss die Engine einmal aus dem Pin gebaut werden; dafür gibt es genau ein Skript.
- Consumer und Engine brauchen dieselbe Architektur, MSVC-Laufzeit und Konfiguration (statische Bibliotheken).
- Die WMS-Variante ist nur intern nutzbar, solange die Preview-Laufzeitdateien nicht weitergegeben werden dürfen.

## Verworfene Alternativen

- **Python-Kern einbetten oder portieren lassen:** widerspricht dem Auftrag und übernähme bekannte Fehler.
- **FetchContent/Submodule der Engine:** verdeckter Netzwerkzugriff beim Konfigurieren, Risiko beweglicher Stände.
- **Handshake als Nachrichtenliste über `TransferEngine`:** ignoriert ACK/ERR/RJC und könnte eine Bank blind überschreiben.
