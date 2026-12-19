"""English texts, keyed by the German original."""

from __future__ import annotations

# Texts of the user interface; placeholders may carry format specifications.
UI: dict[str, str] = {
    # Shared terms
    "Bank Editor": "Bank Editor",
    "Diagnose": "Diagnostics",
    "Neue Bank": "New bank",
    "Bank öffnen": "Open bank",
    "Projekt öffnen": "Open project",
    "Projekt speichern": "Save project",
    "Bank exportieren": "Export bank",
    "Patches exportieren": "Export patches",
    "Einzelpatches importieren": "Import single patches",
    "Umbenennen": "Rename",
    "Als Einzel-SysEx speichern…": "Save as single SysEx…",
    "Kopieren": "Copy",
    "Ausschneiden": "Cut",
    "Einfügen": "Paste",
    "Duplizieren nach…": "Duplicate to…",
    "Verschieben/Tauschen nach…": "Move/swap to…",
    "Löschen und nachrücken": "Delete and close gap",
    "Bereit": "Ready",
    # Bank editor
    "Arbeitsbank / Quellen": "Working bank / sources",
    "0 belegt / 64": "0 used / 64",
    "Reverb-Basis fehlt": "Reverb set missing",
    "Keine Quelldatei": "No source file",
    "Einzelpatches importieren…": "Import single patches…",
    "Patches aus Bank…": "Patches from bank…",
    "Reverbs aus Bank…": "Reverbs from bank…",
    "INIT SAW einsetzen": "Insert INIT SAW",
    "Reverbstatus": "Reverb status",
    "Grau: Reverb 1–16 fest": "Grey: reverb 1–16 fixed",
    "Weiß: Reverb 1–16 fest": "White: reverb 1–16 fixed",
    "Grün: Bank-Reverb vorhanden": "Green: bank reverb present",
    "Braun: Bank-Reverb fehlt": "Brown: bank reverb missing",
    "Rot: Reverbkonflikt": "Red: reverb conflict",
    "Tipp:\nStrg/Shift = Mehrfachauswahl\nZiehen = Verschieben/Tauschen\nF2 = Umbenennen\nEntf = auf INIT SAW setzen": (
        "Tip:\nCtrl/Shift = select several\nDrag = move/swap\nF2 = rename\nDel = set to INIT SAW"
    ),
    "64 Patchslots": "64 patch slots",
    "{occupied_count} belegt / {empty_count} leer": "{occupied_count} used / {empty_count} empty",
    "Reverb-Basis 17–32 vollständig": "Reverb set 17–32 complete",
    "Reverb-Basis 17–32 fehlt": "Reverb set 17–32 missing",
    " · {reverb_conflict_count} Konflikt(e)": " · {reverb_conflict_count} conflict(s)",
    " · {reverb_missing_count} Quelle(n) unbekannt": " · {reverb_missing_count} unknown source(s)",
    "{slot_label}\n— leer —": "{slot_label}\n— empty —",
    "(ohne Namen)": "(no name)",
    # Diagnostics
    "SysEx-Datei prüfen…": "Check SysEx file…",
    "Log leeren": "Clear log",
    "Diagnose bereit. Dateien werden ausschließlich gelesen.\n": "Diagnostics ready. Files are only read.\n",
    "SysEx-Datei prüfen": "Check SysEx file",
    "SysEx-Dateien": "SysEx files",
    "Alle Dateien": "All files",
    "Datei: {path}": "File: {path}",
    "Klassifikation: {value}": "Classification: {value}",
    "Dateigröße: {count} Byte": "File size: {count} bytes",
    "Nachrichten: {message_count}": "Messages: {message_count}",
    "Adressierte Daten: {data_byte_count} Byte": "Addressed data: {data_byte_count} bytes",
    "Fehler: {issue}": "Error: {issue}",
    "\nDatei: {path}\nDiagnosefehler: {exc}": "\nFile: {path}\nDiagnostics error: {exc}",
    # Rename dialog
    "Patch umbenennen": "Rename patch",
    "Neuer Patchname:": "New patch name:",
    "Zulässig: Leerzeichen, A–Z, a–z, 0–9 und -": "Allowed: space, A–Z, a–z, 0–9 and -",
    "{count} / 18 Zeichen": "{count} / 18 characters",
    "Maximal 18 Zeichen": "18 characters at most",
    "Unzulässig: {invalid!r}": "Not allowed: {invalid!r}",
    # Menu
    "Strg+N": "Ctrl+N",
    "Strg+O": "Ctrl+O",
    "Strg+S": "Ctrl+S",
    "Strg+Z": "Ctrl+Z",
    "Strg+Y": "Ctrl+Y",
    "Strg+C": "Ctrl+C",
    "Strg+X": "Ctrl+X",
    "Strg+V": "Ctrl+V",
    "Entf": "Del",
    "D-50-Bank öffnen…": "Open D-50 bank…",
    "Projekt öffnen…": "Open project…",
    "Projekt speichern unter…": "Save project as…",
    "Bank als SysEx exportieren…": "Export bank as SysEx…",
    "Ausgewählte Patches exportieren…": "Export selected patches…",
    "Alle belegten Patches exportieren…": "Export all patches…",
    "Beenden": "Exit",
    "Datei": "File",
    "Rückgängig": "Undo",
    "Wiederholen": "Redo",
    "Neuer Patch (INIT SAW)": "New patch (INIT SAW)",
    "Platz leeren (INIT SAW)": "Clear slot (INIT SAW)",
    "Bearbeiten": "Edit",
    "Einzelpatches…": "Single patches…",
    "Patchordner…": "Patch folder…",
    "Patches aus vollständiger Bank…": "Patches from full bank…",
    "Reverbs 17–32 aus Bank…": "Reverbs 17–32 from bank…",
    "Kategorie": "Category",
    "Originalreihenfolge": "Original order",
    "Sortieren": "Sort",
    "Über D-50 Patch Librarian": "About D-50 Patch Librarian",
    "Hilfe": "Help",
    "Ansicht": "View",
    "Farbschema: Dunkel": "Colour scheme: dark",
    "Farbschema: Hell": "Colour scheme: light",
    "Ansicht geändert": "View changed",
    "Einstellung konnte nicht gespeichert werden: {exc}": "The setting could not be saved: {exc}",
    # Status
    "Neue leere Arbeitsbank": "New empty working bank",
    "{reverb_conflict_count} Reverbkonflikt(e)": "{reverb_conflict_count} reverb conflict(s)",
    "{reverb_missing_count} Quelle(n) unbekannt": "{reverb_missing_count} unknown source(s)",
    "Reverbs vollständig": "Reverbs complete",
    "Reverbs fehlen": "Reverbs missing",
    "{count} Slots ausgewählt": "{count} slots selected",
    "Leerer Slot": "Empty slot",
    "{count} Slot(s) ausgewählt": "{count} slot(s) selected",
    # Files
    "Ungespeicherte Änderungen": "Unsaved changes",
    "Das aktuelle Projekt enthält ungespeicherte Änderungen. Jetzt speichern?": (
        "The current project has unsaved changes. Save now?"
    ),
    "Bank-/Projektname:": "Bank/project name:",
    "Neue leere Arbeitsbank erstellt": "New empty working bank created",
    "Projekt geladen: {name}": "Project loaded: {name}",
    "Bank geladen: {name}": "Bank loaded: {name}",
    "Einzelpatch geladen: {name}": "Single patch loaded: {name}",
    "Nicht unterstützte oder beschädigte Datei: {detail}": "Unsupported or damaged file: {detail}",
    "Datei erfolgreich geladen: {source}": "File loaded: {source}",
    "Datei konnte nicht geöffnet werden": "The file could not be opened",
    "Vollständige D-50-Bank öffnen": "Open full D-50 bank",
    "D-50-Projekt öffnen": "Open D-50 project",
    "D-50-Projekt": "D-50 project",
    "Projekt konnte nicht geöffnet werden": "The project could not be opened",
    "Projekt gespeichert: {name}": "Project saved: {name}",
    "Projekt konnte nicht gespeichert werden": "The project could not be saved",
    "Projekt speichern unter": "Save project as",
    "D-50-Einzelpatches importieren": "Import D-50 single patches",
    "Ordner mit Einzelpatches auswählen": "Choose folder with single patches",
    "Keine Dateien": "No files",
    "Im gewählten Ordner wurden keine .syx-Dateien gefunden.": "The chosen folder contains no .syx files.",
    "Slot belegt": "Slot in use",
    "Der ausgewählte Slot ist belegt.\n\nJa = ersetzen\nNein = nächsten freien Slot verwenden": (
        "The selected slot is in use.\n\nYes = replace\nNo = use the next free slot"
    ),
    "{count} Patch(es) importiert": "{count} patch(es) imported",
    "Import mit Hinweisen": "Import finished with notes",
    "Folgende Dateien/Aktionen wurden abgelehnt:\n\n": "These files/actions were rejected:\n\n",
    "Importfehler:\n": "Import errors:\n",
    "Quellbank auswählen": "Choose source bank",
    "Die Arbeitsbank besitzt keine freien Slots": "The working bank has no free slots",
    "Patches aus Bank importieren": "Import patches from bank",
    "Die ersten {count} Patches aus '{label}' in freie Slots importieren?": (
        "Import the first {count} patches from '{label}' into free slots?"
    ),
    "Reverb-Basis übernehmen": "Take over reverb set",
    "Die Arbeitsbank besitzt keine vollständige Reverb-Basis. Reverbs 17–32 aus der Quellbank übernehmen?": (
        "The working bank has no complete reverb set. Take reverbs 17–32 from the source bank?"
    ),
    "{count} Patches aus {label} importiert": "{count} patches imported from {label}",
    "Bankpatches konnten nicht importiert werden": "The bank patches could not be imported",
    "Bank mit Reverb-Basis auswählen": "Choose bank with reverb set",
    "Reverb-Basis ersetzen": "Replace reverb set",
    "Die vorhandenen Reverbs 17–32 durch die gewählte Bank ersetzen?": (
        "Replace the current reverbs 17–32 with those of the chosen bank?"
    ),
    "Reverbs 17–32 aus {label} übernommen": "Reverbs 17–32 taken from {label}",
    "Reverb-Basis konnte nicht übernommen werden": "The reverb set could not be taken over",
    "Bankexport blockiert": "Bank export blocked",
    "Reverb-Basis 17–32 fehlt. Verwende zuerst 'Import → Reverbs 17–32 aus Bank'.": (
        "Reverb set 17–32 is missing. First use 'Import → Reverbs 17–32 from bank'."
    ),
    "Ungeklärte Reverbabhängigkeiten": "Unresolved reverb dependencies",
    (
        "{reverb_conflict_count} Patch(es) besitzen einen Reverbkonflikt.\n"
        "{reverb_missing_count} Patch(es) besitzen keine bekannte Original-Reverbquelle.\n\n"
        "Die Bank ist technisch vollständig, kann bei diesen Patches aber anders klingen. Trotzdem exportieren?"
    ): (
        "{reverb_conflict_count} patch(es) have a reverb conflict.\n"
        "{reverb_missing_count} patch(es) have no known original reverb source.\n\n"
        "The bank is technically complete, but these patches may sound different. Export anyway?"
    ),
    "Vollständige D-50-Bank exportieren": "Export full D-50 bank",
    "\n{filled_count} freie Slots wurden als INIT SAW exportiert.": (
        "\n{filled_count} free slots were exported as INIT SAW."
    ),
    "Bank exportiert: {name}": "Bank exported: {name}",
    "Bank exportiert": "Bank exported",
    "Vollständige D-50-Bank gespeichert:\n{target}\n\n64 Patches + Reverbs 17–32{fill_note}": (
        "Full D-50 bank saved:\n{target}\n\n64 patches + reverbs 17–32{fill_note}"
    ),
    "Bank konnte nicht exportiert werden": "The bank could not be exported",
    "Keine Patches": "No patches",
    "Es sind keine belegten Slots ausgewählt.": "No slots with patches are selected.",
    "Zielordner auswählen": "Choose target folder",
    "Vorhandene Dateien": "Existing files",
    "Im Zielordner befinden sich bereits SysEx-Dateien. Gleichnamige Dateien ersetzen?": (
        "The target folder already contains SysEx files. Replace files with the same name?"
    ),
    "{count} Einzelpatches exportiert": "{count} single patches exported",
    "Export abgeschlossen": "Export finished",
    "{count} Einzelpatches gespeichert nach:\n{written}": "{count} single patches saved to:\n{written}",
    "Patches konnten nicht exportiert werden": "The patches could not be exported",
    "Patch als Einzel-SysEx speichern": "Save patch as single SysEx",
    "Einzelpatch gespeichert: {name}": "Single patch saved: {name}",
    "Einzelpatch konnte nicht gespeichert werden": "The single patch could not be saved",
    # Editing
    "Patch {row}-{column} umbenannt": "Patch {row}-{column} renamed",
    "Patch konnte nicht umbenannt werden": "The patch could not be renamed",
    "Patchmetadaten übernommen": "Patch metadata applied",
    "Metadaten konnten nicht gespeichert werden": "The metadata could not be saved",
    "{count} Patch(es) kopiert": "{count} patch(es) copied",
    "{count} Patch(es) ausgeschnitten": "{count} patch(es) cut",
    "Zwischenablage ist leer": "The clipboard is empty",
    "{count} Patch(es) eingefügt": "{count} patch(es) pasted",
    "Einfügen nicht möglich": "Cannot paste",
    "Plätze auf INIT SAW setzen": "Set slots to INIT SAW",
    "{count} ausgewählte(n) Platz/Plätze auf INIT SAW zurücksetzen?": "Reset {count} selected slot(s) to INIT SAW?",
    "\n\nDabei werden {occupied_count} vorhandene Patch(es) ersetzt.": (
        "\n\nThis replaces {occupied_count} existing patch(es)."
    ),
    "Neuer Patch": "New patch",
    (
        "INIT SAW in {count} ausgewählte(n) Platz/Plätze einsetzen?\n\n"
        "Dabei werden {occupied_count} vorhandene Patch(es) ersetzt."
    ): "Insert INIT SAW into {count} selected slot(s)?\n\nThis replaces {occupied_count} existing patch(es).",
    "{count} Platz/Plätze auf INIT SAW gesetzt": "{count} slot(s) set to INIT SAW",
    "Patch löschen und alle folgenden Slots um eine Position nachrücken?": (
        "Delete the patch and move all following slots up by one?"
    ),
    "Patch gelöscht; folgende Slots nachgerückt": "Patch deleted; following slots moved up",
    "Duplizieren nach": "Duplicate to",
    "Ziel belegt": "Target in use",
    "Zielpatch ersetzen?": "Replace the target patch?",
    "Patch dupliziert": "Patch duplicated",
    "Verschieben/Tauschen nach": "Move/swap to",
    "Patch konnte nicht verschoben werden": "The patch could not be moved",
    "Bank sortiert": "Bank sorted",
    "Sortieren nicht möglich": "Cannot sort",
    "Änderung rückgängig gemacht": "Change undone",
    "Nichts rückgängig zu machen": "Nothing to undo",
    "Änderung wiederholt": "Change redone",
    "Nichts zu wiederholen": "Nothing to redo",
    "Alle Slots ausgewählt": "All slots selected",
    "Zielslot (z. B. 3-5, I35 oder 21):": "Target slot (e.g. 3-5, I35 or 21):",
    "Ungültiger Zielslot": "Invalid target slot",
    "Slot als 1-1 bis 8-8, I11 bis I88 oder 1 bis 64 eingeben": "Enter a slot as 1-1 to 8-8, I11 to I88 or 1 to 64",
    "Ungültiges Slotformat": "Invalid slot format",
    "Bank- und Patchnummer müssen zwischen 1 und 8 liegen": "Bank and patch number must be between 1 and 8",
    "Auswahl": "Selection",
    "Bitte genau einen belegten Slot auswählen.": "Please select exactly one slot with a patch.",
    "Der ausgewählte Slot ist leer.": "The selected slot is empty.",
    "\n\nDatei: {path}": "\n\nFile: {path}",
    "FEHLER: {title}: {exc}{context}": "ERROR: {title}: {exc}{context}",
    (
        "D-50 Patch Librarian v{__version__}\n\n"
        "Bankeditor, Dateiworkflows und vollständiger MIDI-Bank-Handshake\n"
        "Kein Klangparameter-Editor\n\n"
        "Experimentelle Patch-Vorschau sowie vollständiges Bank-Senden und -Empfangen."
    ): (
        "D-50 Patch Librarian v{__version__}\n\n"
        "Bank editor, file workflows and full MIDI bank handshake\n"
        "Not a sound parameter editor\n\n"
        "Experimental patch preview, plus sending and receiving full banks."
    ),
    # MIDI
    "Eine MIDI-Übertragung läuft bereits: {active_label}.": "A MIDI transfer is already running: {active_label}.",
    "Abgeschlossen": "Finished",
    "Fehlgeschlagen: {payload}": "Failed: {payload}",
    "MIDI-Ports werden aktualisiert": "Refreshing MIDI ports",
    (
        "{count} MIDI-Ausgänge und {count2} MIDI-Eingänge gefunden; "
        "bitte die beiden tatsächlich mit dem D-50 verbundenen Ports auswählen."
    ): (
        "{count} MIDI outputs and {count2} MIDI inputs found; "
        "please select the two ports that are actually connected to the D-50."
    ),
    "Für Bank-Handshake werden ein MIDI-Ausgang und ein MIDI-Eingang benötigt.": (
        "The bank handshake needs one MIDI output and one MIDI input."
    ),
    "MIDI nicht verfügbar: {exc}": "MIDI not available: {exc}",
    "MIDI-Ports konnten nicht gelesen werden": "The MIDI ports could not be read",
    "Portaktualisierung beendet": "Port refresh finished",
    "Teste Ausgang '{output_name}' und Eingang '{input_name}'": "Testing output '{output_name}' and input '{input_name}'",
    "Ausgang '{output_name}' und Eingang '{input_name}' lassen sich öffnen. Es wurden keine MIDI-Daten gesendet.": (
        "Output '{output_name}' and input '{input_name}' can be opened. No MIDI data was sent."
    ),
    "MIDI-Ein-/Ausgangstest erfolgreich": "MIDI input/output test passed",
    "MIDI-Ein-/Ausgangstest fehlgeschlagen": "MIDI input/output test failed",
    "Porttest beendet": "Port test finished",
    "Bitte zuerst im MIDI-Tab einen Ausgang auswählen": "Please select an output on the MIDI tab first",
    "Patch konnte nicht in den Temporary Buffer gesendet werden": "The patch could not be sent to the temporary buffer",
    "Sende „{name}“ an den D-50 Temporary Buffer …": "Sending “{name}” to the D-50 temporary buffer …",
    "Patch-Vorschau fehlgeschlagen": "Patch preview failed",
    "Patch-Vorschau": "Patch preview",
    "Sende DT1-Nachricht {current} von {total} an '{port_name}' …": (
        "Sending DT1 message {current} of {total} to '{port_name}' …"
    ),
    (
        "„{patch_name}“ wurde mit {message_count} DT1-Nachrichten ({data_byte_count} Patchbytes) gesendet. "
        "Der Empfang wurde vom D-50 nicht bestätigt. "
        "Die Vorschau bleibt experimentell; interne Patchplätze und Reverbs wurden nicht adressiert."
    ): (
        "“{patch_name}” was sent in {message_count} DT1 messages ({data_byte_count} patch bytes). "
        "The D-50 did not confirm receipt. "
        "The preview remains experimental; internal patch slots and reverbs were not addressed."
    ),
    "Patch-Vorschau abgeschlossen": "Patch preview finished",
    "Patch-Vorschau gesendet: {patch_name}": "Patch preview sent: {patch_name}",
    "Bank-Senden blockiert": "Sending bank blocked",
    "Die Reverb-Basis 17–32 fehlt. Eine vollständige D-50-Bank kann so nicht gesendet werden.": (
        "Reverb set 17–32 is missing. A full D-50 bank cannot be sent without it."
    ),
    "Bitte MIDI-Ausgang und MIDI-Eingang für den D-50 auswählen": (
        "Please select the MIDI output and MIDI input for the D-50"
    ),
    "Bank kann nicht für MIDI vorbereitet werden": "The bank cannot be prepared for MIDI",
    (
        "ACHTUNG: Der folgende Handshake überschreibt die komplette interne D-50-Bank:\n\n"
        "• 64 Patchplätze\n• Reverbprogramme 17–32\n\n"
        "Arbeitsbank: {label}\nDevice ID: {device_id:02X}h"
    ): (
        "WARNING: The following handshake overwrites the entire internal D-50 bank:\n\n"
        "• 64 patch slots\n• Reverb programs 17–32\n\n"
        "Working bank: {label}\nDevice ID: {device_id:02X}h"
    ),
    "\n{filled_count} leere App-Slots werden als INIT SAW gesendet.": (
        "\n{filled_count} empty app slots will be sent as INIT SAW."
    ),
    (
        "\n\nVorher Backup erstellen, Memory Protect ausschalten und den D-50 "
        "in DATA TRANSFER → B.Load bereitstellen. Jetzt senden?"
    ): (
        "\n\nFirst make a backup, switch Memory Protect off and set the D-50 "
        "to DATA TRANSFER → B.Load. Send now?"
    ),
    "Komplette Bank an D-50 senden": "Send full bank to D-50",
    "Handshake mit D-50 B.Load wird gestartet…": "Starting handshake with D-50 B.Load…",
    "Bankempfang kann nicht gestartet werden": "Receiving the bank cannot be started",
    "Komplette Bank vom D-50 empfangen": "Receive full bank from D-50",
    (
        "Die Anwendung öffnet jetzt beide MIDI-Ports und wartet auf den Handshake.\n\n"
        "Danach am D-50 DATA TRANSFER → B.Dump starten. Die empfangene Bank ersetzt erst nach "
        "vollständiger Prüfung die aktuelle Arbeitsbank. Fortfahren?"
    ): (
        "The application now opens both MIDI ports and waits for the handshake.\n\n"
        "Then start DATA TRANSFER → B.Dump on the D-50. The received bank replaces the current "
        "working bank only after it has been fully checked. Continue?"
    ),
    "MIDI-Ports geöffnet; jetzt am D-50 B.Dump starten…": "MIDI ports opened; now start B.Dump on the D-50…",
    "Handshake wird vorbereitet": "Preparing handshake",
    (
        "Bank '{bank_label}' vollständig gesendet: {data_message_count} DAT-Blöcke, "
        "{data_byte_count} Byte, jeder Block vom D-50 bestätigt."
    ): (
        "Bank '{bank_label}' sent completely: {data_message_count} DAT blocks, "
        "{data_byte_count} bytes, every block confirmed by the D-50."
    ),
    "Bank-Senden abgeschlossen": "Sending bank finished",
    "D-50-Bank per Handshake gesendet": "D-50 bank sent by handshake",
    "Bankübertragung abgeschlossen": "Bank transfer finished",
    " · {duplicate_data_message_count} Dublette(n)": " · {duplicate_data_message_count} duplicate(s)",
    (
        "D-50-Bank empfangen: {unique_data_block_count} eindeutige DAT-Blöcke / "
        "{data_byte_count} Byte{duplicate_note}"
    ): "D-50 bank received: {unique_data_block_count} unique DAT blocks / {data_byte_count} bytes{duplicate_note}",
    "Vollständige D-50-Bank empfangen und geprüft. Bitte als Projekt oder SysEx sichern.": (
        "Full D-50 bank received and checked. Please save it as a project or SysEx."
    ),
    "Bank-Empfang abgeschlossen": "Receiving bank finished",
    "Bank empfangen": "Bank received",
    "64 Patches und Reverbs 17–32 wurden vollständig empfangen und in die Arbeitsbank übernommen.": (
        "64 patches and reverbs 17–32 were received completely and placed in the working bank."
    ),
    "Bankübertragung wurde abgebrochen.": "The bank transfer was cancelled.",
    "Abgebrochen": "Cancelled",
    "MIDI-Bankübertragung abgebrochen": "MIDI bank transfer cancelled",
    "Übertragung fehlgeschlagen": "Transfer failed",
    "MIDI-Bankübertragung fehlgeschlagen": "MIDI bank transfer failed",
    "Abbruch angefordert; Handshake wird sicher beendet…": "Cancelling; the handshake is being ended safely…",
    "Vorhören (experimentell): Dump into Buffer": "Preview (experimental): dump into buffer",
    "MIDI-Operation läuft": "MIDI operation running",
    "Bitte zuerst '{active_label}' beenden und auf den Abschluss warten.": (
        "Please end '{active_label}' first and wait until it has finished."
    ),
    "Neue Bank · 0/64 Patches · Reverbs fehlen": "New bank · 0/64 patches · reverbs missing",
    "Noch keine MIDI-Bankübertragung ausgeführt": "No MIDI bank transfer yet",
    "MIDI bereit": "MIDI ready",
    "MIDI / vollständige Bank": "MIDI / full bank",
    (
        "64 Patches und Reverbs 17–32 zuverlässig per Roland-Handshake senden oder empfangen. "
        "Die Patch-Vorschau in Matrix und Patchdetails ist experimentell und kann am realen "
        "D-50 Partials, Layer oder Splits fehlerhaft initialisieren."
    ): (
        "Send or receive 64 patches and reverbs 17–32 with the Roland handshake. "
        "The patch preview in matrix and patch details is experimental and may set up partials, "
        "layers or splits wrongly on a real D-50."
    ),
    "Bidirektionale MIDI-Verbindung": "Two-way MIDI connection",
    "Ausgang zum D-50:": "Output to D-50:",
    "Aktualisieren": "Refresh",
    "Eingang vom D-50:": "Input from D-50:",
    "Beide Ports testen": "Test both ports",
    "Patch-Vorschau-Abstand:": "Patch preview gap:",
    "Aktuelle Arbeitsbank": "Current working bank",
    "Komplette Bank an D-50 senden…": "Send full bank to D-50…",
    "Komplette Bank vom D-50 empfangen…": "Receive full bank from D-50…",
    "Abbrechen": "Cancel",
    "Übertragungsstatus": "Transfer status",
    "D-50 vorbereiten": "Prepare the D-50",
    (
        "Senden: Bank sichern, Memory Protect ausschalten und den D-50 in DATA TRANSFER → B.Load bereitstellen.\n"
        "Empfangen: zuerst hier den Empfang starten, dann am D-50 DATA TRANSFER → B.Dump auslösen.\n"
        "Für den Handshake müssen MIDI IN und MIDI OUT verbunden sein; Basic Channel und Device ID müssen passen."
    ): (
        "Send: back up the bank, switch Memory Protect off and set the D-50 to DATA TRANSFER → B.Load.\n"
        "Receive: start receiving here first, then trigger DATA TRANSFER → B.Dump on the D-50.\n"
        "The handshake needs both MIDI IN and MIDI OUT connected; Basic Channel and Device ID must match."
    ),
    "{label} · {occupied}/64 Patches · {empty} leer · {reverb_text}": (
        "{label} · {occupied}/64 patches · {empty} empty · {reverb_text}"
    ),
    "MIDI beschäftigt: {label}": "MIDI busy: {label}",
    # Patch details
    "Patchdetails": "Patch details",
    "Patchname": "Patch name",
    "Quelle": "Source",
    "Originalslot": "Original slot",
    "Kategorie:": "Category:",
    "Bewertung:": "Rating:",
    "Notizen:": "Notes:",
    "Metadaten übernehmen": "Apply metadata",
    "Als SysEx speichern": "Save as SysEx",
    "Im D-50 vorhören (experimentell)": "Preview on D-50 (experimental)",
    "Kein Patch ausgewählt": "No patch selected",
    "Fest im D-50 (Reverb 1–16)": "Fixed in D-50 (reverb 1–16)",
    "Bank-Reverb vorhanden (17–32)": "Bank reverb present (17–32)",
    "Original-Reverb fehlt oder ist unbekannt": "Original reverb missing or unknown",
    "Bank-Reverb zugeordnet": "Bank reverb assigned",
    "Reverbkonflikt": "Reverb conflict",
}

