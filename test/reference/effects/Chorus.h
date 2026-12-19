#pragma once
#include "EffectBlock.h"
#include "EffectDsp.h"
#include <array>

/**
 * Chorus: a longer modulated delay (a detuned copy) summed with the input.
 * Structurally the flanger's sibling (same DelayLine + Lfo), with the
 * delay in the 5-30 ms range where the ear hears a second voice instead of
 * a comb, and no feedback, which a chorus never uses.
 *
 * Parameter ranges follow Calf Multi Chorus and the survey's consensus
 * (delay 5-30 ms, depth in ms, rate 0.1-10 Hz). The stereo treatment is the
 * usual one: one LFO, the right channel read at a phase offset (Spread,
 * 90° default), so a mono guitar becomes two voices that drift against
 * each other. One voice per channel; more voices would want the stepped
 * control the generic UI lacks, and two drifting voices already cover the
 * pedal sound. Rewritten rather than ported: Reaper's guitar/chorus is
 * mono-only with no depth control, and the Stillwell variants carry an
 * LFO that decays to static (see the inventory notes).
 *
 * Output is input plus delayed, halved; the chain's Mix at 100 % is the
 * full chorus, and pulling it down thins the doubled voice.
 */
class Chorus final : public EffectProcessor {
public:
  enum Param { Rate, Depth, Delay, Spread };

  EffectKind kind() const override { return EffectKind::Chorus; }
  const char* displayName() const override { return "Chorus"; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"rate", "Rate", 0.1f, 10.0f, 0.8f, "Hz", EffectParamScale::Log},
        {"depth", "Depth", 0.0f, 10.0f, 3.0f, "ms", EffectParamScale::Linear},
        {"delay", "Delay", 5.0f, 30.0f, 15.0f, "ms", EffectParamScale::Linear},
        {"spread", "Spread", 0.0f, 180.0f, 90.0f, "°", EffectParamScale::Linear},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    lfo.prepare(sampleRate);
    for (auto& line : lines)
      line.prepare(sampleRate, kMaxDelaySeconds);
    reset();
  }

  void reset() override {
    lfo.reset();
    for (auto& line : lines)
      line.reset();
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    const double rate = getParam(Rate);
    const double depthMs = getParam(Depth);
    const double centreMs = getParam(Delay);
    const double spread = getParam(Spread) * juce::MathConstants<double>::pi / 180.0;

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      double lfoRight = 0.0;
      const double lfoLeft = lfo.next(rate, spread, lfoRight);
      left[i] = voice(lines[0], left[i], centreMs + depthMs * lfoLeft);
      if (right != nullptr)
        right[i] = voice(lines[1], right[i], centreMs + depthMs * lfoRight);
    }
  }

private:
  static constexpr double kMaxDelaySeconds = 0.045;  // 30 ms centre + 10 ms sweep + margin

  double voice(effectdsp::DelayLine& line, double x, double delayMs) const {
    line.write(x);
    return 0.5 * (x + line.read(effectdsp::msToSamples(delayMs, sampleRate)));
  }

  double sampleRate = 48000.0;
  effectdsp::Lfo lfo;
  std::array<effectdsp::DelayLine, kMaxChannels> lines;
};
