#pragma once
#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

/**
 * A pedal: one JSFX file (REAPER's text effect format) compiled and run by
 * ysfx, sitting in the chain where a NAM or IR engine sits.
 *
 * JSFX rather than a format of our own: a file declares its own controls
 * (`slider1:0.8<0.1,10,0.01:log>Rate (Hz)`) and is compiled when it loads, so
 * a new pedal is a new text file and not a new build, and the same file runs
 * in REAPER, which has the editor to write it in.
 *
 * What a pedal may not do here: draw (@gfx is not compiled), import other
 * files (a preset embeds exactly one file per model), read MIDI, or declare
 * file-path sliders.
 *
 * Threads: create() and the destructor belong off the audio thread (they
 * compile and free). prepare() wants the engine out of the audio path, or the
 * chain lock held. process() is the audio thread's; setParam / getParam are
 * safe from anywhere.
 */

// One control, as the file declares it. Values are real units throughout
// (a JSFX slider is never normalised); the UI maps them to knob travel.
struct PedalParam {
  int slider = 1;        // the number in "sliderN:"
  juce::String id;       // "slider3": what state files and setBlockParam use
  juce::String label;    // the name without its unit: "Rate"
  juce::String unit;     // from the parenthesis that ends the name: "Hz"
  double min = 0.0, max = 1.0, def = 0.0, step = 0.0;
  // Knob law: 0 linear, 1 logarithmic, 2 power. `modifier` is the value at
  // half travel for 1 (0 = plain log) and the exponent for 2.
  int shape = 0;
  double modifier = 0.0;
  juce::StringArray choices;  // an enumeration's labels, else empty
};

// What a pedal file says about itself beyond its controls. The "//t3k:" line
// is a comment to REAPER: `//t3k: mix=30 color=#3a6ea5`.
struct PedalInfo {
  juce::String name;        // the desc: line
  float defaultMix = 1.0f;  // 0..1, the Mix a fresh block starts at
  juce::String colour;      // "#rrggbb", "" when the file names none
};

class PedalEngine {
public:
  static constexpr int kMaxChannels = 2;
  // "jsfx": the tone format, and the suffix a stored pedal file carries.
  static constexpr const char* kFormat = "jsfx";

  /** Compile a pedal. nullptr with a user-facing `error` when the file is no
      JSFX, needs something this host lacks, or does not compile. */
  static std::unique_ptr<PedalEngine> create(const void* data, size_t size, juce::String& error);
  ~PedalEngine();

  /** Is this text a JSFX at all? Cheap (no compile): a desc: line and at
      least one code section. REAPER's own files carry no extension, so the
      file name cannot answer this. */
  static bool looksLikeJsfx(const juce::String& text);
  /** The file's self-description, without compiling it (for lists). */
  static PedalInfo readInfo(const juce::String& text);
  static int countControls(const juce::String& text);

  const PedalInfo& info() const { return pedalInfo; }
  const std::vector<PedalParam>& params() const { return table; }
  /** Index of `id` in params(), or -1. */
  int paramIndex(const juce::String& id) const;

  /** Set the rate, run @init, and run silence through the code so that what
      it allocates lazily or computes on its first block is done here. */
  void prepare(double sampleRate, int maxBlockSize);

  /** Clamps to the control's range; takes effect at the next block. */
  void setParam(int index, double value);
  double getParam(int index) const;
  void resetParamsToDefault();

  /** The block is being skipped (bypassed). The next process() starts from a
      fresh @init, so a delay or reverb never replays the tail it held. */
  void markIdle() { idle = true; }

  /** Audio thread, in place. One channel in: both of the pedal's inputs get
      it and its left output is kept. `dualMono` keeps the two channels
      apart, each a mono chain of its own. False when the code produced
      something that is not a number; the buffer is then garbage. */
  bool process(float* const* channels, int numChannels, int numSamples, bool dualMono);

private:
  struct Effect;  // one compiled ysfx instance
  PedalEngine() = default;
  void applyParams(Effect& effect, bool force);
  bool run(Effect& effect, float* left, float* right, int numSamples);

  PedalInfo pedalInfo;
  std::vector<PedalParam> table;
  std::unique_ptr<std::atomic<double>[]> values;

  // The second instance only runs in dual mono, where it is the right
  // channel's own copy of the pedal.
  std::array<std::unique_ptr<Effect>, kMaxChannels> effects;
  bool rightActive = false;  // the second instance ran in the last block
  bool idle = false;         // audio thread only
  std::vector<float> scratch;
  int preparedBlock = 0;
};
