#include "PedalShelf.h"

#include "core/Fonts.h"
#include "core/Help.h"
#include "core/Paint.h"
#include "core/Theme.h"
#include "widgets/Clickable.h"
#include "widgets/PedalFace.h"
#include "widgets/ToneImage.h"

namespace t3k::ui {

namespace {
constexpr float kNotePx = 13;
constexpr float kCorner = 12;
}  // namespace

class PedalShelf::Card : public Clickable {
public:
  Card(ImageLoader& images, const juce::var& entry) : file(entry["path"].toString()), image_(images) {
    const auto name = entry["name"].toString();
    setTitle(name);
    setHelpText(help::text(help::Key::browserPickPedal));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    PedalFace face{name, PedalFace::parseColour(entry["color"].toString()), {}};
    face.knobs.assign(static_cast<size_t>(juce::jlimit(0, 64, static_cast<int>(entry["controls"]))), 0.5f);
    image_.setPedal(entry["image"].toString(), std::move(face));
    image_.setCornerRadius(kCorner);
    addAndMakeVisible(image_);
  }

  void resized() override { image_.setBounds(getLocalBounds()); }
  void paintButton(juce::Graphics&, bool, bool) override {}
  void paintOverChildren(juce::Graphics& g) override {
    if (isOver()) paint::border(g, getLocalBounds().toFloat(), kCorner, theme::kGray);
  }

  const juce::File file;

private:
  ToneImage image_;
};

PedalShelf::PedalShelf(ImageLoader& images, const juce::var& listing)
    : AccessibleGroup("Pedals"), folder_(listing["folder"].toString()) {
  if (const auto* pedals = listing["pedals"].getArray())
    for (const auto& entry : *pedals) {
      auto card = std::make_unique<Card>(images, entry);
      card->onClick = [this, file = card->file] {
        if (onPick) onPick(file);
      };
      addAndMakeVisible(*card);
      cards_.push_back(std::move(card));
    }
}

PedalShelf::~PedalShelf() = default;

int PedalShelf::gridHeight(int width) const {
  if (cards_.empty()) return 0;
  const int cols = columnsFor(width), card = (width - (cols - 1) * kGap) / cols;
  const int rows = (static_cast<int>(cards_.size()) + cols - 1) / cols;
  return rows * card + (rows - 1) * kGap;
}

int PedalShelf::heightFor(int width) const {
  return gridHeight(width) + kFootGap + Fonts::normalLineHeight(kNotePx);
}

void PedalShelf::paint(juce::Graphics& g) {
  const auto note = (cards_.empty() ? juce::String("No pedals yet. ") : juce::String()) + "Pedals are JSFX files in " + folder_;
  paint::text(g, note, getLocalBounds().removeFromBottom(Fonts::normalLineHeight(kNotePx)), Fonts::sans(kNotePx),
              theme::kMuted, juce::Justification::centred);
}

void PedalShelf::resized() {
  const int cols = columnsFor(getWidth()), card = (getWidth() - (cols - 1) * kGap) / cols;
  for (int i = 0; i < static_cast<int>(cards_.size()); ++i)
    cards_[static_cast<size_t>(i)]->setBounds((i % cols) * (card + kGap), (i / cols) * (card + kGap), card, card);
}

}  // namespace t3k::ui
