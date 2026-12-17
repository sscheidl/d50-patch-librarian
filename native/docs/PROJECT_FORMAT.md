# Projektformat `.d50proj`

UTF-8-JSON, Schema 1, höchstens 8 MiB. Das Format ist dasselbe wie in Python 0.2.1 und 0.4.2; die native Version ergänzt
nur das optionale Feld `reverb_accepted_hash`. Eine neue Schemaversion war deshalb nicht nötig.

| Feld | Inhalt |
|---|---|
| `format`, `schema_version`, `app_version` | `d50proj`, `1`, schreibende Version |
| `label`, `device_id`, `next_sequence` | Bankname, 0–31, Zähler für die Einfügereihenfolge |
| `source_bank_path` | nur Dateiname der Quelle |
| `reverbs[]` | `number` 17–32 (jede höchstens einmal), `raw` (Base64, 376 Byte) |
| `slots[64]` | `null` = leerer Slot, sonst Patch |

| Slotfeld | Inhalt |
|---|---|
| `raw` | Base64, 448 Byte, bytegenau |
| `source_device_id`, `source_bank`, `source_slot` | Herkunft oder `null` |
| `reverb_dependency_hash` | SHA-256 des Original-Reverbs oder `null` = unbekannt |
| `reverb_accepted_hash` | SHA-256 des Reverbs, den der Nutzer stattdessen akzeptiert hat (optional) |
| `reverb_status` | nur Information für ältere Versionen, wird beim Lesen neu berechnet |
| `category`, `notes`, `rating` | Metadaten, Bewertung 0–6 |
| `original_position`, `sequence` | Sortierinformationen |

## Regeln

- Ungültige Werte brechen das Öffnen mit Feld und Slot in der Meldung ab. Es wird nichts repariert; die geöffnete Bank
  bleibt unverändert.
- **Bewertung:** 0.2.1 nutzte 0–5 mit 0 als „keine“, 0.4.2 nutzt 1–6 und liest 0 als 1. Nativ bleiben alle Werte
  unverändert und 0 bedeutet „nicht bewertet“. Eine Umrechnung der Skalen wäre geraten.
- **Reverb-Herkunft:** 0.2.1 speicherte keinen Hash. 0.4.2 leitete ihn beim Laden aus den Reverbs im Projekt ab. Nativ
  bleibt die Herkunft unbekannt, bis der Nutzer den Reverb der Bank ausdrücklich übernimmt. Ein solcher von 0.4.2 nachträglich
  gespeicherter Hash ist in der Datei nicht von einem echten zu unterscheiden.
- **Pfade:** Von absoluten Quellpfaden alter Dateien wird nur der Dateiname weitergeführt.
- **Unbekannte Felder** im Projekt, in einem Slot oder in einem Reverb-Eintrag werden beim Öffnen genannt und beim Speichern nicht übernommen.
- **Sicherung:** Stammt die Datei aus einer anderen Version oder enthält sie unbekannte Felder, legt das erste Speichern am
  selben Ort zuvor `<Name>.backup.d50proj` an. Gelingt die Kopie nicht, wird nicht gespeichert. Vorhandene Sicherungen
  werden nie überschrieben.
- **Einfügereihenfolge:** `sequence` und `next_sequence` reichen bis 2^63 − 2. Ein neuer Patch erhält immer eine höhere
  Nummer als alle vorhandenen. An der Obergrenze werden die Slots in gleicher Reihenfolge neu nummeriert.
- **Wieder lesbar:** Vor dem Schreiben wird das Ergebnis probeweise gelesen. Scheitert das, bleibt die alte Datei stehen.
- **Atomar:** Geschrieben wird in eine temporäre Datei mit anschließendem Umbenennen, ohne Rückfall auf direktes
  Überschreiben.
- **Rückweg:** Python 0.4.2 kann native Projekte lesen. Es ignoriert `reverb_accepted_hash` und zeigt dann wieder einen
  Konflikt; Bewertung 0 wird dort zu 1.
