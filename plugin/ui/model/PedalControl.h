// One control of a pedal block (a JSFX slider), as native ships it in
// `params.pedal`: values in the pedal's own units, and the knob law that
// turns them into travel. The law is REAPER's (as ysfx implements it), so a
// knob here stands where the same file's slider stands there.
#pragma once

#include <juce_core/juce_core.h>

namespace t3k::ui {

struct PedalControl {
  juce::String id;  // "slider3": what setBlockParam takes
  juce::String label, unit;
  double min = 0, max = 1, def = 0, step = 0, value = 0;
  int shape = 0;        // 0 linear, 1 logarithmic, 2 power
  double modifier = 0;  // the value at half travel (1), the exponent (2)
  juce::StringArray choices;

  static PedalControl parse(const juce::var& v);

  // Knob travel 0..1 to a value on the control's grid, and back.
  double toValue(double travel) const;
  double toTravel(double value) const;
  // Detents for the knob: one per choice, or per step while they are few
  // enough to feel; 0 = none.
  int detents() const;
  // The decimals its step needs.
  int decimals() const;
  // "350 ms", "Triangle".
  juce::String format(double value) const;

  // The same control (its value aside): the knob showing it can stay.
  bool sameAs(const PedalControl& o) const;
};

}  // namespace t3k::ui
