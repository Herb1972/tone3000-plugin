// Local addition (not upstream): a header button that opens the Jazz-Looper
// (~/projekte/jazz-looper) next to the standalone. Kept in this one file plus
// a few lines in PluginHeader so it ports to every new release unchanged.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdlib>

namespace t3k::ui::looper {

// Two arrows chasing each other (Lucide "repeat").
inline constexpr const char* kIcon =
    R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#ffffff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="m17 2 4 4-4 4"/><path d="M3 11v-1a4 4 0 0 1 4-4h14"/><path d="m7 22-4-4 4-4"/><path d="M21 13v1a4 4 0 0 1-4 4H3"/></svg>)svg";

inline juce::File executable() {
  return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".local/bin/jazz-looper");
}

// Only in the standalone, and only where the looper is installed.
inline bool available() {
#if JUCE_LINUX
  return juce::JUCEApplicationBase::isStandaloneApp() && executable().existsAsFile();
#else
  return false;
#endif
}

// Detached: the looper outlives the plugin and never shares its stdout.
// A second start just brings nothing up (the looper allows one instance).
inline void launch() {
#if JUCE_LINUX
  const auto cmd = "setsid -f " + executable().getFullPathName().quoted() + " >/dev/null 2>&1 </dev/null";
  [[maybe_unused]] const int rc = std::system(cmd.toRawUTF8());
#endif
}

}  // namespace t3k::ui::looper
