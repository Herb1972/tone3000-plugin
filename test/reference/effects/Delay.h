#pragma once
#include "EffectBlock.h"
#include "EffectDsp.h"
#include <array>

/**
 * Delay: repeats with feedback and a tone control in the loop.
 *
 * The plan is Reaper's delay/delay and delay_tone (Cockos, LGPL), the
 * cleanest of the surveyed delays: one ring buffer, feedback written back
 * with the input, a filter *inside* the loop so every repeat gets darker
 * (delay_tone's peak filters are replaced by a one-pole lowpass, which is
 * what a tape or bucket-brigade echo actually does). Written fresh on the
 * shared DelayLine; the JSFX has no interpolation and resamples its buffer
 * on a time change, where here the read position glides (50 ms ramp) so a
 * time knob move pitch-bends the tail like a tape machine instead of
 * clicking.
 *
 * Controls: Time (log, 10 ms-2 s), Feedback 0-95 % (capped below unity so
 * the loop can never run away; the Cockos delays allow +6 dB and rely on a
 * hard clamp), Tone as the loop lowpass cutoff.
 *
 * Unlike the modulation effects this block outputs *only* the repeats:
 * the chain's Mix knob is the delay's dry/wet, so the effect declares a
 * default mix of 35 % and a fresh block sounds like an echo, not a wall of
 * repeats. No tempo sync: the standalone has no host tempo, and a BPM knob
 * plus note value wants the stepped control the generic UI lacks.
 */
class Delay final : public EffectProcessor {
public:
  enum Param { Time, Feedback, Tone };

  EffectKind kind() const override { return EffectKind::Delay; }
  const char* displayName() const override { return "Delay"; }
  float defaultMix() const override { return 0.35f; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"time", "Time", 10.0f, 2000.0f, 350.0f, "ms", EffectParamScale::Log},
        {"feedback", "Feedback", 0.0f, 95.0f, 35.0f, "%", EffectParamScale::Linear},
        {"tone", "Tone", 500.0f, 12000.0f, 4000.0f, "Hz", EffectParamScale::Log},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    for (auto& channel : channels) {
      channel.line.prepare(sampleRate, kMaxDelaySeconds);
      channel.lowpass.prepare(sampleRate);
    }
    timeSmoother.reset(sampleRate, kTimeRampSeconds);
    reset();
  }

  void reset() override {
    for (auto& channel : channels) {
      channel.line.reset();
      channel.lowpass.reset();
    }
    timeSmoother.setCurrentAndTargetValue(effectdsp::msToSamples(getParam(Time), sampleRate));
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    timeSmoother.setTargetValue(effectdsp::msToSamples(getParam(Time), sampleRate));
    const double feedback = getParam(Feedback) * 0.01;
    for (auto& channel : channels)
      channel.lowpass.setCutoff(getParam(Tone));

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      const double delaySamples = timeSmoother.getNextValue();
      left[i] = repeat(channels[0], left[i], delaySamples, feedback);
      if (right != nullptr)
        right[i] = repeat(channels[1], right[i], delaySamples, feedback);
    }
  }

private:
  static constexpr double kMaxDelaySeconds = 2.0;
  static constexpr double kTimeRampSeconds = 0.05;

  struct Channel {
    effectdsp::DelayLine line;
    effectdsp::OnePoleLowpass lowpass;
  };

  static double repeat(Channel& c, double x, double delaySamples, double feedback) {
    const double tail = c.lowpass.process(c.line.read(delaySamples));
    c.line.write(x + feedback * tail);
    return tail;
  }

  double sampleRate = 48000.0;
  juce::LinearSmoothedValue<double> timeSmoother;
  std::array<Channel, kMaxChannels> channels;
};
