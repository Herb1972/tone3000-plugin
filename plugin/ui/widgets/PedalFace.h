// The drawn face of a pedal: what a JSFX pedal shows where a tone shows its
// photo. A stompbox in the colour the file names, its name, and its knobs
// where they stand. ToneImage paints it (and puts the energy glow over it).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

#include "model/ChainState.h"

namespace t3k::ui {

struct PedalFace {
  juce::String name;
  juce::Colour colour;
  std::vector<float> knobs;  // travel 0..1 each

  static PedalFace of(const ChainItem& block);
  // "#rrggbb" as native ships it; "" = the stock enclosure.
  static juce::Colour parseColour(const juce::String& hex);

  bool operator==(const PedalFace& o) const { return name == o.name && colour == o.colour && knobs == o.knobs; }
};

void drawPedalFace(juce::Graphics& g, juce::Rectangle<float> box, const PedalFace& face);

}  // namespace t3k::ui
