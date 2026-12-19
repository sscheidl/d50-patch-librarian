# Protokoll- und Parameterbelege

## Quelle

Roland, *D-05 Parameter Guide*, Abschnitt „MIDI Implementation“, S. 36–43:
<https://static.roland.com/assets/media/pdf/D-05_ParameterGuide_eng02_W.pdf> (abgerufen am 2026-12-17, nicht im
Repository enthalten). Das Dokument beschreibt Modell-ID `14h` und die D-50-kompatible Adresskarte. Die Tabellen wurden
auf den gerenderten Seiten gelesen, nicht nur aus extrahiertem Text.

**Restunsicherheit:** Es ist die Anleitung des Nachfolgegeräts. Adresskarte, Befehle und Blockaufbau stimmen mit dem
Python-Code überein, der laut Projektunterlagen mit realen D-50-Dumps verwendet wurde. Ob ein originaler D-50 von
1987 jeden Grenzwert identisch behandelt, ist erst mit Hardware entscheidbar.

## Rahmen

| Thema | Regel | Umsetzung |
|---|---|---|
| Kopf | `F0 41 dev 14 cmd … F7` | `parse_d50_message` |
| Device ID | Basic Channel − 1 (`00`–`0F`), bei mehrkanaligen Geräten `00`–`1F` | `DeviceId`, Bedienelement zeigt beides |
| Adressen | drei 7-Bit-Bytes, Übertrag bei 128 | `Address` |
| Prüfsumme | Summe aus Adresse, Daten/Größe und Prüfsumme ≡ 0 mod 128 | `roland_checksum` |
| Datenlänge | höchstens 256 Byte je DT1/DAT | `max_frame_data` |
| Einwegbetrieb | mindestens 20 ms zwischen Nachrichten | Untergrenze der Preview, Standard 50 ms |

| Befehl | Code | Inhalt |
|---|---|---|
| RQ1 / DT1 | `11` / `12` | Adresse + Größe / Adresse + Daten |
| WSD / RQD | `40` / `41` | Adresse + Größe + Prüfsumme |
| DAT | `42` | Adresse + Daten + Prüfsumme |
| ACK / EOD / ERR / RJC | `43` / `45` / `4E` / `4F` | ohne Inhalt, 6 Byte |

Handshake-Regeln der Quelle, auf denen die Automaten beruhen:

- Auf WSD, jeden DAT-Block und EOD antwortet die Gegenstelle mit ACK.
- Nach ERR darf die letzte Nachricht **einmal** wiederholt oder mit RJC abgebrochen werden.
- RJC ist jederzeit möglich; die Gegenstelle muss die Kommunikation sofort beenden. Auf RJC folgt also keine Antwort.
- Bei einem Empfangsfehler sendet der Empfänger ERR (Wiederholung) oder RJC (Abbruch).

Spezifikationslücken: Das Dokument druckt das Ende von ACK/EOD/ERR/RJC als `7FH EOX`. Das widerspricht der allgemeinen
Definition von EOX und wird als Druckfehler für `F7H` behandelt. Antwortfristen nennt die Quelle nicht; die Fristen der
Automaten sind eigene, konfigurierbare Grenzen.

### Regeln der Automaten

