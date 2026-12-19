// A pedal block's controls: one knob per control the JSFX file declares, in
// file order, under the pedal's name. It takes the place of the artwork,
// details and model picker in the detail card (BlockCard). Two rows fit;
// more scroll.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "model/PedalControl.h"
#include "widgets/AccessibleGroup.h"
#include "widgets/DragScroller.h"
#include "widgets/Knob.h"

namespace t3k::ui {

class PedalPanel : public a11y::AccessibleGroup {
public:
  static constexpr int kTitleHeight = 24;
  static constexpr int kColumns = 6;

  PedalPanel();

  // The same pedal keeps its knobs (one may be mid-drag); another gets new.
  void set(const juce::String& name, const std::vector<PedalControl>& controls);
  // A value in the control's own units.
  std::function<void(const juce::String& id, double value)> onChange;

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  // The knob keeps a pointer to its scale, so the two live together.
  struct Slot {
    PedalControl control;
    KnobScale scale;
    std::unique_ptr<Knob> knob;
  };
  void rebuild(const std::vector<PedalControl>& controls);

  juce::String name_;
  std::vector<std::unique_ptr<Slot>> slots_;
  juce::Component grid_;
  DragScroller scroller_{DragScroller::Axis::vertical};
};

}  // namespace t3k::ui
