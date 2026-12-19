# Hardware-Testplan Roland D-50

Status: **nicht durchgeführt.** Jeder Schritt braucht die Freigabe des Owners. Bis zu einem dokumentierten Ergebnis
bleiben Vorhören, Empfangen und Senden experimentell.

## Sofort aufhören, wenn

- die Anzeige am D-50 hängt oder einen Fehler meldet
- gespeicherte Patches verändert sind, obwohl nur vorgehört oder empfangen wurde
- ein Port nicht eindeutig zum D-50 gehört
- der D-50 RJC oder wiederholt ERR sendet oder eine Frist abläuft

Danach nicht erneut senden. Erst Bank am Gerät und Sicherung prüfen.

## 0 Vorbereitung

1. Gerätetyp, Firmware, MIDI-Interface, MIDI-System (WinMM oder WMS), Commit und SHA-256 der EXE notieren.
2. Die Bank **mit einem anderen, bewährten Werkzeug oder einer Speicherkarte** sichern und die Sicherung prüfen. Die
   Funktion, die hier getestet wird, darf nicht die einzige Sicherung liefern.
3. Am D-50 Exclusive einschalten und Basic Channel notieren. Device ID = Basic Channel − 1.
4. Memory Protect bleibt **an**, bis Schritt 4 beginnt.

## 1 Ports

| Schritt | Erwartet |
|---|---|
| Programm starten, MIDI-Tab öffnen | kein Port wird gesucht oder geöffnet |
| „Ports suchen“ | D-50-Ports erscheinen, nichts ist vorausgewählt |
| „Ports testen“ | Erfolg, am D-50 passiert nichts |
| Port in anderem Programm belegen, erneut testen | verständlicher Fehler, kein anderer Port wird benutzt |

## 2 Empfang

| Schritt | Erwartet |
|---|---|
| „Bank vom D-50 empfangen“, dann am D-50 DATA TRANSFER → B.Dump | 136 Blöcke, 34.688 Byte |
| als SysEx speichern und mit der Sicherung aus Schritt 0 vergleichen | alle Nutzdaten gleich |
| Namen in 1-1, 1-8, 8-1, 8-8 vergleichen | stimmen mit der Anzeige überein |
| zweiter Empfang, nach etwa der Hälfte abbrechen | Ports frei, Arbeitsbank und D-50 unverändert |
| Device ID absichtlich falsch einstellen | Fehler, keine Bank |

## 3 Vorhören

Bei Python 0.4.2 fehlten hier Partials, Splits waren falsch, die Ursache ist offen.

1. Einen Patch mit Reverb 1–16 wählen, der in der Sicherung und am Gerät liegt. Alle Tasten loslassen.
2. Patch am Gerät spielen, dann vorhören, erneut spielen. Vergleichen: Name, Key Mode, beide Tones, alle vier Partials,
   Splitpunkt.
3. Bei Abweichung mit 20, 50, 100 und 200 ms Pause wiederholen und je Versuch notieren, was fehlt.
4. Wiederholen mit je einem Patch in Whole, Dual und Split sowie mit Reverb 17–32.
5. Bank erneut empfangen. Sie muss gleich der Sicherung sein.

## 4 Senden

Nur wenn Schritt 2 vollständig bestanden ist und der Owner das Schreiben ausdrücklich freigibt.

1. Zuerst die **unveränderte Sicherung** senden: Memory Protect aus, DATA TRANSFER → B.Load, dann „Bank senden“.
2. Bank zurücklesen und vergleichen: alle 34.688 Byte gleich.
3. Einen Patch umbenennen, senden, zurücklesen, vergleichen.
4. Mit Memory Protect an senden. Erwartet: Ablehnung oder Zeitüberschreitung, verständliche Meldung. Bank prüfen.
5. Sicherung wiederherstellen und Memory Protect einschalten.

## Protokoll

| Datum | Schritt | Gerät, Interface, Commit | Ergebnis | Belege |
|---|---|---|---|---|
| | | | | |
