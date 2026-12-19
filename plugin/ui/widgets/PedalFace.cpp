#include "PedalFace.h"

#include <algorithm>
#include <cmath>

#include "core/Fonts.h"

namespace t3k::ui {

namespace {
constexpr size_t kMaxKnobs = 6;  // more would be dots
constexpr size_t kKnobsPerRow = 3;
constexpr float kSweep = 135.0f;  // degrees either side of noon, as Knob
const juce::Colour kStock{0xff5b6470};
}  // namespace

juce::Colour PedalFace::parseColour(const juce::String& hex) {
  const auto digits = hex.trimCharactersAtStart("#");
  if (digits.length() != 6 || !digits.containsOnly("0123456789abcdefABCDEF")) return kStock;
  return juce::Colour(0xff000000u | static_cast<juce::uint32>(digits.getHexValue32()));
}

PedalFace PedalFace::of(const ChainItem& block) {
  PedalFace face{block.tone.title, parseColour(block.tone.pedalColour), {}};
  for (const auto& c : block.params.pedal) face.knobs.push_back(static_cast<float>(c.toTravel(c.value)));
  return face;
}

void drawPedalFace(juce::Graphics& g, juce::Rectangle<float> box, const PedalFace& face) {
  const float u = std::min(box.getWidth(), box.getHeight()) / 100.0f;
  const auto body = box.withSizeKeepingCentre(54 * u, 84 * u);
  const float radius = 5 * u;

  // The enclosure: lit from above, with a rim.
  g.setGradientFill(juce::ColourGradient(face.colour.brighter(0.18f), body.getX(), body.getY(),
                                         face.colour.darker(0.35f), body.getX(), body.getBottom(), false));
  g.fillRoundedRectangle(body, radius);
  g.setColour(juce::Colours::white.withAlpha(0.22f));
  g.drawRoundedRectangle(body.reduced(0.5f * u), radius, 0.7f * u);

  // Knobs, up to two rows of three.
  const size_t count = std::min(face.knobs.size(), kMaxKnobs);
  const size_t rows = (count + kKnobsPerRow - 1) / kKnobsPerRow;
  const float knob = 11 * u;
  for (size_t i = 0; i < count; ++i) {
    const size_t row = i / kKnobsPerRow, inRow = std::min(kKnobsPerRow, count - row * kKnobsPerRow);
    const float cx = body.getX() + 2 * u + (body.getWidth() - 4 * u) * (static_cast<float>(i % kKnobsPerRow) + 0.5f) / static_cast<float>(inRow);
    const float cy = body.getY() + (rows > 1 ? 11.5f + 15.5f * static_cast<float>(row) : 18.0f) * u;
    const auto dial = juce::Rectangle<float>(knob, knob).withCentre({cx, cy});
    g.setColour(juce::Colour(0xff17171a));
    g.fillEllipse(dial);
    g.setColour(juce::Colours::white.withAlpha(0.25f));
    g.drawEllipse(dial, 0.5f * u);
    const float angle = juce::degreesToRadians((face.knobs[i] * 2 - 1) * kSweep);
    const juce::Point<float> dir(std::sin(angle), -std::cos(angle));
    g.setColour(juce::Colours::white);
    g.drawLine({juce::Point<float>(cx, cy) + dir * (1.5f * u), juce::Point<float>(cx, cy) + dir * (knob * 0.46f)}, 1.1f * u);
  }

  // The name, then the footswitch.
  const bool light = face.colour.getPerceivedBrightness() > 0.7f;
  g.setColour(light ? juce::Colour(0xff17171a) : juce::Colours::white);
  g.setFont(Fonts::sans(8.5f * u, /*bold=*/true));
  g.drawFittedText(face.name, body.withTop(body.getY() + 37 * u).withHeight(20 * u).reduced(3 * u, 0).toNearestInt(),
                   juce::Justification::centred, 2, 0.7f);
  const auto foot = juce::Rectangle<float>(13 * u, 13 * u).withCentre({body.getCentreX(), body.getBottom() - 14 * u});
  g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe6e6ea), foot.getX(), foot.getY(), juce::Colour(0xff77777d),
                                         foot.getRight(), foot.getBottom(), false));
  g.fillEllipse(foot);
  g.setColour(juce::Colours::black.withAlpha(0.35f));
  g.drawEllipse(foot.reduced(2.5f * u), 0.6f * u);
}

}  // namespace t3k::ui
