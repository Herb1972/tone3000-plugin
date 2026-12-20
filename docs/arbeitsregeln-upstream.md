# Arbeitsregeln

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