# Messages raised below the GUI. They arrive as finished German text and are
# matched against these templates, so codec and MIDI code stay unaware of languages.
MESSAGES: dict[str, str] = {
    "Eine D-50-Adresse muss aus genau drei Bytes bestehen": "A D-50 address must consist of exactly three bytes",
    "Jedes D-50-Adressbyte muss zwischen 00h und 7Fh liegen": "Every D-50 address byte must be between 00h and 7Fh",
    "Es werden drei Adressbytes benötigt": "Three address bytes are required",
    "Slotindex muss zwischen 0 und 63 liegen": "Slot index must be between 0 and 63",
    "Reverbnummer muss zwischen 17 und 32 liegen": "Reverb number must be between 17 and 32",
    "Datei enthält nur einen Teil einer Bank": "The file contains only part of a bank",
    "Keine vollständige D-50-Bank: {detail}": "Not a full D-50 bank: {detail}",
    "Interner Fehler: Banknutzdaten haben eine unerwartete Länge": "Internal error: bank data has an unexpected length",
    "{field} ist länger als {max_length} Zeichen": "{field} is longer than {max_length} characters",
    "{field} enthält unzulässige Zeichen: {shown}": "{field} contains characters that are not allowed: {shown}",
    "{field} enthält ungültiges D-50-Zeichen 0x{value} an Position {index}": (
        "{field} contains invalid D-50 character 0x{value} at position {index}"
    ),
    "Das Ersatzzeichen ist im D-50-Zeichensatz nicht zulässig": "The replacement character is not in the D-50 character set",
    "Roland-Prüfsummenwerte müssen 7-Bit-Daten sein": "Roland checksum values must be 7-bit data",
    "Keine SysEx-Datei": "Not a SysEx file",
    "Roland-SysEx erkannt, aber nicht D-50": "Roland SysEx found, but not for the D-50",
    "Datei enthält nicht unterstützte D-50-Handshake- oder Command-Daten": (
        "The file contains unsupported D-50 handshake or command data"
    ),
    "Device ID muss zwischen 00h und 1Fh liegen": "Device ID must be between 00h and 1Fh",
    "Handshake-Anfrage muss WSD oder RQD sein": "A handshake request must be WSD or RQD",
    "DAT-Nutzdaten müssen 1 bis {limit} Byte lang sein": "DAT data must be 1 to {limit} bytes long",
    "DAT-Nutzdaten müssen vollständig 7-Bit sein": "DAT data must be 7-bit throughout",
    "Unbekannte Handshake-Steuernachricht": "Unknown handshake control message",
    "Ungültiger Handshake-SysEx-Rahmen": "Invalid handshake SysEx frame",
    "Handshake enthält ungültige Datenbytes": "The handshake contains invalid data bytes",
    "SysEx ist kein D-50-Handshake": "The SysEx message is not a D-50 handshake",
    "Ungültige Device ID 0x{value}": "Invalid device ID 0x{value}",
    "Unbekanntes Handshake-Kommando 0x{value}": "Unknown handshake command 0x{value}",
    "Ungültige Handshake-Steuernachricht": "Invalid handshake control message",
    "WSD/RQD besitzt eine ungültige Länge": "WSD/RQD has an invalid length",
    "Ungültige WSD/RQD-Prüfsumme": "Invalid WSD/RQD checksum",
    "DAT-Nachricht ist zu kurz": "The DAT message is too short",
    "DAT-Nutzdaten besitzen eine ungültige Länge": "The DAT data has an invalid length",
    "Ungültige DAT-Prüfsumme": "Invalid DAT checksum",
    "Ein D-50-Patch muss {size} Byte enthalten": "A D-50 patch must contain {size} bytes",
    "Upper Tone-Name": "Upper tone name",
    "Lower Tone-Name": "Lower tone name",
    "Ungültiger gespeicherter Reverb Type {value}": "Invalid stored reverb type {value}",
    "Reverbblock muss {size} Byte lang sein": "A reverb block must be {size} bytes long",
    "Kein vollständiger D-50-Einzelpatch: {detail}": "Not a complete D-50 single patch: {detail}",
    "Preview-SysEx muss genau sieben DT1-Nachrichten enthalten, erhalten: {count}": (
        "Preview SysEx must contain exactly seven DT1 messages, got {count}"
    ),
    "Preview-Block {index} hat Adresse {address}, erwartet {expected}": (
        "Preview block {index} has address {address}, expected {expected}"
    ),
    "Preview-Block {index} enthält {count} statt {size} Datenbytes": (
        "Preview block {index} contains {count} instead of {size} data bytes"
    ),
    "Preview-Blöcke enthalten nicht exakt 448 Patchbytes": "The preview blocks do not contain exactly 448 patch bytes",
    "Fremdbytes außerhalb von SysEx bei Byte {start} bis {end}": "Foreign bytes outside SysEx at bytes {start} to {end}",
    "SysEx-Endbyte F7 ohne Startbyte": "SysEx end byte F7 without a start byte",
    "Neue SysEx-Nachricht beginnt, bevor die Nachricht bei Byte {start} beendet wurde": (
        "A new SysEx message starts before the message at byte {start} has ended"
    ),
    "Ungültiges Datenbyte 0x{value} innerhalb einer SysEx-Nachricht": "Invalid data byte 0x{value} inside a SysEx message",
    "SysEx-Nachricht bei Byte {start} endet ohne F7": "The SysEx message at byte {start} ends without F7",
    "D-50-DT1-Nachricht ist zu kurz": "The D-50 DT1 message is too short",
    "SysEx-Nachricht benötigt F0 am Anfang und F7 am Ende": "A SysEx message needs F0 at the start and F7 at the end",
    "SysEx enthält ein Datenbyte außerhalb des 7-Bit-Bereichs": (
        "The SysEx message contains a data byte outside the 7-bit range"
    ),
    "SysEx stammt nicht von Roland": "The SysEx message is not from Roland",
    "Ungültige D-50 Device ID 0x{value}": "Invalid D-50 device ID 0x{value}",
    "Nicht unterstützte D-50 Command ID 0x{value}": "Unsupported D-50 command ID 0x{value}",
    "D-50-DT1-Nachricht enthält keine Nutzdaten": "The D-50 DT1 message contains no data",
    "D-50-DT1-Nutzdaten überschreiten {limit} Byte": "The D-50 DT1 data exceeds {limit} bytes",
    "Ungültige D-50-Prüfsumme in Nachricht {index}": "Invalid D-50 checksum in message {index}",
    "DT1-Nutzdaten müssen 1 bis {limit} Byte lang sein": "DT1 data must be 1 to {limit} bytes long",
    "DT1-Nutzdaten müssen vollständig 7-Bit sein": "DT1 data must be 7-bit throughout",
    "Adressierter Speicher ist unvollständig; Daten an Adresse {address} fehlen": (
        "Addressed memory is incomplete; data at address {address} is missing"
    ),
    "Datei mischt Device IDs 0x{first} und 0x{second}": "The file mixes device IDs 0x{first} and 0x{second}",
    "DT1-Daten überschreiten den D-50-Adressraum": "The DT1 data exceeds the D-50 address space",
    "DT1-Nachricht liegt außerhalb der unterstützten D-50 Temporary-/Work-Areas ({address})": (
        "The DT1 message is outside the supported D-50 temporary/work areas ({address})"
    ),
    "Bank enthält widersprüchliche Daten an Adresse {address}; zuerst Nachricht {message}": (
        "The bank contains conflicting data at address {address}; first in message {message}"
    ),
    "Eine vollständige D-50-Bank benötigt 64 Patches, erhalten: {count}": "A full D-50 bank needs 64 patches, got {count}",
    "Eine vollständige D-50-Bank benötigt 16 Reverbblöcke, erhalten: {count}": (
        "A full D-50 bank needs 16 reverb blocks, got {count}"
    ),
    "Reverbblöcke müssen lückenlos in der Reihenfolge 17 bis 32 vorliegen": (
        "Reverb blocks must be in order from 17 to 32 without gaps"
    ),
    "Ein D-50-Patch muss 448 Byte enthalten, erhalten: {count}": "A D-50 patch must contain 448 bytes, got {count}",
    "Patchdaten enthalten ein Byte außerhalb des 7-Bit-Bereichs": "The patch data contains a byte outside the 7-bit range",
    "Reverb Type muss zwischen 1 und 32 liegen": "Reverb type must be between 1 and 32",
    "source_device_id muss zwischen 00h und 1Fh liegen": "source_device_id must be between 00h and 1Fh",
    "source_slot muss zwischen 0 und 63 liegen": "source_slot must be between 0 and 63",
    "Bewertung muss zwischen 1 und 6 liegen": "Rating must be between 1 and 6",
    "Originalposition muss zwischen 0 und 63 liegen": "Original position must be between 0 and 63",
    "Sequenznummer darf nicht negativ sein": "Sequence number must not be negative",
    "Eine Arbeitsbank muss genau 64 Slots enthalten": "A working bank must contain exactly 64 slots",
    "Reverbnummer und Reverbobjekt stimmen nicht überein": "Reverb number and reverb object do not match",
    "Nur Reverbblöcke 17 bis 32 sind zulässig": "Only reverb blocks 17 to 32 are allowed",
    "Eine Reverb-Basis muss alle Programme 17 bis 32 enthalten": "A reverb set must contain all programs 17 to 32",
    "Zielslot muss zwischen 0 und 63 liegen": "Target slot must be between 0 and 63",
    "Nicht genügend freie Slots: benötigt {needed}, frei {free}": "Not enough free slots: {needed} needed, {free} free",
    "Unbekannter Sortierschlüssel: {key}": "Unknown sort key: {key}",
    "Leerer Slot besitzt keine Patchdetails": "An empty slot has no patch details",
    "Reverb-Basis 17–32 fehlt. Bitte zuerst 'Reverbs aus Bank übernehmen' verwenden.": (
        "Reverb set 17–32 is missing. Please use 'Reverbs from bank' first."
    ),
    "Die Arbeitsbank enthält {count} leere Slots; ein expliziter Füllpatch ist erforderlich.": (
        "The working bank contains {count} empty slots; an explicit fill patch is required."
    ),
    "Bankexport enthält weiterhin leere Slots": "The bank export still contains empty slots",
    "Ein D-50-Reverbblock muss 376 Byte enthalten, erhalten: {count}": (
        "A D-50 reverb block must contain 376 bytes, got {count}"
    ),
    "Reverbdaten enthalten ein Byte außerhalb des 7-Bit-Bereichs": (
        "The reverb data contains a byte outside the 7-bit range"
    ),
    "Bankübertragung wurde abgebrochen": "The bank transfer was cancelled",
    "Beschädigte D-50-Handshake-Nachricht für den aktiven Transfer: {exc}": (
        "Damaged D-50 handshake message for the active transfer: {exc}"
    ),
    "Gesamtzeitlimit für den D-50-Bankempfang wurde überschritten": (
        "The total time limit for receiving the D-50 bank was exceeded"
    ),
    "Keine erwartete D-50-Handshake-Antwort mit Device ID {device_id} innerhalb von {seconds} s": (
        "No expected D-50 handshake reply with device ID {device_id} within {seconds} s"
    ),
    "Der D-50 hat die Bankübertragung zurückgewiesen (RJC)": "The D-50 rejected the bank transfer (RJC)",
    "Unerwartete D-50-Antwort 0x{command} statt ACK": "Unexpected D-50 reply 0x{command} instead of ACK",
    "Der D-50 meldet wiederholt einen Übertragungsfehler (ERR)": "The D-50 repeatedly reports a transfer error (ERR)",
    "MIDI-Ausgang konnte nicht geschlossen werden: {exc}": "The MIDI output could not be closed: {exc}",
    "MIDI-Eingang konnte nicht geschlossen werden: {exc}": "The MIDI input could not be closed: {exc}",
    "MIDI-{label} konnte nicht geschlossen werden: {exc}": "MIDI {label} could not be closed: {exc}",
    "Für Handshake-Senden werden MIDI-Ausgang und MIDI-Eingang benötigt": (
        "Sending by handshake needs a MIDI output and a MIDI input"
    ),
    "Für Handshake-Empfang werden MIDI-Ausgang und MIDI-Eingang benötigt": (
        "Receiving by handshake needs a MIDI output and a MIDI input"
    ),
    "Das Gesamtzeitlimit muss größer als null sein": "The total time limit must be greater than zero",
    "Die erlaubte Zahl identischer DAT-Dubletten darf nicht negativ sein": (
        "The allowed number of identical DAT duplicates must not be negative"
    ),
    "Der D-50 hat den Bankdump abgebrochen (RJC)": "The D-50 aborted the bank dump (RJC)",
    "D-50 kündigt nicht die vollständige Bank an: Adresse {address}, Größe {size}": (
        "The D-50 does not announce the full bank: address {address}, size {size}"
    ),
    "D-50 beendete den Dump unvollständig: {count} von {total} Byte": (
        "The D-50 ended the dump early: {count} of {total} bytes"
    ),
    "D-50-DAT liegt außerhalb des vollständigen Bankadressraums": "D-50 DAT is outside the full bank address space",
    "D-50 sendete widersprüchliche DAT-Daten für denselben Block": "The D-50 sent conflicting DAT data for the same block",
    "Zu viele identische DAT-Dubletten ({count}); möglicher MIDI-Loop": (
        "Too many identical DAT duplicates ({count}); possible MIDI loop"
    ),
    "D-50 sendete widersprüchliche Daten für dieselbe Bankadresse": (
        "The D-50 sent conflicting data for the same bank address"
    ),
    "Handshake starten": "Starting handshake",
    "Bank senden": "Sending bank",
    "Bank empfangen": "Receiving bank",
    "Warte auf D-50 B.Dump": "Waiting for D-50 B.Dump",
    "Keine MIDI-Operation": "No MIDI operation",
    "Bank-Senden": "Sending bank",
    "Bank-Empfang": "Receiving bank",
    "Patch-Vorschau": "Patch preview",
    "MIDI-Porttest": "MIDI port test",
    "MIDI-Portaktualisierung": "MIDI port refresh",
    "IDLE kann nicht als MIDI-Operation gestartet werden": "IDLE cannot be started as a MIDI operation",
    "MIDI-Unterstützung fehlt. Installiere mido und python-rtmidi.": (
        "MIDI support is missing. Install mido and python-rtmidi."
    ),
    "MIDI-Ausgänge konnten nicht gelesen werden: {exc}": "The MIDI outputs could not be read: {exc}",
    "MIDI-Eingänge konnten nicht gelesen werden: {exc}": "The MIDI inputs could not be read: {exc}",
    "MIDI-Ausgang '{name}' konnte nicht geöffnet werden: {exc}": "MIDI output '{name}' could not be opened: {exc}",
    "MIDI-Eingang '{name}' konnte nicht geöffnet werden: {exc}": "MIDI input '{name}' could not be opened: {exc}",
    "Temporary-Buffer-Plan enthält unerwartete Zieladressen": (
        "The temporary buffer plan contains unexpected target addresses"
    ),
    "Temporary-Buffer-Plan enthält keine vollständigen Patchdaten": (
        "The temporary buffer plan does not contain complete patch data"
    ),
    "Kein MIDI-Ausgang ausgewählt": "No MIDI output selected",
    "Kein MIDI-Eingang ausgewählt": "No MIDI input selected",
    "Zwischen DT1-Nachrichten sind mindestens {delay} ms erforderlich": (
        "At least {delay} ms are required between DT1 messages"
    ),
    "MIDI-Sendung wurde abgebrochen: {exc}": "MIDI sending was aborted: {exc}",
    "Abschlusswartezeit der MIDI-Sendung ist fehlgeschlagen: {exc}": (
        "The final wait of the MIDI transmission failed: {exc}"
    ),
    "Der ausgewählte Slot ist leer": "The selected slot is empty",
    "Zieldatei existiert bereits: {target}": "The target file already exists: {target}",
    "Serialisierung ist bei identischen Eingaben nicht deterministisch": (
        "Serialisation is not deterministic for identical input"
    ),
    "Preview-Blöcke stehen nicht in der erwarteten Reihenfolge": "The preview blocks are not in the expected order",
    "Preview-Blöcke enthalten eine abweichende Device-ID": "The preview blocks contain a different device ID",
    "{field} muss Base64-Text sein": "{field} must be Base64 text",
    "{field} enthält ungültige Base64-Daten": "{field} contains invalid Base64 data",
    "Projektwurzel muss ein JSON-Objekt sein": "The project root must be a JSON object",
    "Datei ist kein D-50-Librarian-Projekt": "The file is not a D-50 Librarian project",
    "Nicht unterstützte Projektschema-Version: {version}": "Unsupported project schema version: {version}",
    "Projektlabel fehlt oder ist ungültig": "The project label is missing or invalid",
    "Projekt enthält eine ungültige Device ID": "The project contains an invalid device ID",
    "Projekt-Reverb-Liste fehlt": "The project reverb list is missing",
    "Ungültiger Reverb-Eintrag": "Invalid reverb entry",
    "Reverb {number} ist doppelt vorhanden": "Reverb {number} appears twice",
    "Projekt muss genau 64 Sloteinträge enthalten": "The project must contain exactly 64 slot entries",
    "Ungültiger Sloteintrag {slot}": "Invalid slot entry {slot}",
    "Ungültiger Reverb-Hash in Slot {slot}": "Invalid reverb hash in slot {slot}",
    "Ungültiger Reverbstatus in Slot {slot}": "Invalid reverb status in slot {slot}",
    "Ungültige Metadaten in Slot {slot}": "Invalid metadata in slot {slot}",
    "Ungültige Bewertung/Sequenz in Slot {slot}": "Invalid rating/sequence in slot {slot}",
    "Ungültige Originalposition in Slot {slot}": "Invalid original position in slot {slot}",
    "source_bank_path muss Text oder null sein": "source_bank_path must be text or null",
    "next_sequence ist ungültig": "next_sequence is invalid",
    "Projektdatei ist kein gültiges UTF-8-JSON: {exc}": "The project file is not valid UTF-8 JSON: {exc}",
}
