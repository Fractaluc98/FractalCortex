# FractalCortex (by Fractaluc)

Delay/Reverb aus 8 Delay-Zellen in einem verlustfreien Feedback-Netz.
Die Zellen werden von Transienten, Tempo-Clock oder per Hand gefeuert. Jede Zelle hat
eine eigene Function (Hüllkurve + Oszillator), die FOCUS, BLOOM, BEND und SWELL steuert.

- WEB: isoliert → Echo-Ring → verschränkter Raum (ein Regler, immer verlustfrei)
- SIZE 5 ms – 2 s oder Notenwert, Tape-Glide
- 5 Feuer-Modi: Index, Round, Parallel, Cascade, Cycle
- COUPLE / SKEW, FREEZE, RANDOMIZE / MUTATE / UNDO, FUNCTIONS THRU
- 11 Werkspresets, eigene Presets in `Dokumente\FractalCortex\Presets`
- Fenster skalierbar 60–200 %

Formate: VST3 (Windows 64-bit, macOS Universal) und AU (macOS). Build per GitHub Actions (`.github/workflows/build.yml`).

## Installieren / Updaten (Windows)

PowerShell öffnen und einfügen:

```
irm https://raw.githubusercontent.com/Fractaluc98/fractalcortex/main/install.ps1 | iex
```

Lädt die neueste Version, legt eine alte Version in den Papierkorb und installiert nach `C:\Program Files\Common Files\VST3`.

## Installieren / Updaten (Mac)

Terminal öffnen und einfügen:

```
curl -fsSL https://raw.githubusercontent.com/Fractaluc98/fractalcortex/main/install-mac.sh | bash
```

Lädt die neueste Version, legt alte Versionen in den Papierkorb, installiert VST3 und AU in `~/Library/Audio/Plug-Ins` und öffnet Ableton Live 12.
