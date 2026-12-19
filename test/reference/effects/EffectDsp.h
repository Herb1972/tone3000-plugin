#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>

/**
 * The two building blocks every modulation and delay effect is made of. A
 * survey of ~60 pedal-style effects (Reaper's JSFX, Guitarix, Calf, TAP,
 * Dragonfly, ...) came down to these plus a filter or two: a delay line
 * with a fractional read, and an LFO. Kept header-only and allocation-free
 * on the audio path; prepare() is the only place that allocates.
 */
namespace effectdsp {

/**
 * Sine LFO as a wrapped phase accumulator. Two readers share one phase
 * (left, and right at a fixed offset) so a stereo pair stays locked. The
 * phase wraps every cycle: a free-running double accumulator loses precision
 * after minutes of playing (Reaper's sstillwell/chorus goes static for
 * exactly that reason).
 */
class Lfo {
public:
  void prepare(double sampleRate) {
    invSampleRate = 1.0 / static_cast<double>(sampleRate);
    reset();
  }
  void reset() { phase = 0.0f; }

  /** Per-sample: -1..1 for the left reader; `offsetRadians` for the right. */
  double next(double rateHz, double offsetRadians, double& right) {
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double left = std::sin(phase);
    right = std::sin(phase + offsetRadians);
    phase += twoPi * rateHz * invSampleRate;
    if (phase >= twoPi)
      phase -= twoPi;
    return left;
  }

private:
  double invSampleRate = 1.0 / 48000.0;
  double phase = 0.0;
};

/**
 * Mono delay line with a 4-point (Catmull-Rom) interpolated read. Cubic,
 * not linear: a modulated read at linear interpolation adds a soft
 * lowpass that wobbles with the LFO (audible as dullness on a chorus),
 * which is why Stillwell's flangebaby, the best of the JSFX flangers,
 * interpolates cubically. Fixed delays (the plain delay, reverb) pay a few
 * multiplies for nothing, which is cheaper than two code paths.
 *
 * Write first, then read `delaySamples` behind the write position (>= 1 so
 * the read never lands on the sample just written). Capacity is fixed by
 * prepare(); a requested delay beyond it clamps.
 */
class DelayLine {
public:
  void prepare(double sampleRate, double maxDelaySeconds) {
    // +4 for the interpolation window, +1 so the maximum delay is readable.
    capacity = static_cast<int>(std::ceil(maxDelaySeconds * sampleRate)) + 5;
    buffer.assign(static_cast<size_t>(capacity), 0.0);
    writePos = 0;
  }
  void reset() {
    std::fill(buffer.begin(), buffer.end(), 0.0);
    writePos = 0;
  }
  double maxDelaySamples() const { return static_cast<double>(capacity - 5); }

  void write(double x) {
    buffer[static_cast<size_t>(writePos)] = x;
    if (++writePos >= capacity)
      writePos = 0;
  }

  /** Read `delaySamples` (fractional, >= 1) behind the last write. */
  double read(double delaySamples) const {
    const double d = juce::jlimit(1.0, maxDelaySamples(), delaySamples);
    const int whole = static_cast<int>(d);
    const double frac = d - static_cast<double>(whole);
    // y1 is the sample `whole` behind the write head; y0 one newer, y2/y3 older.
    const double y0 = at(whole - 1);
    const double y1 = at(whole);
    const double y2 = at(whole + 1);
    const double y3 = at(whole + 2);
    const double c1 = 0.5 * (y2 - y0);
    const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + y1;
  }

  /** Integer read, for fixed taps (reverb combs) where interpolation is
      pure cost. */
  double readInt(int delaySamples) const {
    return at(juce::jlimit(1, capacity - 1, delaySamples));
  }

private:
  double at(int samplesBehindWrite) const {
    // writePos already points one past the last write.
    int index = writePos - samplesBehindWrite - 1;
    while (index < 0)
      index += capacity;
    return buffer[static_cast<size_t>(index)];
  }

  std::vector<double> buffer;
  int capacity = 8;
  int writePos = 0;
};

/** One-pole lowpass, the tone control inside a feedback loop. */
class OnePoleLowpass {
public:
  void prepare(double sampleRate) {
    invSampleRate = 1.0 / static_cast<double>(sampleRate);
    reset();
  }
  void reset() { state = 0.0f; }
  void setCutoff(double hz) {
    coeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * hz * invSampleRate);
  }
  double process(double x) {
    state += coeff * (x - state);
    return state;
  }

private:
  double invSampleRate = 1.0 / 48000.0;
  double coeff = 1.0;
  double state = 0.0;
};

inline double msToSamples(double ms, double sampleRate) {
  return ms * 0.001 * static_cast<double>(sampleRate);
}

}  // namespace effectdsp
