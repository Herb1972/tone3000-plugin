# Eigenes Pedal schreiben

Ein Pedal ist eine Textdatei im JSFX-Format von Reaper. Ablage:
`~/.config/TONE3000/Pedals/` (Vorlagen: `resources/pedals/`). Dieselbe Datei
läuft in Reaper (`~/.config/REAPER/Effects/`), dort gibt es einen Editor.

```
desc:Booster
//t3k: mix=100 color=#3a6ea5
slider1:6<0,24,0.1>Gain (dB)
slider2:0<0,1,1{Clean,Clip}>Mode

@slider
g = 10^(slider1/20);

@sample
spl0 *= g; spl1 *= g;
slider2 ? ( spl0 = max(-1, min(1, spl0)); spl1 = max(-1, min(1, spl1)); );
```

- `sliderN:Vorgabe<min,max,Schritt>Name (Einheit)`; `:log` hinter dem Schritt
  gibt eine logarithmische Kurve, `{A,B}` eine Auswahl. Ein `-` vor dem Namen
  versteckt den Regler.
- `//t3k:` ist für Reaper ein Kommentar: Mix beim Laden (Prozent) und Farbe.
- Keinen eigenen Dry/Wet-Regler: das macht der Mix des Blocks.
- Bild (optional): gleichnamige `.png` oder `.jpg` daneben.
- Nicht möglich: `@gfx`, `import`, MIDI, Datei-Regler.
- Viel Speicher: `options:maxmem=… prealloc=*`, kein großes `memset` in `@init`.
- Geladen wird eine Kopie. Nach einer Änderung das Pedal neu laden; die Regler
  stehen dann wieder auf Vorgabe.
- Presets enthalten die Pedaldatei. JSFX ist Programmcode: nur Dateien aus
  vertrauter Quelle laden.
- Stereo-Effekte gehören hinter das letzte Amp-Modell, davor wird mono daraus.
