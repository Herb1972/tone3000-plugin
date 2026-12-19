#pragma once
#include "EffectBlock.h"
#include "EffectDsp.h"
#include <array>

/**
 * Reverb: Jezar's Freeverb (public domain), the algorithm behind GxReverb,
 * Calf Reverb and ZamVerb and the simplest reverb that sounds like a room:
 * per channel eight parallel lowpass-feedback comb filters (the decaying
 * echo density) into four series allpasses (the smearing), the right
 * channel's delays offset by 23 samples for stereo width. Written fresh
 * from the published structure; only the comb/allpass tunings are
 * Freeverb's, scaled from its 44.1 kHz design to the chain rate so the
 * room keeps its size under oversampling.
 *
 * Controls: Size (comb feedback 0.70-0.98, the decay), Damping (the
 * lowpass in every comb, high frequencies die first), Predelay (a plain
 * delay ahead of the reverb, the gap that separates the source from the
 * room), Width (0 = the two channels get the same reverb, 100 = fully
 * decorrelated). No early-reflection model, no modulation; those are what
 * Dragonfly adds on top and a different, much larger design.
 *
 * Outputs only the reverb (wet), like the delay: the chain's Mix knob is
 * the send level, with a declared default of 30 %. Reverb tails are
 * expensive per sample; at 4x oversampling the combs run at 192 kHz, and
 * the block still costs less than one NAM model.
 */
class Reverb final : public EffectProcessor {
public:
  enum Param { Size, Damping, Predelay, Width };

  EffectKind kind() const override { return EffectKind::Reverb; }
  const char* displayName() const override { return "Reverb"; }
  float defaultMix() const override { return 0.3f; }

  const std::vector<EffectParamSpec>& specs() const override {
    static const std::vector<EffectParamSpec> table{
        {"size", "Size", 0.0f, 100.0f, 50.0f, "%", EffectParamScale::Linear},
        {"damping", "Damping", 0.0f, 100.0f, 50.0f, "%", EffectParamScale::Linear},
        {"predelay", "Predelay", 0.0f, 100.0f, 10.0f, "ms", EffectParamScale::Linear},
        {"width", "Width", 0.0f, 100.0f, 100.0f, "%", EffectParamScale::Linear},
    };
    return table;
  }

  void prepare(double newSampleRate, int /*maxBlockSize*/) override {
    sampleRate = newSampleRate;
    const double scale = sampleRate / kDesignRate;
    for (size_t ch = 0; ch < kMaxChannels; ++ch) {
      const int offset = ch == 0 ? 0 : kStereoSpread;
      for (size_t i = 0; i < kCombs; ++i) {
        combs[ch][i].delay = static_cast<int>((kCombTuning[i] + offset) * scale);
        combs[ch][i].line.prepare(sampleRate,
                                  (kCombTuning[i] + offset) * scale / sampleRate + 0.001);
      }
      for (size_t i = 0; i < kAllpasses; ++i) {
        allpasses[ch][i].delay = static_cast<int>((kAllpassTuning[i] + offset) * scale);
        allpasses[ch][i].line.prepare(sampleRate,
                                      (kAllpassTuning[i] + offset) * scale / sampleRate + 0.001);
      }
      predelays[ch].prepare(sampleRate, 0.1);
    }
    reset();
  }

  void reset() override {
    for (auto& channel : combs)
      for (auto& comb : channel) {
        comb.line.reset();
        comb.filterStore = 0.0;
      }
    for (auto& channel : allpasses)
      for (auto& allpass : channel)
        allpass.line.reset();
    for (auto& predelay : predelays)
      predelay.reset();
  }

  void process(juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) override {
    // Freeverb's mapping: room size 0.7..0.98, damping 0..0.4. The scaled
    // input gain keeps eight summed combs at a sane level.
    const double roomFeedback = 0.7 + 0.28 * getParam(Size) * 0.01;
    const double damp = 0.4 * getParam(Damping) * 0.01;
    const double predelaySamples = effectdsp::msToSamples(getParam(Predelay), sampleRate);
    const double width = getParam(Width) * 0.01;
    // Stereo width as Freeverb defines it: wet1 on the own channel, wet2
    // crossed in from the other; at width 0 both channels get the same mix.
    const double wet1 = 0.5 * (1.0 + width);
    const double wet2 = 0.5 * (1.0 - width);

    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < numSamples; ++i) {
      // Mono into the tank (Freeverb sums both inputs); the two channels
      // differ only by their delay offsets.
      const double in = (right != nullptr ? 0.5 * (left[i] + right[i]) : left[i]) * kFixedGain;
      const double outL = channel(0, in, roomFeedback, damp, predelaySamples);
      if (right != nullptr) {
        const double outR = channel(1, in, roomFeedback, damp, predelaySamples);
        left[i] = outL * wet1 + outR * wet2;
        right[i] = outR * wet1 + outL * wet2;
      } else {
        left[i] = outL;
      }
    }
  }

private:
  static constexpr double kDesignRate = 44100.0;
  static constexpr size_t kCombs = 8;
  static constexpr size_t kAllpasses = 4;
  static constexpr int kStereoSpread = 23;
  static constexpr double kFixedGain = 0.015;
  static constexpr double kAllpassFeedback = 0.5;
  static constexpr std::array<int, kCombs> kCombTuning{1116, 1188, 1277, 1356,
                                                        1422, 1491, 1557, 1617};
  static constexpr std::array<int, kAllpasses> kAllpassTuning{556, 441, 341, 225};

  struct Comb {
    effectdsp::DelayLine line;
    int delay = 1;
    double filterStore = 0.0;
  };
  struct Allpass {
    effectdsp::DelayLine line;
    int delay = 1;
  };

  double channel(size_t ch, double in, double roomFeedback, double damp, double predelaySamples) {
    predelays[ch].write(in);
    const double x = predelaySamples >= 1.0 ? predelays[ch].read(predelaySamples) : in;

    double out = 0.0;
    for (auto& comb : combs[ch]) {
      const double y = comb.line.readInt(comb.delay);
      // Lowpass in the feedback path: damping eats the highs a bit more on
      // every pass, so the tail darkens as it fades, like a real room.
      comb.filterStore = y * (1.0 - damp) + comb.filterStore * damp;
      comb.line.write(x + comb.filterStore * roomFeedback);
      out += y;
    }
    for (auto& allpass : allpasses[ch]) {
      const double y = allpass.line.readInt(allpass.delay);
      allpass.line.write(out + y * kAllpassFeedback);
      out = y - out;
    }
    return out;
  }

  double sampleRate = 48000.0;
  std::array<std::array<Comb, kCombs>, kMaxChannels> combs;
  std::array<std::array<Allpass, kAllpasses>, kMaxChannels> allpasses;
  std::array<effectdsp::DelayLine, kMaxChannels> predelays;
};