| Thema | Verhalten |
|---|---|
| Fristen | Beginn 90 s, Antwort 8 s, gesamt 180 s; eigene Wahl, in `protocol::Limits` einstellbar |
| ERR beim Senden | letzte Nachricht einmal wiederholen, beim zweiten ERR RJC; höchstens 8 Wiederholungen je Übertragung |
| Beschädigter DAT beim Empfang | einmal ERR, danach RJC |
| Identische Dublette | erneut bestätigen und zählen, höchstens 32 |
| Abweichende Wiederholung, fehlende Daten beim EOD, falsche Adresse oder Größe | Ende mit RJC, keine Bank |
| Andere Device ID oder anderes Gerät | ignorieren und zählen |
| Eingang, der vor dem Senden der eigenen letzten Nachricht begann | zählt nicht als Antwort darauf, auch wenn sein Ende später eintrifft. Entschieden wird nach der Reihenfolge des Eingangs, nicht nach der Uhr |
| RJC aus der laufenden Sitzung | gilt immer und wird nie beantwortet. Die Sitzung beginnt beim Senden mit der ersten eigenen Nachricht, beim Empfangen mit der Ankündigung (WSD) des D-50. Ein wartendes RJC ersetzt auch einen eigenen Abbruch, dessen RJC noch nicht gesendet ist; das Ergebnis lautet dann „zurückgewiesen“, die erste Ursache steht im Protokoll. Vor jeder eigenen Nachricht wird alles ausgewertet, was schon eingetroffen ist; ein wartendes RJC verhindert den nächsten Block |
| Antwortfrist | es zählt, wann das letzte Byte der Antwort beim Programm eintraf, nicht wann es ausgewertet wurde. Rechtzeitig eingetroffen gilt auch bei später Auswertung; genau zur Frist oder danach gilt als keine Antwort. Ausnahmen: RJC und die Beruhigungszeit am Ende, dort zählt auch später Eingang als Befund |
| Abbruch, Datenverlust oder Gesamtfrist | werden direkt vor jeder eigenen Nachricht geprüft; danach geht nur noch ein RJC hinaus. Vor der ersten Nachricht wird gar nichts gesendet |
| Nach dem letzten ACK | 150 ms Beruhigungszeit; ein überzähliges ACK beim Senden gilt als Fehler, weil ein Block unbestätigt sein kann |
| RJC bei Abbruch | nur, wenn die Gegenstelle schon beteiligt ist |
| Verlustmeldung der Engine, volle Warteschlange (4.096) | Übertragung endet mit Fehler |

Die Engine setzt geteilte Nachrichten zusammen, nennt aber nur deren Ende. `FrameReader` in `src/midi/jobs.cpp` fragt sie
deshalb beim ersten Eingang nach einer eigenen Nachricht, welche Nachrichten gerade offen sind. Ein eigener Parser
entsteht dadurch nicht.

**Grenze des Protokolls:** ACK trägt keine Nummer. Ein doppeltes ACK, das erst nach dem Senden des nächsten Blocks
beginnt, ist von der echten Antwort nicht zu unterscheiden. Bestätigt der D-50 danach alles Weitere, bleibt am Ende ein
ACK übrig und die Übertragung gilt als gescheitert. Ging gleichzeitig genau eine Bestätigung verloren, fällt das nicht
auf. Sicherheit gibt nur das Zurücklesen der Bank.

Nach einem Fehler beim Senden meldet das Ergebnis, ob schon Bankdaten unterwegs waren (`DeviceMemory`). Es gibt keinen
automatischen zweiten Versuch.

## Speicherkarte

| Bereich | Adresse | Größe |
|---|---|---|
| Temporary Patch | `00 00 00`–`00 03 3F` | 448 Byte, 7 Blöcke à 64 |
| Patch 1-1 … 8-8 | `02 00 00`–`03 5F 7F` | 64 × 448 Byte |
| Reverb 17–32 | `03 60 00`–`04 0E 7F` | 16 × 376 Byte |

Blockfolge eines Patches: Upper Partial 1, Upper Partial 2, Upper Common, Lower Partial 1, Lower Partial 2, Lower Common,
Patch. Namen verwenden den 6-Bit-Code `Leerzeichen A–Z a–z 1–9 0 -`.

## Wertebereiche

Alle Minima sind 0. Maxima je Offset (hexadezimal) im Block:

- **Partial:** 00:72 · 01:100 · 02:16 · 03:3 · 04:2 · 05:2 · 06:1 · 07:99 · 08:100 · 09:14 · 0A:5 · 0B:100 · 0C:14 ·
  0D:100 · 0E:30 · 0F:14 · 10:127 · 11:14 · 12:100 · 13:100 · 14:4 · 15:4 · 16–1E:100 · 1F:1 · 20:5 · 21:100 · 22:14 ·
  23:100 · 24:100 · 25:127 · 26:12 · 27–2F:100 · 30:1 · 31:4 · 32:4 · 33:5 · 34:100 · 35:14
