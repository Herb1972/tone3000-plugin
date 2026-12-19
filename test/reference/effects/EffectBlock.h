#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

/**
 * Built-in effect blocks: the one contract every effect (tremolo, phaser,
 * ...) implements, so the chain, the persistence layer and the web UI never
 * grow per-effect code.
 *
 * Why a third block type at all: a NAM capture learns a time-invariant
 * transfer function, so modulation (tremolo, phaser, chorus), delay and
 * reverb cannot exist as captures; the catalog will never grow them. An
 * effect block is a small DSP class that slots into the chain exactly like a
 * NAM/IR block and inherits everything the chain already does per block:
 * In/Out gain, dry/wet mix, the 6-band EQ, meters, the click-free wet fade
 * on power toggles and add/remove, undo, presets. That is why an effect
 * declares only its *own* controls below and never a level, mix or bypass.
 *
 * The contract is the parameter table. An effect declares its user controls
 * once (EffectParamSpec: id, label, range, default, unit, scale) and
 * everything else is derived from that table:
 *  - setBlockParam accepts any id in the table (no per-effect branch),
 *  - state/preset/undo trees store the table's ids (serializeBlockSettings),
 *  - getChainState ships the table with the block, so the UI builds the
 *    knobs generically (the JSFX `slider` idea: the effect describes its
 *    controls, the host draws them).
 * Adding an effect is therefore one DSP class plus its table; no UI work.
 *
 * Values travel in real units (Hz, %, degrees), not normalized: a stored
 * preset stays readable, and widening a range later (say, a faster rate
 * ceiling) never re-maps what users saved. The UI converts to/from its
 * normalized knob position with the same min/max/scale.
 *
 * Threading: setParam from the message thread (chain lock held), the audio
 * thread reads through relaxed atomics; a float store is a single word, so
 * a knob drag is never torn. prepare()/reset() from prepareToPlay or the
 * block's creation, process() from the audio thread; process() allocates
 * nothing. Effects run in the chain domain (kChainBaseSampleRate x
 * oversampling, see ChainDomain.h), exactly like BlockEq: LFO increments
 * are computed from the rate handed to prepare(), never the host rate.
 */

enum class EffectKind { Tremolo, Phaser, Flanger, Chorus, Delay, Reverb };

// How the UI maps its knob travel onto [min, max]: Linear for percentages
// and degrees, Log for rates and frequencies (a 0.1..14 Hz tremolo is
// useless with the bottom half of the knob spanning 0.1..7 Hz).
enum class EffectParamScale { Linear, Log };

struct EffectParamSpec {
  const char* id;     // stable key: state trees, setBlockParam, MIDI later
  const char* label;  // knob caption (short: the knob slot is 14px text)
  float min;
  float max;
  float def;
  const char* unit;  // readout suffix ("Hz", "%", "°"); "" for none
  EffectParamScale scale;
};

class EffectProcessor {
public:
  // Room for the biggest effect planned (a delay with time, feedback, tone,
  // sync, modulation rate/depth still fits). A fixed array keeps the
  // per-parameter atomics in the object, no allocation, no indirection on
  // the audio thread.
  static constexpr int kMaxParams = 8;
  static constexpr int kMaxChannels = 2;

  virtual ~EffectProcessor() = default;

  virtual EffectKind kind() const = 0;
  // Tile / detail-card title. English, like every other string the UI
  // renders from native (tone titles are English/untranslated too).
  virtual const char* displayName() const = 0;
  virtual const std::vector<EffectParamSpec>& specs() const = 0;
  // The chain's Mix a fresh block of this effect starts at. Modulation
  // effects output their own dry+wet sum and want 100 %; delay and reverb
  // output only the tail, so their Mix *is* the send level and 100 % would
  // drown the guitar. Declared here, like an IR's long/short default mix.
  virtual float defaultMix() const { return 1.0f; }

