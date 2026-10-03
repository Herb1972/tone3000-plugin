# tone3000-plugin — Arbeitsklon (Fremdprojekt)

Status: aktiv · Stand: 2026-10-03 · offizielle v0.0.11 gebaut und installiert
(native JUCE-UI, Webview entfernt); Effektblöcke hängen noch an 0.0.9,
#141/#142 ohne Reaktion, PR-Angebot in #143 unbeantwortet

**Kein eigenes Projekt**, sondern ein Klon von
`github.com/tone-3000/tone3000-plugin` (MIT), Remote `upstream`. Fork
`github.com/Herb1972/tone3000-plugin` als Remote `fork` (nur PR-Branches,
gh-Login Herb1972). Idee: eigene Effekt-Blöcke in der TONE3000-Kette, weil
Modulation/Delay/Hall als NAM-Capture prinzipiell unmöglich sind.

Doku liegt in NAM-GUI: `docs/tone3000-effekte-konzept.md` (Recherche),
`docs/effekte-inventar.md` (60 Effekte, Regler, Lizenzen),
`docs/tone3000-upstream-entwuerfe.md` (eingereichte PR-/Issue-Texte).

## Branches
- `v0.0.11-build` — **ausgecheckt, installiert** (2026-10-03 21:21): reine
  v0.0.11 + CLAUDE.md. 238/238 DSP-Tests. Upstream hat die UI nach
  `plugin/ui/` (JUCE/C++) umgezogen, `ui/` (React) und `plugin/webview/`
  gibt es nicht mehr (lokal nur noch als ungetrackte Reste). Folge:
  `effect-blocks` und die PRs #141/#142 bauen auf der alten Webview-UI auf
  und müssten portiert werden — **noch nicht geprüft, wie viel.** Backup
  des Effektblock-Builds samt Presets/Einstellungen:
  `~/tone3000-backup-0.0.9-effect-blocks-2026-10-03/`.
- `effect-blocks` — **Arbeit (Stand 0.0.9, nicht mehr installiert).** v0.0.9 + Effektblock-Vertrag
  (`plugin/include/EffectBlock.h`: Parametertabelle, aus der Bridge,
  Persistenz und UI alles ableiten) + sechs Effekte (Tremolo, Phaser,
  Flanger, Chorus, Delay, Reverb; Baukasten `EffectDsp.h`). 167/167
  DSP-Tests, UI lint/tsc/prettier/build grün. Zustandsformat Schema 2 (offizielles 0.0.9 verwirft solche
  Zustände, nichts kaputt). Bleibt lokal, bis Upstream reagiert.
- `fit-chain-tiles` → **PR #141**, `fit-gear-filter-row` → **PR #142**
  (je ein Commit auf `upstream/main`); Effekt-Vorschlag → **Issue #143**.
  Screenshots auf Fork-Branch `pr-assets`. Reaktionen:
  `gh pr view 141 --repo tone-3000/tone3000-plugin --comments`.
  **#143 (2026-09-19):** Thread driftet zu WASM-Modulen, Katalog-Kategorie
  und Grey-Box-Format (Maintainer woodybury). Herbs Antwort: alles setzt
  auf Tabellen-Vertrag + DSP-Bausteinen auf; Angebot „Vertrag + Tremolo"
  als PR — **nur stellen, wenn der Maintainer es wünscht.** Verlauf und
  Wortlaut: NAM-GUI `docs/tone3000-upstream-entwuerfe.md`.
- `v0.0.9-build` — reine 0.0.9 + CLAUDE.md (Rückweg). Backup der 0.0.8:
  `~/tone3000-backup-0.0.8-2026-09-15/`. `effekt-bloecke` — alt, v0.0.8.

## Quickstart Build (Linux, v0.0.11, getestet 2026-10-03)
```sh
git submodule update --init --recursive
cmake -B release-build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/linux-toolchain.cmake      # holt JUCE nach libs/
cmake --build release-build -j8                           # ~7 min
./release-build/test/DspTests_artefacts/Release/DspTests  # ~65 s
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
- **Publishable Key** steht seit v0.0.11 in `.env` im Wurzelverzeichnis
  (`T3K_PUBLISHABLE_KEY`, gitignored, nie committen; wird beim
  CMake-Configure eingelesen). `ui/.env` (`VITE_…`) gilt nur für 0.0.9.
- **Doppelte Werks-Presets:** In `Presets/Factory/` liegen noch sieben alte
  Dateien mit Hex-Namen aus 0.0.9; das Log meldet „Duplicate preset id".
  Harmlos; löschen nur nach Herbs Ok (im Backup enthalten).
- Der WebKit/NVIDIA-Blocker ist mit der nativen UI hinfällig.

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

## Effektblöcke: Bedienung und offene Punkte
- Plus-Kachel → Rechtsklick → „Add <Effekt>". Neuer Effekt = Klasse nach
  `Tremolo.h` + Eintrag in `EffectBlock.cpp`; kein UI-Code.
- Delay/Reverb geben nur den Nachhall aus, starten bei 35 %/30 % Mix
  (`defaultMix()`); Wiedereinschalten setzt Effekte zurück (`requestReset`).
- Vorgemerkt (Herbs Idee): Effekte als eigene Pille im Tone-Browser statt
  nur Rechtsklick; nicht im ersten PR, erst nach Antwort im Thread
  einbringen (Begründung + Satz: NAM-GUI-Entwürfe-Doku).
- Offen: EQ-Editor auf der Effektkarte; Auswahlregler (Wellenform,
  Tempo-Sync) fehlen dem generischen UI; Regler-Bereiche nach Gehör.

## Nächste Schritte
1. Herb probiert v0.0.11 aus (Pitch Shift, native Suche, Dual Mono, Gate).
2. Prüfen, was die native UI für `effect-blocks` bedeutet: DSP-Vertrag
   (`EffectBlock.h`) auf v0.0.11 rebasen, generische Regler-Karte in
   `plugin/ui/` neu bauen; erst nach Rückfrage bei Herb anfangen.
3. #143 beobachten (2026-10-03: vicaub schlägt VST/AU-Hosting vor, #208;
   woodybury verlinkte am 21.09. DaisySP). PR nur stellen, wenn der
   Maintainer es wünscht. #141/#142: prüfen, ob sie gegen die native UI
   noch sinnvoll sind, sonst schließen.
