#pragma once
#include "EffectBlock.h"
#include "EffectDsp.h"
#include <array>

/**
 * Flanger: a short modulated delay summed with the input (a sweeping comb
 * filter), with bipolar feedback for the metallic resonance.
 *
 * Modelled on Thomas Scott Stillwell's flangebaby (Reaper JSFX, BSD-style
 * licence), the one flanger in the surveyed sources that gets the details
 * right: cubic interpolation on the modulated read, a real Depth control
 * (the Cockos flanger sweeps its whole buffer), and feedback that can go
 * negative. Written fresh on the shared DelayLine/Lfo rather than ported:
 * flangebaby keeps a wrap bug at the buffer's edge and treats its channel
 * offset as ms for one waveform and radians for the other.
 *
 * Controls: Rate (log), Depth as a share of the centre delay (the read
 * sweeps Delay ± Depth·(Delay − 0.1 ms), never below 0.1 ms so the comb
 * teeth stay in band), Delay as the centre in ms (short = jet, long = drifts
 * toward chorus), Feedback bipolar, Spread as the right channel's LFO
 * offset. The block outputs input plus delayed, halved, so the chain's Mix
 * knob at 100 % is the full flange (see Phaser.h for the reasoning).
 */
class Flanger final : public EffectProcessor {
public:
  enum Param { Rate, Depth, Delay, Feedback, Spread };

  EffectKind kind() const override { return EffectKind::Flanger; }
  const char* displayName() const override { return "Flanger"; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"rate", "Rate", 0.05f, 10.0f, 0.3f, "Hz", EffectParamScale::Log},
        {"depth", "Depth", 0.0f, 100.0f, 50.0f, "%", EffectParamScale::Linear},
        {"delay", "Delay", 0.1f, 10.0f, 1.5f, "ms", EffectParamScale::Log},
        {"feedback", "Feedback", -95.0f, 95.0f, 25.0f, "%", EffectParamScale::Linear},
        {"spread", "Spread", 0.0f, 180.0f, 0.0f, "°", EffectParamScale::Linear},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    lfo.prepare(sampleRate);
    for (auto& channel : channels)
      channel.line.prepare(sampleRate, kMaxDelaySeconds);
    reset();
  }

  void reset() override {
    lfo.reset();
    for (auto& channel : channels) {
      channel.line.reset();
      channel.lastOut = 0.0;
    }
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    const double rate = getParam(Rate);
    const double centreMs = getParam(Delay);
    const double depthMs = getParam(Depth) * 0.01 * (centreMs - kMinDelayMs);
    const double feedback = getParam(Feedback) * 0.01;
    const double spread = getParam(Spread) * juce::MathConstants<double>::pi / 180.0;

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      double lfoRight = 0.0;
      const double lfoLeft = lfo.next(rate, spread, lfoRight);
      left[i] = processChannel(channels[0], left[i], centreMs + depthMs * lfoLeft, feedback);
      if (right != nullptr)
        right[i] = processChannel(channels[1], right[i], centreMs + depthMs * lfoRight, feedback);
    }
  }

private:
  static constexpr double kMinDelayMs = 0.1;
  static constexpr double kMaxDelaySeconds = 0.012;  // 10 ms centre + sweep headroom

  struct Channel {
    effectdsp::DelayLine line;
    double lastOut = 0.0;
  };

  double processChannel(Channel& c, double x, double delayMs, double feedback) const {
    const double delayed = c.line.read(effectdsp::msToSamples(delayMs, sampleRate));
    c.line.write(x + feedback * delayed);
    c.lastOut = delayed;
    return 0.5 * (x + delayed);
  }

  double sampleRate = 48000.0;
  effectdsp::Lfo lfo;
  std::array<Channel, kMaxChannels> channels;
};
