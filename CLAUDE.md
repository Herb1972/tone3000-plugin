# tone3000-plugin — Arbeitsklon (Fremdprojekt)

Status: aktiv · Stand: 2026-11-28 · v0.0.12 installiert, live nur mit Puffer 256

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

- `v0.0.12-stall-recover` — **ausgecheckt, Testversion** (2026-11-28):
  v0.0.12-build + lokaler JUCE-Patch `T3K_ALSA_STALL_RECOVER` (hängenden
  ALSA-Duplex-Stream nach 500 ms neu aufsetzen statt stottern, Puffer
  bleibt 128). Build in `recover-build/`, 244/244 Tests. Liegt **neben**
  der Installation: `~/.local/bin/TONE3000-entstoert`, Starter „TONE3000
  (entstört)". Erholungen stehen als `[ALSA] stream stalled` im App-Log.
  **Herb startet seit 2026-11-28 diese Version aus der Leiste.** Bei jedem
  Update: Patch auf die neue Version mitnehmen (Commit `931af3d`), wieder
  nach `~/.local/bin/TONE3000-entstoert` installieren, Starter
  `tone3000-entstoert.desktop` erhalten. Beleg, dass die Erholung bei
  einem echten Hänger greift, fehlt noch (0 Logzeilen am 28.11.).

## Quickstart Build (Linux, v0.0.12, getestet 2026-11-08)
```sh
git submodule update --init --recursive
cmake -B release-build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/linux-toolchain.cmake      # holt JUCE nach libs/
cmake --build release-build -j8                           # ~5 min
./release-build/test/DspTests_artefacts/Release/DspTests  # ~75 s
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
- **Puffer 256 nötig** (ca. 11 ms statt 6 ms): Bei 128 hängt der Eingang
  nach einem Xrun, weil JUCEs ALSA-Thread unter Linux ohne Echtzeit läuft,
  die DSP-Worker SCHED_RR 99 > Limit 95 anfordern und die Xrun-Erholung nie
  anläuft. Governor `powersave` verstärkt es vermutlich.
- **Hänger 2026-11-28 (P720):** App lief mit **Puffer 128** (in
  `TONE3000.settings` gespeichert, alle letzten `prepareToPlay` = 128), also
  der Blocker oben. Erst fiel es beim Kodi-Kanalwechsel auf (Kodi öffnet
  seine Senke neu), dann ohne Kodi-Ereignis mit Stereo-Preset und langen
  Hall-IRs (5,8 s / 7,6 s; vgl. #246). `xruns.csv` blieb leer: der Wächter
  sieht diese Xruns nicht. Kodi als Auslöser unbelegt.
- **Presets nicht installiert:** `top20.py --install` verschiebt Herbs drei
  eigene Presets in der MIDI-Nummerierung; erst nach Herbs Ok.
- **Doppelte Werks-Presets:** sieben alte Hex-Dateien aus 0.0.9 in
  `Presets/Factory/` („Duplicate preset id", harmlos); löschen nach Herbs Ok.
- **Publishable Key** in `.env` im Wurzelverzeichnis (`T3K_PUBLISHABLE_KEY`,
  gitignored, nie committen; wird beim CMake-Configure eingelesen).
- `./script/validate-plugin.sh` läuft nicht: Validatoren (pluginval etc.)
  fehlen (sucht PATH oder `build/tools/`); installieren oder auf
  `release-build/` umstellen.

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

## Upstream-Stand (geprüft 2026-11-28)
Kein Release nach v0.0.12; `upstream/main` 53 Commits weiter (iOS, Konto-Menü,
Tuner-Mute, kleine Fixes), nichts am Puffer-Blocker. Entscheidung Herb: bei
v0.0.12 bleiben, auf v0.0.13 warten, keinen Zwischenstand einspielen.
Beobachten: Issue #246 (Xruns unter 256 mit Reverb), PR #310 (offen).

## Nächste Schritte
1. Governor-Test: Puffer 128 mit `performance` statt `powersave`.
2. JACK-Modus testen (`tone3000-watch --jack`, Standalone über `pw-jack`).
3. Danach Issue aus der NAM-GUI-Entwürfe-Doku posten (englisch).
4. Presets installieren (`tone3000-presets/top20.py --install`) nach Ok.
5. #141/#142 schließen (gegen die native UI hinfällig); #143 ruhen lassen.
