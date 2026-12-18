# Fixtures

Alle Dateien sind synthetisch und enthalten keine Klänge von Roland oder Dritten.

| Datei | Herkunft |
|---|---|
| `documented_bank.syx` | `tests/tools/generate_fixtures.py`, ohne Codec einer der beiden Implementierungen; Slot 1-1 Minima, Slot 1-2 Maxima, übrige Werte deterministisch innerhalb der dokumentierten Bereiche |
| `documented_bank.expected.tsv` | Namen, Reverb und SHA-256, dekodiert von Python 0.2.1 und 0.4.2 (identisch) |
| `project_v0_2_1.d50proj` | gespeichert vom Python-Stand `4577136` |
| `project_v0_4_2.d50proj` | gespeichert vom Python-Stand `608f767` |

Prüfen oder neu erzeugen:

```powershell
python native/tests/tools/generate_fixtures.py --reference-042 <Quellbaum 608f767> --reference-021 <Quellbaum 4577136> --check
```

Zusätzlich lesen die Tests die unveränderten Golden-Dateien des Python-Projekts aus `tests/fixtures/`. Deren Füllmuster ist
strukturell gültig, liegt aber teilweise außerhalb der dokumentierten Parameterbereiche.
