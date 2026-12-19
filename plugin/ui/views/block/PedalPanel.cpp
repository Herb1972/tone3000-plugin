#include "PedalPanel.h"

#include <algorithm>

#include "core/Fonts.h"
#include "core/Help.h"
#include "core/Icons.h"
#include "core/Paint.h"
#include "core/Theme.h"

namespace t3k::ui {

namespace {
constexpr float kNamePx = 16;
constexpr int kRowGap = 18;
constexpr int kTopPad = 14;
constexpr int kPresetWidth = 150;

KnobScale scaleFor(const PedalControl& c) {
  KnobScale s;
  s.toDisplay = [c](double t) { return c.toValue(t); };
  s.fromDisplay = [c](double v) { return c.toTravel(v); };
  s.format = [c](double t) { return c.format(c.toValue(t)); };
  s.editText = [c](double t) { return labels::toFixed(c.toValue(t), c.decimals()); };
  return s;
}
}  // namespace

// "Presets" (or the one in force) with a ▾, outlined like the filter chips.
class PedalPanel::PresetButton : public Clickable {
public:
  PresetButton() {
    setHelpText(help::text(help::Key::pedalPresets));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
  }
  void set(const juce::String& active) {
    active_ = active;
    setTitle(active.isEmpty() ? juce::String("Pedal presets") : "Pedal presets: " + active);
    repaint();
  }
  void paintButton(juce::Graphics& g, bool, bool) override {
    const auto box = getLocalBounds();
    paint::border(g, box.toFloat(), box.getHeight() / 2.0f, theme::kBorder);
    const auto colour = active_.isEmpty() ? theme::kGray : theme::kWhite;
    paint::text(g, active_.isEmpty() ? juce::String("Presets") : active_, box.withTrimmedLeft(12).withTrimmedRight(28),
                Fonts::sans(13), colour);
    Icons::draw(g, Icon::ChevronDown, juce::Rectangle<float>(14, 14).withCentre({box.getRight() - 16.0f, box.toFloat().getCentreY()}),
                theme::kGray);
  }

private:
  juce::String active_;
};

PedalPanel::PedalPanel() : AccessibleGroup("Pedal"), presetButton_(std::make_unique<PresetButton>()) {
  presetButton_->onClick = [this] {
    if (menu_.isOpen()) menu_.dismiss();
    else menu_.show(*presetButton_);
  };
  addAndMakeVisible(*presetButton_);
  scroller_.setViewedComponent(&grid_, false);
  scroller_.setFocusMargin(kRowGap);
  addAndMakeVisible(scroller_);
}

PedalPanel::~PedalPanel() = default;

void PedalPanel::setPresets(std::vector<PedalPreset> presets) {
  presetButton_->set(PedalPreset::activeIn(presets));
  menu_.setPresets(std::move(presets));
}

void PedalPanel::set(const juce::String& name, const std::vector<PedalControl>& controls) {
  if (name != name_) {
    name_ = name;
    setTitle(name);
    repaint();
  }
  const bool same = std::equal(controls.begin(), controls.end(), slots_.begin(), slots_.end(),
                               [](const PedalControl& c, const auto& slot) { return c.sameAs(slot->control); });
  if (!same) rebuild(controls);
  for (size_t i = 0; i < controls.size(); ++i)
    slots_[i]->knob->setValue(static_cast<float>(controls[i].toTravel(controls[i].value)));
}

void PedalPanel::rebuild(const std::vector<PedalControl>& controls) {
  slots_.clear();
  for (const auto& control : controls) {
    auto slot = std::make_unique<Slot>();
    slot->control = control;
    slot->scale = scaleFor(control);
    Knob::Options o;
    o.label = control.label;
    o.size = theme::kKnobSizePrimary;
    o.scale = &slot->scale;
    o.defaultValue = static_cast<float>(control.toTravel(control.def));
    if (const int detents = control.detents(); detents > 1) o.steps = detents;
    slot->knob = std::make_unique<Knob>(o);
    slot->knob->onChange = [this, control](float travel) {
      if (onChange) onChange(control.id, control.toValue(travel));
    };
    grid_.addAndMakeVisible(*slot->knob);
    slots_.push_back(std::move(slot));
  }
  resized();
}

void PedalPanel::paint(juce::Graphics& g) {
  paint::text(g, name_, getLocalBounds().removeFromTop(kTitleHeight), Fonts::sans(kNamePx, /*bold=*/true), theme::kWhite,
              juce::Justification::centred);
}

// Rows are centred: three knobs sit in the middle, not at the left.
void PedalPanel::resized() {
  const auto area = getLocalBounds().withTrimmedTop(kTitleHeight);
  presetButton_->setBounds(getWidth() - kPresetWidth, 0, kPresetWidth, kTitleHeight);
  scroller_.setBounds(area);
  const int count = static_cast<int>(slots_.size());
  if (count == 0 || area.isEmpty()) return;
  // Seven or eight controls read better as two even rows than as six and one.
  const int rows = (count + kColumns - 1) / kColumns;
  const int perRow = (count + rows - 1) / rows;
  const int cellW = area.getWidth() / std::max(perRow, 4);
  const int rowH = Knob::heightFor(theme::kKnobSizePrimary);
  const int contentH = rows * rowH + (rows - 1) * kRowGap;
  const int top = std::max(kTopPad, (area.getHeight() - contentH) / 2);
  grid_.setSize(area.getWidth(), std::max(area.getHeight(), top + contentH));
  for (int i = 0; i < count; ++i) {
    const int row = i / perRow, inRow = std::min(perRow, count - row * perRow);
    const int left = (area.getWidth() - inRow * cellW) / 2;
    auto& knob = *slots_[static_cast<size_t>(i)]->knob;
    knob.setTopLeftPosition(left + (i % perRow) * cellW + (cellW - knob.getWidth()) / 2, top + row * (rowH + kRowGap));
  }
}

}  // namespace t3k::ui
