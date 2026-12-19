#include "PedalPresetMenu.h"

#include <algorithm>

#include "core/Fonts.h"
#include "core/Help.h"
#include "core/Paint.h"
#include "core/Theme.h"
#include "widgets/ChromeIconButton.h"
#include "widgets/Clickable.h"

namespace t3k::ui {

namespace {
const juce::Colour kRowHighlight = juce::Colours::white.withAlpha(0.10f);
}

std::vector<PedalPreset> PedalPreset::parse(const juce::var& list) {
  std::vector<PedalPreset> out;
  if (const auto* items = list.getArray())
    for (const auto& item : *items) out.push_back({item["name"].toString(), static_cast<bool>(item["active"])});
  return out;
}

juce::String PedalPreset::activeIn(const std::vector<PedalPreset>& presets) {
  const auto it = std::find_if(presets.begin(), presets.end(), [](const auto& p) { return p.active; });
  return it != presets.end() ? it->name : juce::String();
}

// One preset: the name loads it, the bin removes it (the defaults have none).
class PedalPresetMenu::Row : public Clickable {
public:
  Row(const juce::String& label, bool active, bool removable) : label_(label), active_(active) {
    setTitle(label);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    if (!removable) return;
    trash_ = std::make_unique<ChromeIconButton>(Icon::Trash2, ChromeIconButton::Tone::plain, help::Key::presetDelete);
    trash_->setTitle("Delete " + label);
    addAndMakeVisible(*trash_);
  }
  ChromeIconButton* trash() { return trash_.get(); }

  void resized() override {
    if (trash_) trash_->setTopLeftPosition(getWidth() - trash_->getWidth() - 6, (getHeight() - trash_->getHeight()) / 2);
  }
  void paintButton(juce::Graphics& g, bool over, bool) override {
    if (over || active_) paint::fill(g, getLocalBounds().toFloat(), 6, kRowHighlight);
    paint::text(g, label_, getLocalBounds().withTrimmedLeft(10).withTrimmedRight(trash_ ? 32 : 10),
                Fonts::sans(13, active_), theme::kWhite);
  }

private:
  juce::String label_;
  bool active_;
  std::unique_ptr<ChromeIconButton> trash_;
};

PedalPresetMenu::PedalPresetMenu() {
  setTitle("Pedal presets");
  name_.setPlaceholder("Save as");
  name_.setAccessibleLabel("Preset name");
  name_.onEnter = [this] { save(); };
  name_.onEscape = [this] { dismiss(); };
  name_.onChange = [this](const juce::String& text) { save_.setEnabled(text.trim().isNotEmpty()); };
  addAndMakeVisible(name_);
  save_.onClick = [this] { save(); };
  addAndMakeVisible(save_);
  scroller_.setViewedComponent(&list_, false);
  addAndMakeVisible(scroller_);
}

PedalPresetMenu::~PedalPresetMenu() = default;

void PedalPresetMenu::setPresets(std::vector<PedalPreset> presets) {
  if (!rows_.empty() && presets == presets_) return;  // a resync: leave the rows be
  presets_ = std::move(presets);
  rows_.clear();
  const auto add = [this](const juce::String& label, const juce::String& name, bool active, bool removable) {
    auto row = std::make_unique<Row>(label, active, removable);
    row->onClick = [this, name] {
      later([this, name] {
        dismiss();
        if (onLoad) onLoad(name);
      });
    };
    if (auto* trash = row->trash())
      trash->onClick = [this, name] {
        later([this, name] {
          if (onDelete) onDelete(name);
        });
      };
    list_.addAndMakeVisible(*row);
    rows_.push_back(std::move(row));
  };
  add("Default", {}, false, false);
  for (const auto& preset : presets_) add(preset.name, preset.name, preset.active, true);

  const int rows = std::min(static_cast<int>(rows_.size()), kMaxRows);
  setSize(kWidth, 2 * kBorder + 3 * kPad + kFieldHeight + rows * kRowHeight);
  resized();
  if (isOpen()) reposition();
}

void PedalPresetMenu::show(juce::Component& anchor) {
  const auto active = PedalPreset::activeIn(presets_);
  name_.setText(active);
  save_.setEnabled(active.isNotEmpty());
  open(anchor, Align::right, 8);
}

void PedalPresetMenu::later(std::function<void()> action) {
  juce::Component::SafePointer<PedalPresetMenu> self(this);
  juce::MessageManager::callAsync([self, run = std::move(action)] {
    if (self != nullptr) run();
  });
}

void PedalPresetMenu::save() {
  const auto name = name_.text().trim();
  if (name.isEmpty()) return;
  dismiss();
  if (onSave) onSave(name);
}

void PedalPresetMenu::paint(juce::Graphics& g) {
  const auto box = getLocalBounds().toFloat();
  paint::fill(g, box, theme::kPanelCorner, theme::kPanelBg);
  paint::border(g, box, theme::kPanelCorner, theme::kBorder);
}

void PedalPresetMenu::resized() {
  auto area = contentBounds().reduced(kPad);
  auto top = area.removeFromTop(kFieldHeight);
  save_.setBounds(top.removeFromRight(kSaveWidth));
  name_.setBounds(top.withTrimmedRight(8));
  area.removeFromTop(kPad);
  scroller_.setBounds(area);
  list_.setSize(area.getWidth(), static_cast<int>(rows_.size()) * kRowHeight);
  for (size_t i = 0; i < rows_.size(); ++i)
    rows_[i]->setBounds(0, static_cast<int>(i) * kRowHeight, area.getWidth(), kRowHeight);
}

}  // namespace t3k::ui