  virtual void prepare(double sampleRate, int maxBlockSize) = 0;
  // Clears modulation/delay state without touching the parameters. Called
  // from prepare(); effects with memory (delays) will also want it on the
  // disabled -> enabled transition so a stale tail never plays first.
  virtual void reset() = 0;
  /** Audio thread. Processes the first `numChannels` (<= kMaxChannels) of
      `buffer` in place; `numSamples` may be shorter than the buffer. */
  virtual void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) = 0;

  /** Audio thread entry the chain calls: honours a pending reset first. */
  void run(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) {
    if (resetRequested.exchange(false, std::memory_order_acquire))
      reset();
    process(buffer, numChannels, numSamples);
  }

  /** Any thread. Asks the audio thread to reset() before its next block:
      the chain calls this on the disabled -> enabled transition so a delay
      or reverb re-enters silent instead of replaying the tail it held while
      bypassed. Deferred to the audio thread because reset() touches the
      same state process() reads. */
  void requestReset() { resetRequested.store(true, std::memory_order_release); }

  /** Index of `id` in specs(), or -1. Linear scan: tables are a handful of
      entries and this only runs on knob moves / restores. */
  int paramIndex(const juce::String& id) const {
    const auto& table = specs();
    for (size_t i = 0; i < table.size(); ++i)
      if (id == table[i].id)
        return static_cast<int>(i);
    return -1;
  }

  /** Message thread. Clamps to the spec's range; false for an unknown id so
      setBlockParam can reject it before recording history. */
  bool setParam(const juce::String& id, float value) {
    const int index = paramIndex(id);
    if (index < 0)
      return false;
    setParam(index, value);
    return true;
  }

  void setParam(int index, float value) {
    const auto& spec = specs()[static_cast<size_t>(index)];
    values[static_cast<size_t>(index)].store(juce::jlimit(spec.min, spec.max, value),
                                             std::memory_order_relaxed);
  }

  /** Any thread. Real units, already clamped. */
  float getParam(int index) const {
    return values[static_cast<size_t>(index)].load(std::memory_order_relaxed);
  }

  /** Message thread. Every parameter back to its spec default; the factory
      runs this right after construction (a derived constructor can't: the
      table is virtual). */
  void resetParamsToDefault() {
    const auto& table = specs();
    for (size_t i = 0; i < table.size(); ++i)
      values[i].store(table[i].def, std::memory_order_relaxed);
  }

private:
  std::array<std::atomic<float>, kMaxParams> values{};
  std::atomic<bool> resetRequested{false};
};

// Stable ids for state trees and the bridge. Never rename: presets and DAW
// projects store them (see kStateSchemaVersion in ProcessorState.cpp).
inline juce::String effectKindToString(EffectKind kind) {
  switch (kind) {
    case EffectKind::Phaser: return "phaser";
    case EffectKind::Flanger: return "flanger";
    case EffectKind::Chorus: return "chorus";
    case EffectKind::Delay: return "delay";
    case EffectKind::Reverb: return "reverb";
    case EffectKind::Tremolo: break;
  }
  return "tremolo";
}

inline bool effectKindFromString(const juce::String& s, EffectKind& out) {
  for (const EffectKind kind : {EffectKind::Tremolo, EffectKind::Phaser, EffectKind::Flanger,
                                EffectKind::Chorus, EffectKind::Delay, EffectKind::Reverb}) {
    if (s == effectKindToString(kind)) {
      out = kind;
      return true;
    }
  }
  return false;
}

// Every kind, in the order the add menu lists them (signal-flow habit:
// modulation first, time-based last).
inline const std::vector<EffectKind>& allEffectKinds() {
  static const std::vector<EffectKind> kinds{EffectKind::Tremolo, EffectKind::Phaser,
                                             EffectKind::Flanger, EffectKind::Chorus,
                                             EffectKind::Delay,   EffectKind::Reverb};
  return kinds;
}

// The one place that knows every concrete effect (EffectBlock.cpp). Returns
// the effect with its parameters at their defaults; nullptr never (every
// EffectKind is constructible), but callers still check because the
// string -> kind step before it can fail.
std::unique_ptr<EffectProcessor> makeEffectProcessor(EffectKind kind);

// [{ kind, name }] for the UI's add menu; derived from the same factory so
// the menu can never list an effect the factory can't build.
juce::var effectCatalog();

// The parameter table plus live values as the UI sees it:
// [{ id, label, min, max, default, unit, scale, value }].
juce::var effectParamsToVar(const EffectProcessor& effect);
