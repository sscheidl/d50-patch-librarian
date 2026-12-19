# D-50 Patch Librarian – native Version

Windows-Anwendung in C++20 und Qt 6 für Patchbänke des Roland D-50. Sie läuft ohne Python und nutzt für MIDI die
TAUREON MIDI Engine.

**Stand: 1.0.0-alpha.1, nicht freigegeben.** Die Übertragung zum und vom Gerät wurde nur mit einem simulierten D-50
geprüft. Vor dem ersten Einsatz am echten Gerät gilt der [Hardware-Testplan](docs/HARDWARE_TEST_PLAN.md).

## Funktionen

- Bänke, Einzelpatches, Patchordner und Projekte (`.d50proj`, auch aus Python 0.2.1 und 0.4.2) öffnen
- 64 Slots ordnen: ziehen, tauschen, kopieren, duplizieren, sortieren, leeren, nachrücken; 200 Schritte rückgängig
- Namen, Kategorie, Bewertung und Notizen je Patch
- Reverbs 17–32 mit den Patches verfolgen. Fehlt der ursprüngliche Reverb oder weicht er ab, wird das angezeigt und
  sperrt Vollexport und Senden, bis es geklärt ist
- Bank und Einzelpatches als SysEx exportieren
- experimentell: Patch im Klangspeicher des D-50 vorhören, Bank empfangen, Bank senden

Nicht enthalten: Klangparameter bearbeiten, andere Geräte als der D-50, Online-Funktionen.

## Bauen

Voraussetzungen: Windows 10/11 x64, Visual Studio 2022 (v143) mit Windows SDK, CMake ab 3.25, Git, PowerShell 7,
Qt 6.10.3 `msvc2022_64`.

Alle Befehle im Ordner `native` ausführen:

```powershell
$env:QT_ROOT_DIR = 'C:\Qt\6.10.3\msvc2022_64'
./tools/AcquireEngine.ps1
cmake --preset windows-msvc
cmake --build --preset release --parallel
ctest --preset release
```

`AcquireEngine.ps1` holt genau die Engine-Revision aus `cmake/engine-revision.txt` und installiert sie nach
`build/engine`. Eine andere Revision lehnt CMake ab. Das Programm liegt danach in
`build/windows-msvc/bin/Release/D50PatchLibrarian.exe`. Zum Start aus dem Buildordner muss `%QT_ROOT_DIR%\bin` im
`PATH` stehen.

| Variante | Befehle |
|---|---|
| ohne Qt (Codec, Protokoll, MIDI-Jobs) | Presets `windows-msvc-core`, `core-debug`, `core-release` |
| mit Windows MIDI Services | `./tools/AcquireEngine.ps1 -WithWms`, Presets `windows-msvc-wms`, `wms-release` |
| portabler Ordner | `./tools/PackagePortable.ps1 -BuildDirectory build/windows-msvc -EngineSource build/engine-work/source -Destination build/portable -Revision (git rev-parse HEAD)` |

Die Dateien von Windows MIDI Services (Preview) dürfen nicht weitergegeben werden. Der portable Ordner enthält deshalb
nur den WinMM-Weg.

## Tests

Kein Test öffnet oder sucht einen MIDI-Port. Was geprüft wird und was offen ist, steht im
[Testplan](docs/TEST_PLAN.md). Der Vergleich mit der Python-Version braucht deren Quellstand:

```powershell
git worktree add build/python-042 608f76767ea9dfad5e6236acab275fffecd423cf
cmake --preset windows-msvc "-DD50_PYTHON_REFERENCE=$PWD/build/python-042"
```

## Dokumente

| Datei | Inhalt |
|---|---|
| [STATUS.md](docs/STATUS.md) | Stand je Gate, Nachweise, offene Punkte, Fortsetzung |
| [ADR 0001](docs/adr/0001-architecture-and-engine-boundary.md) | Schichten, Engine-Pin, Hardwaregrenze |
| [PROTOCOL_EVIDENCE.md](docs/PROTOCOL_EVIDENCE.md) | Belege zu Protokoll und Wertebereichen, Abweichungen von Python |
| [PROJECT_FORMAT.md](docs/PROJECT_FORMAT.md) | Dateiformat und Kompatibilität |
| [TEST_PLAN.md](docs/TEST_PLAN.md) | automatisierte Tests und manuelle Prüfung |
| [HARDWARE_TEST_PLAN.md](docs/HARDWARE_TEST_PLAN.md) | Abnahme am echten D-50 |
| [CHANGELOG.md](CHANGELOG.md) | Änderungen und Entwurf der Versionshinweise |

Das Projekt steht unter der [MIT-Lizenz](../LICENSE). Die Lizenzen der Bibliotheken stehen in
[THIRD-PARTY-NOTICES.txt](packaging/THIRD-PARTY-NOTICES.txt).
