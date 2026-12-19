// The pedal card's preset menu: save the knobs under a name, load or delete
// what was saved for this pedal, or go back to its defaults. Typing the name
// of an existing preset replaces it (the field starts out with the one in
// force, so "change it and save again" is Enter).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "widgets/DragScroller.h"
#include "widgets/PillButton.h"
#include "widgets/Popover.h"
#include "widgets/TextField.h"

namespace t3k::ui {

struct PedalPreset {
  juce::String name;
  bool active = false;  // the controls stand at it

  bool operator==(const PedalPreset& o) const { return name == o.name && active == o.active; }

  static std::vector<PedalPreset> parse(const juce::var& list);
  // The preset in force, or "".
  static juce::String activeIn(const std::vector<PedalPreset>& presets);
};

class PedalPresetMenu : public Popover {
public:
  static constexpr int kWidth = 280;

  PedalPresetMenu();
  ~PedalPresetMenu() override;

  // "" = the pedal's defaults.
  std::function<void(const juce::String& name)> onLoad;
  std::function<void(const juce::String& name)> onSave;
  // Stays open; the owner answers with setPresets.
  std::function<void(const juce::String& name)> onDelete;

  void setPresets(std::vector<PedalPreset> presets);
  void show(juce::Component& anchor);

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  class Row;
  static constexpr int kPad = 12;
  static constexpr int kFieldHeight = 33;
  static constexpr int kSaveWidth = 62;
  static constexpr int kRowHeight = 32;
  static constexpr int kMaxRows = 7;

  void save();
  // Run a row's action once its click has unwound: the owner answers with
  // setPresets, which destroys the rows.
  void later(std::function<void()> action);

  TextField name_;
  PillButton save_{"Save", PillButton::Style::filled};
  DragScroller scroller_{DragScroller::Axis::vertical, DragScroller::Keys::none};
  juce::Component list_;
  std::vector<std::unique_ptr<Row>> rows_;
  std::vector<PedalPreset> presets_;
};

}  // namespace t3k::ui
