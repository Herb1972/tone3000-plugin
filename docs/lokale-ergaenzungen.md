# Lokale Ergänzungen (nicht upstream) — bei jedem Release neu einbauen

Stand: 2026-12-20. Herbs Starter `~/.local/bin/TONE3000-entstoert` enthält alle drei.

| Ergänzung | Wo | Seit |
|---|---|---|
| ALSA-Hänger-Patch `T3K_ALSA_STALL_RECOVER` | `CMakeLists.txt` (JUCE-Patch) | 2026-11-28 |
| Regelbare Pedale (JSFX) | `PedalEngine`, `PedalPanel` u. a., siehe `docs/pedale.md` | 2026-12-20 |
| Looper-Knopf in der Kopfleiste | `plugin/ui/views/LooperLauncher.h` + 11 Zeilen in `PluginHeader.h/.cpp` | 2026-12-20 |

## Neues Release übernehmen
1. `git fetch upstream --tags`, neuen Branch `vX.Y.Z-pedale` vom Release-Tag.
2. Die Commits des alten Branches übernehmen: `git cherry-pick <Tag>..v0.0.14-pedale` (nur Feature-Commits;
   reine CLAUDE.md-/Sitzungs-Commits dürfen mit, stören nicht). Konflikte meist in `PluginHeader.cpp`
   (Knopf: drei kleine Blöcke) und `ChainBlock`/`ProcessorChain` (Pedale).
3. Bauen, `DspTests`, `UiTestbed --selftest` (unter `xvfb-run`), mit `HOME=<leer>` starten.
4. Alte Datei sichern (`TONE3000-entstoert-<alt>`), neue nach `~/.local/bin/TONE3000-entstoert`.

## Looper-Knopf
Erscheint nur in der Standalone und nur, wenn `~/.local/bin/jazz-looper` existiert. Startet den Looper losgelöst
(`setsid`), er läuft weiter, wenn TONE3000 schließt. Projekt: `~/projekte/jazz-looper`.

## Andere Maschine (P500)
Der Zweig `v0.0.14-pedale` liegt auf Herbs Fork (`fork`, GitHub), nicht im Server-Abgleich.
Auf einer anderen Maschine: `git fetch fork && git switch v0.0.14-pedale`, dann bauen wie oben.
Nach neuen Commits hier `git push fork` nicht vergessen.
