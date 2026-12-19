# tone3000-plugin — Arbeitsklon (Fremdprojekt)

Status: aktiv · Stand: 2026-12-19 · v0.0.14 + Stall-Recover-Patch gebaut, liegt zum Test neben dem Starter (0.0.12)

## Richtung seit 2026-11-08
Keine Effektblock-Entwicklung mehr (#141/#142 ohne Reaktion, #143
unbeantwortet; vicaub schloss #208 am 07.10. zugunsten von #143). Ziel:
aktuelles Upstream bauen, live stabil spielen. Drumherum eigene Projekte:
`~/projekte/tone3000-watch` (Absturz-/Xrun-Wächter, Auto-Neustart,
`--jack`, `--bericht`) und `~/projekte/tone3000-presets` (Top-20-Presets
offline, `top20.py`). Stotter-Befund und englischer Issue-Entwurf: NAM-GUI
`docs/tone3000-upstream-entwuerfe.md`.
**Kein eigenes Projekt**, sondern ein Klon von
`github.com/tone-3000/tone3000-plugin` (MIT), Remote `upstream`. Fork
`github.com/Herb1972/tone3000-plugin` als Remote `fork` (nur PR-Branches,
gh-Login Herb1972). Effekt-Recherche (ruht) in NAM-GUI:
`docs/tone3000-effekte-konzept.md`, `docs/effekte-inventar.md`.

## Branches
- `v0.0.14-stall-recover` — **ausgecheckt, im Test** (seit 2026-12-19): Tag
  v0.0.14 + `T3K_ALSA_STALL_RECOVER` (passt unverändert auf JUCE 9.0.7;
  `T3K_ALSA_CLOSE_STUCK_TIMEOUT` steckt jetzt in JUCE). Build `build-0.0.14/`,
  installiert als `~/.local/bin/TONE3000-entstoert-0.0.14` mit eigenem Starter.
  Tests 375/376; `ChainMergeTest.SetAndClearUnderSignalNeverClick` schwankt
  (einzeln 5 von 6 ok). VST3/LV2/CLAP, Werks-Presets, P500: noch 0.0.12.
  JUCE-Quellen für 0.0.12 liegen in `libs-0.0.12/` (für Rückbau zurückbenennen).
  Sicherung Konfig + alter Starter: `~/tone3000-backup-0.0.12-2026-12-19/`.
- `v0.0.12-build` — **installiert** (2026-11-08): v0.0.11-build
  + Tag v0.0.12, 244/244 DSP-Tests. Nur Bugfixes (IR-CPU unabhängig von der
  Host-Blockgröße #146, EQ bei Oversampling, Scrollen, CC-UI, Touch). Backup
  der 0.0.11-Installation: `~/tone3000-backup-0.0.11-2026-11-08/`.
- `v0.0.11-build`, `v0.0.9-build` — Rückwege (reine Version + CLAUDE.md).
  Backups: `~/tone3000-backup-0.0.9-effect-blocks-2026-10-03/`,
  `~/tone3000-backup-0.0.8-2026-09-15/`.
- `effect-blocks` (0.0.9, Vertrag `EffectBlock.h` + sechs Effekte),
  `effekt-bloecke` (0.0.8), `fit-chain-tiles` (#141), `fit-gear-filter-row`
  (#142): **ruhen, Branches bleiben.** Verlauf: NAM-GUI-Entwürfe-Doku.
- `v0.0.12-stall-recover` — **Herbs Starter** (Leiste, seit
  2026-11-28): v0.0.12-build + lokaler JUCE-Patch `T3K_ALSA_STALL_RECOVER`
  in `CMakeLists.txt` (Commit `931af3d`): hängenden ALSA-Duplex-Stream nach
  500 ms neu aufsetzen, Puffer bleibt 128. Build `recover-build/`, 244/244.
  Installiert als `~/.local/bin/TONE3000-entstoert`, Starter
  `tone3000-entstoert.desktop`; normales `TONE3000` bleibt Rückweg.
  **Bei jedem Update Patch mitnehmen und wieder so installieren.**

## Quickstart Build (Linux, v0.0.12, getestet 2026-11-08)
```sh
git submodule update --init --recursive
cmake -B release-build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/linux-toolchain.cmake      # holt JUCE nach libs/
cmake --build release-build -j8                           # ~5 min
./release-build/test/DspTests_artefacts/Release/DspTests  # ~95 s
# Tests mit XDG_CONFIG_HOME=<leerer Ordner> starten: sie schreiben sonst in
# Herbs LocalModels/ (das App-Log liegt evtl. trotzdem in ~/.config/TONE3000)
```
Kein npm-Schritt mehr. `build/` enthält noch den alten Effektblock-Build
(0.0.9); für `effect-blocks` gilt der Quickstart in dessen CLAUDE.md.
Artefakte: `release-build/plugin/TONE3000_artefacts/Release/{Standalone,VST3,LV2,CLAP}`.
Installieren **von Hand** (nicht `script/installer/linux/install.sh`, das
überschreibt Herbs Icon `tone3000-gitarre` und die .desktop): Standalone →
`~/.local/bin/TONE3000`, Bundles → `~/.vst3`, `~/.lv2`, `~/.clap`. Vorher
`pgrep TONE3000`. Werks-Presets: `resources/factory-presets/*.t3kpreset` →
`~/.config/TONE3000/Presets/Factory/`. Braucht `libjack-jackd2-dev` (JACK-Backend seit v0.0.8).

## Blocker
- **Hänger bei Puffer 128** (256 ist Herb beim Rhythmusspiel zu träge):
  nach einem Xrun erholt sich JUCEs ALSA-Schleife nicht (kein Echtzeit-
  Thread, `stop_threshold = boundary`), Stottern im 2-s-Takt. Am 28.11.
  mehrfach aufgetreten (Kodi-Kanalwechsel, Stereo-Preset mit langen
  Hall-IRs; Auslöser unbelegt). Gegenmittel seit 28.11.: Patch (oben) und
  Energieprofil „Leistung" (`powerprofilesctl set performance`, P720:
  Audio-Thread 35 % → 21 % eines Kerns). **Patch greift** (App-Log,
  ausgelesen 2026-12-19): 9 Neustarts am 28.11., 60 am 07.12., danach keine;
  beide Male war ein Preset-Wechsel der letzte Log-Eintrag davor. Auslöser
  offen. Die Log-Zeilen selbst sind weg (von DspTests verdrängt).
- **JACK-Modus:** Versuch am 28.11. brachte keine JACK-Ports, App blieb
  auf ALSA; was Herb sah, ist ungeklärt. Liegt.
- **Presets nicht installiert:** `top20.py --install` verschiebt Herbs drei
  eigene Presets in der MIDI-Nummerierung; erst nach Herbs Ok.
- **Doppelte Werks-Presets:** sieben alte Hex-Dateien aus 0.0.9 in
  `Presets/Factory/` („Duplicate preset id", harmlos); löschen nach Herbs Ok.
- **Publishable Key** in `.env` im Wurzelverzeichnis (`T3K_PUBLISHABLE_KEY`,
  gitignored, nie committen; wird beim CMake-Configure eingelesen).
- `./script/validate-plugin.sh` läuft nicht: Validatoren (pluginval etc.) fehlen.

## Arbeitsregel: so bauen, als ginge es upstream
- **Sprache:** Code, Kommentare, Commits, PR-Texte Englisch (Ausnahme zur
  globalen Regel; Meta-Commits wie diese Datei deutsch).
- **Kommentarstil** wie `plugin/include/NoiseGate.h`: dicht, das *Warum*.
  Vorbild und bewusste Abweichungen im Kopfkommentar nennen.
- **Formatierung:** `.clang-format` (nicht installiert; 100 Spalten von
  Hand halten), `ui/.prettierrc` + `npm run lint`.
- **Commits:** `type(scope): summary (#issue)`. **Ein Block = ein Thema.**
- **PR-Template:** klein halten; DSP → `./script/test-dsp.sh`, Test im
  selben Commit; UI → `npm run lint && npm run build`; Processor/Editor →
  `./script/validate-plugin.sh`; Zustandsformat nur mit Bump von
  `kStateSchemaVersion`.
- **Upstream-Klima:** keine KI-Regel, werkzeuggestützte PRs werden gemergt;
  Maintainer kürzt Umfang, größere UI-Ideen gehen über seinen Designer.

## Upstream-Stand (geprüft 2026-12-19)
v0.0.14 vom 15.12.: Hallfahnen im eigenen Thread (#310/#321, schloss #246),
schnellere A2-Engine, lückenloser Preset-Wechsel, Preset-ZIP-Sicherung.

## Nächste Schritte
1. Herb spielt 0.0.14 (Puffer 128, Hall-Presets, Preset-Wechsel); danach
   `grep stall ~/.config/TONE3000/TONE3000.log`. Gut: als
   `TONE3000-entstoert` übernehmen, Plugins nachziehen, dann P500.
2. Hält der Patch: Issue-Entwurf (NAM-GUI-Doku) um Patch und Messung
   ergänzen, mit Herbs Ok posten.
3. Presets installieren (`tone3000-presets/top20.py --install`) nach Ok.
4. #141/#142 schließen (gegen die native UI hinfällig); #143 ruhen lassen.
