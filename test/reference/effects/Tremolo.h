#pragma once
#include "EffectBlock.h"
#include <cmath>

/**
 * Tremolo: amplitude modulation by a low-frequency oscillator.
 *
 * The first effect block, chosen because the DSP is nearly nothing and every
 * other part of the effect-block contract (parameter table, chain slot,
 * persistence, generic knobs) gets exercised without a buffer or a filter
 * in the way. The structure is the classic one (Reaper's guitar/tremolo,
 * GxTremolo, TAP Tremolo all agree): gain = 1 - depth * (1 - cos φ) / 2,
 * so the gain swings between 1 - depth and 1 and the LFO *starts* at unity
 * (cos 0 = 1). That start phase matters: a freshly added or re-enabled block
 * opens at full level instead of in a dip, so together with the chain's wet
 * fade nothing is heard but the effect.
 *
 * Controls (see the table): Rate in Hz on a log scale (the useful range is
 * 0.1..14 Hz and musically it is octaves, not Hz, that feel evenly spaced),
 * Depth in percent, and Spread as the right channel's LFO phase offset in
 * degrees. Spread only does anything when the block sees two channels
 * (after a stereo IR, or in stereo mode); 180° gives the ping-pong panner
 * tremolo, 0° the mono amp tremolo. No waveform switch: sine covers the
 * amp-style sound this is for, and an enumeration would need a picker the
 * generic knob UI does not draw yet.
 *
 * Depth is smoothed (20 ms one-pole ramp via LinearSmoothedValue) because a
 * depth jump lands as a gain step; rate is read directly since changing the
 * phase increment never discontinues the waveform. The phase wraps every
 * cycle: a free-running accumulator loses double precision after minutes
 * (Reaper's sstillwell/chorus goes static for exactly that reason).
 *
 * A std::cos per sample per channel is a few nanoseconds; at guitar block
 * sizes a recursive oscillator would save nothing worth its drift handling.
 * No lookahead, no buffer: zero added latency.
 */
class Tremolo final : public EffectProcessor {
public:
  enum Param { Rate, Depth, Spread };

  EffectKind kind() const override { return EffectKind::Tremolo; }
  const char* displayName() const override { return "Tremolo"; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"rate", "Rate", 0.1f, 14.0f, 4.0f, "Hz", EffectParamScale::Log},
        {"depth", "Depth", 0.0f, 100.0f, 50.0f, "%", EffectParamScale::Linear},
        {"spread", "Spread", 0.0f, 180.0f, 0.0f, "°", EffectParamScale::Linear},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    depthSmoother.reset(sampleRate, kDepthRampSeconds);
    reset();
  }

  void reset() override {
    phase = 0.0;
    depthSmoother.setCurrentAndTargetValue(getParam(Depth) * 0.01);
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double increment = twoPi * getParam(Rate) / static_cast<double>(sampleRate);
    const double spreadRadians = getParam(Spread) * juce::MathConstants<double>::pi / 180.0;
    depthSmoother.setTargetValue(getParam(Depth) * 0.01);

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      const double depth = depthSmoother.getNextValue();
      left[i] *= 1.0 - depth * 0.5 * (1.0 - std::cos(phase));
      if (right != nullptr)
        right[i] *= 1.0 - depth * 0.5 * (1.0 - std::cos(phase + spreadRadians));
      phase += increment;
      if (phase >= twoPi)
        phase -= twoPi;
    }
  }

private:
  static constexpr double kDepthRampSeconds = 0.02;

  double sampleRate = 48000.0;
  double phase = 0.0;
  juce::LinearSmoothedValue<double> depthSmoother;
};
