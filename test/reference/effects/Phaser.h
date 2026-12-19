#pragma once
#include "EffectBlock.h"
#include "EffectDsp.h"
#include <array>
#include <cmath>

/**
 * Phaser: a chain of first-order allpass stages swept by an LFO, mixed back
 * against the input so the phase shifts turn into moving notches.
 *
 * Written fresh after the classic recipe (Ross Bencina's musicdsp phaser;
 * Reaper's guitar/phaser, Cockos, LGPL, uses the same structure with four
 * stages). Two things are done differently on purpose, both noted in the
 * inventory that compared the JSFX sources: the allpass coefficient is
 * prewarped (tan(π f/fs)) so the notches land where the sweep says, where
 * the JSFX maps frequency linearly onto the coefficient and drifts sharp;
 * and the sweep is exponential in frequency (octaves), since a linear sweep
 * spends most of its cycle in the top octave.
 *
 * Six stages (three notches), Calf's default and the pedal norm; the stage
 * count is not a knob because the generic effect UI has no stepped control
 * yet. Controls: Rate (log), Depth as sweep width in octaves above 200 Hz
 * (100 % = five octaves, up to 6.4 kHz), Feedback bipolar (negative pushes
 * the notches into peaks, the "vibrato" phaser colour), Spread as the
 * right channel's LFO offset.
 *
 * What the chain's Mix knob blends: this block outputs the *phased* signal
 * (input plus allpass output, halved), because a phaser without its dry
 * half is just a slow phase wobble with no notches. 100 % mix is therefore
 * the full effect, lower settings thin it out.
 */
class Phaser final : public EffectProcessor {
public:
  enum Param { Rate, Depth, Feedback, Spread };

  EffectKind kind() const override { return EffectKind::Phaser; }
  const char* displayName() const override { return "Phaser"; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"rate", "Rate", 0.05f, 10.0f, 0.5f, "Hz", EffectParamScale::Log},
        {"depth", "Depth", 0.0f, 100.0f, 70.0f, "%", EffectParamScale::Linear},
        {"feedback", "Feedback", -95.0f, 95.0f, 30.0f, "%", EffectParamScale::Linear},
        {"spread", "Spread", 0.0f, 180.0f, 0.0f, "°", EffectParamScale::Linear},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    lfo.prepare(sampleRate);
    reset();
  }

  void reset() override {
    lfo.reset();
    for (auto& channel : channels)
      channel = {};
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    const double rate = getParam(Rate);
    const double octaves = kSweepOctaves * getParam(Depth) * 0.01;
    const double feedback = getParam(Feedback) * 0.01;
    const double spread = getParam(Spread) * juce::MathConstants<double>::pi / 180.0;
    const double nyquistGuard = 0.45 * static_cast<double>(sampleRate);

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      double lfoRight = 0.0;
      const double lfoLeft = lfo.next(rate, spread, lfoRight);
      left[i] = processChannel(channels[0], left[i], sweepHz(lfoLeft, octaves, nyquistGuard),
                               feedback);
      if (right != nullptr)
        right[i] = processChannel(channels[1], right[i],
                                  sweepHz(lfoRight, octaves, nyquistGuard), feedback);
    }
  }

private:
  static constexpr int kStages = 6;
  static constexpr double kSweepBaseHz = 200.0;
  static constexpr double kSweepOctaves = 5.0;

  struct Channel {
    std::array<double, kStages> x1{};  // previous input per stage
    std::array<double, kStages> y1{};  // previous output per stage
    double lastOut = 0.0;             // feedback tap
  };

  static double sweepHz(double lfo, double octaves, double ceiling) {
    // -1..1 -> 0..octaves above the base, exponential.
    const double hz = kSweepBaseHz * std::exp2(octaves * 0.5 * (lfo + 1.0));
    return hz < ceiling ? hz : ceiling;
  }

  double processChannel(Channel& c, double x, double hz, double feedback) const {
    // First-order allpass y = a·x + x1 − a·y1 with a = (1 − d)/(1 + d),
    // d = tan(π f / fs): the phase shift passes 90° exactly at f.
    const double d = std::tan(juce::MathConstants<double>::pi * hz / static_cast<double>(sampleRate));
    const double a = (1.0 - d) / (1.0 + d);
    double v = x + feedback * c.lastOut;
    for (int s = 0; s < kStages; ++s) {
      const double y = a * v + c.x1[static_cast<size_t>(s)] - a * c.y1[static_cast<size_t>(s)];
      c.x1[static_cast<size_t>(s)] = v;
      c.y1[static_cast<size_t>(s)] = y;
      v = y;
    }
    c.lastOut = v;
    return 0.5 * (x + v);
  }

  double sampleRate = 48000.0;
  effectdsp::Lfo lfo;
  std::array<Channel, kMaxChannels> channels;
};
