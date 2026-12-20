# Entscheidungen


## 2026-12-20 — Looper-Knopf in der Kopfleiste
- Herbs Wunsch: TONE3000 soll den Jazz-Looper starten können. Eigene Datei `LooperLauncher.h`, in
  `PluginHeader` nur ein Knopf links neben der Stimmgabel; nur Standalone und nur wenn der Looper installiert ist.
- Wird wie die Pedale bei jedem Release neu eingebaut (`docs/lokale-ergaenzungen.md`).
  Rückweg: `~/.local/bin/TONE3000-entstoert-pedale`.
## 2026-12-20 — Regelbare Pedale als JSFX-Dateien
- Ein Pedal ist eine JSFX-Textdatei (Reapers Effektformat), gerechnet von ysfx
  v0.0.47; kein eigenes Format, kein Build je Pedal, dieselbe Datei läuft in Reaper.
- Es wird wie ein lokales Modell geladen (Format `jsfx`): Presets, Undo und
  Kopieren funktionieren dadurch ohne Sondercode. Hochladen ist kein Ziel.
- Die sechs Effekte aus `effect-blocks` sind übertragen (Nulltest: höchstens
  −99,9 dB Abweichung zur C++-Fassung).
- Das Leisten-Icon startet die Pedal-Version (Herbs Auftrag), Rückweg
  `~/.local/bin/TONE3000-entstoert-0.0.14`.
- Presets je Pedal (Herbs Wunsch) als JSON unter `Pedals/Presets/<Pedal>/`:
  Regler und Mix, nicht In/Out/EQ. Überschreiben und Löschen ohne Nachfrage.
- Geprüft: 392 DspTests, UI-Selbsttest, App unter xvfb. Ungeprüft: Klang und
  Aussetzer am echten Audiogerät.
