// The tone browser's Pedals view: the JSFX files in the user's Pedals folder
// as drawn pedals, a click loads one. Read from disk each time it opens, so a
// file just saved there is on it. Needs neither the network nor an account.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

#include "services/ImageLoader.h"
#include "widgets/AccessibleGroup.h"

namespace t3k::ui {

class PedalShelf : public a11y::AccessibleGroup {
public:
  // `listing`: Backend::listPedals().
  PedalShelf(ImageLoader& images, const juce::var& listing);
  ~PedalShelf() override;

  std::function<void(const juce::File& file)> onPick;
  int heightFor(int width) const;

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  class Card;
  static constexpr int kGap = 16;
  static constexpr int kMinCard = 168;
  static constexpr int kFootGap = 24;
  static int columnsFor(int width) { return std::max(1, (width + kGap) / (kMinCard + kGap)); }
  int gridHeight(int width) const;

  juce::String folder_;
  std::vector<std::unique_ptr<Card>> cards_;
};

}  // namespace t3k::ui