- **Common:** 00–09:63 · 0A:6 · 0B:2 · 0C:4 · 0D–10:50 · 11–18:100 · 19:3 · 1A–1B:100 · 1C:2 · 1D:3 · 1E–1F:100 ·
  20:1 · 21:3 · 22–23:100 · 24:1 · 25:15 · 26:24 · 27:21 · 28:8 · 29:24 · 2A:7 · 2B–2D:100 · 2E:3 · 2F:100
- **Patch:** 00–11:63 · 12:8 · 13:60 · 14:2 · 15:2 · 16–17:48 · 18–19:100 · 1A:12 · 1B:24 · 1C:100 · 1D:3 · 1E:31 ·
  1F:100 · 20:100 · 21:100 · 22:2 · 23:100 · 24:100 · 25:16 · 26:16 · 27:100
- **Extension:** Partial 36–3F, Common 30–3F, Patch 28–3F: 0–127, Bedeutung nicht dokumentiert, wird bytegenau erhalten.
- **Reverb 17–32:** 188 Byte als Nibblepaare, jedes übertragene Byte 0–15. Die Bedeutung der Einzelwerte ist nicht
  dokumentiert; deshalb gibt es keinen Reverb-Editor.

Die Tabelle existiert zweimal unabhängig: in `src/d50/parameter_spec.cpp` und in `tests/tools/generate_fixtures.py`. Der
Test „every parameter maximum agrees with the independent fixture table“ vergleicht beide an jedem Offset.

## Einstufung von Dateien

- **Importierbar** ist eine Datei nur, wenn der Inhalt tatsächlich dekodiert wurde.
- **Innerhalb der dokumentierten Bereiche** ist eine zweite Aussage. Werte außerhalb bleiben beim Import, Bearbeiten,
  Speichern und Datei-Export unverändert erhalten, sperren aber jedes Senden an Hardware.
- Nicht unterstützt und mit Grund abgelehnt: `.mid`, Archive, Teilbanken, Mischungen aus Bank und Temporary Area,
  Aufzeichnungen des Handshakes (DAT statt DT1). Nichts wird repariert.

## Bewusste Abweichungen von Python 0.4.2

| Nr. | Python 0.4.2 | Native |
|---|---|---|
| 1 | INIT SAW schreibt 50 in Partial-Offset `0A` (PW LFO Select, Maximum 5) | Wert 0, sonst bytegleich |
| 2 | Empfangenes RJC wird mit RJC beantwortet | Kommunikation endet ohne Antwort |
| 3 | Datei gilt als unterstützt, obwohl Reverb Type 127 oder ungültige Namensbytes später scheitern | `importable()` erst nach Dekodierung |
| 4 | Keine Bereichsprüfung (Key Mode 127, Reverb Balance 127) | `ParameterIssue` mit Block, Parameter, Offset, Grenze |
| 5 | Beschädigter DAT-Block beendet den Empfang sofort | einmal ERR, danach RJC |
| 6 | Überzähliges ACK nach EOD bleibt unbemerkt | Beruhigungszeit nach dem letzten ACK, Befund im Ergebnis |
| 7 | Alte Projekte ohne Reverb-Hash erhalten den Hash der gerade geladenen Bank | Herkunft bleibt unbekannt (`SOURCE_MISSING`) |
| 8 | Unvollständige Roland-Fragmente gelten als `NOT_SYSEX` | Einstufung nach dem lesbaren Kopf, weiterhin abgelehnt |

Der Differenztest `tests/tools/differential.py` vergleicht beide Implementierungen auf einem deterministisch mutierten
Korpus. Für angenommene Dateien ist keinerlei Abweichung erlaubt.
