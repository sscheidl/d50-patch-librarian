# Änderungen der nativen Version

## 1.0.0-alpha.1 (Entwurf, nicht veröffentlicht)

Erste native Fassung. Sie ersetzt die Python-Beta nicht, sondern entsteht daneben.

### Neu

- eigenständige Windows-Anwendung ohne Python, Bedienung vollständig per Tastatur möglich
- Importvorschau für Patches aus einer anderen Bank mit Anzeige der Reverb-Konflikte
- Prüfung aller Parameter gegen die dokumentierten Bereiche. Abweichende Werte bleiben in Dateien erhalten, werden aber
  nicht an ein Gerät gesendet
- empfangene Bank liegt getrennt, bis sie übernommen, gespeichert oder verworfen wird
- Bank senden, Bank empfangen und Vorhören über die TAUREON MIDI Engine (experimentell)

### Anders als in Python 0.4.2

Die vollständige Liste steht in `docs/PROTOCOL_EVIDENCE.md`. Für Nutzer wichtig:

- INIT SAW enthält keinen ungültigen Wert mehr.
- Ein unbekannter Reverb-Ursprung alter Projekte wird als unbekannt angezeigt, nicht aus der geladenen Bank geraten.
- Bricht der D-50 eine Übertragung ab, endet sie sofort.

### Bekannte Grenzen

- Keine Übertragung wurde an einem echten D-50 geprüft.
- Beim Vorhören mit Python 0.4.2 fehlten laut `HARDWARE_TEST.md` Partials, und es traten unerwartete Splits auf. Die
  Ursache ist nicht geklärt; ob die native Version betroffen ist, muss der Hardwaretest zeigen.
- Programm und portabler Ordner sind nicht signiert. Windows kann beim ersten Start warnen.
