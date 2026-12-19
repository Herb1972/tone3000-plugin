#include "PedalControl.h"

#include <algorithm>
#include <cmath>

#include "core/Labels.h"

namespace t3k::ui {

namespace {
// Beyond this many positions a detent is finer than a wheel click.
constexpr int kMaxDetents = 25;

double signedPow(double v, double e) { return (v < 0 ? -1 : 1) * std::pow(std::abs(v), e); }

double number(const juce::var& v, const char* key, double fallback) {
  const auto& x = v[key];
  const double d = x.isVoid() ? fallback : static_cast<double>(x);
  return std::isfinite(d) ? d : fallback;
}

// The log law's base for a given value at half travel.
double logBase(const PedalControl& c) {
  const double m = (c.modifier - c.min) / (c.max - c.min);
  return std::pow((m - 1) / m, 2);
}
// A law its range cannot carry (a log from 0) runs straight, as in REAPER.
bool isLog(const PedalControl& c) {
  if (c.shape != 1) return false;
  if (juce::exactlyEqual(c.modifier, 0.0)) return c.min > 0.0001 && c.max > 0.0001;
  const double base = logBase(c);
  return std::isfinite(base) && base > 0 && std::abs(base - 1) > 1e-9;
}
bool isPower(const PedalControl& c) { return c.shape == 2 && c.modifier > 0; }
}  // namespace

PedalControl PedalControl::parse(const juce::var& v) {
  PedalControl c;
  c.id = v["id"].toString();
  c.label = v["label"].toString();
  c.unit = v["unit"].toString();
  c.min = number(v, "min", 0);
  c.max = number(v, "max", 1);
  c.def = number(v, "default", c.min);
  c.step = number(v, "step", 0);
  c.shape = static_cast<int>(number(v, "shape", 0));
  c.modifier = number(v, "modifier", 0);
  c.value = number(v, "value", c.def);
  if (const auto* choices = v["choices"].getArray())
    for (const auto& choice : *choices) c.choices.add(choice.toString());
  return c;
}

double PedalControl::toValue(double travel) const {
  const double t = juce::jlimit(0.0, 1.0, travel);
  double v;
  if (isLog(*this) && juce::exactlyEqual(modifier, 0.0)) {
    v = min * std::pow(max / min, t);
  } else if (isLog(*this)) {
    const double base = logBase(*this);
    v = min + (max - min) * (std::pow(base, t) - 1) / (base - 1);
  } else if (isPower(*this)) {
    const double lo = signedPow(min, 1 / modifier), hi = signedPow(max, 1 / modifier);
    v = signedPow(lo + t * (hi - lo), modifier);
  } else {
    v = min + t * (max - min);
  }
  if (step > 0) v = min + std::round((v - min) / step) * step;
  return juce::jlimit(std::min(min, max), std::max(min, max), v);
}

double PedalControl::toTravel(double v) const {
  if (juce::exactlyEqual(min, max)) return 0;
  v = juce::jlimit(std::min(min, max), std::max(min, max), v);
  double t;
  if (isLog(*this) && juce::exactlyEqual(modifier, 0.0)) {
    t = std::log(v / min) / std::log(max / min);
  } else if (isLog(*this)) {
    const double base = logBase(*this);
    t = std::log(1 + (v - min) * (base - 1) / (max - min)) / std::log(base);
  } else if (isPower(*this)) {
    const double lo = signedPow(min, 1 / modifier), hi = signedPow(max, 1 / modifier);
    t = (signedPow(v, 1 / modifier) - lo) / (hi - lo);
  } else {
    t = (v - min) / (max - min);
  }
  return juce::jlimit(0.0, 1.0, t);
}

int PedalControl::detents() const {
  if (choices.size() > 1) return choices.size();
  if (step <= 0 || isLog(*this) || isPower(*this)) return 0;
  const double positions = std::abs(max - min) / step + 1;
  return positions <= kMaxDetents && std::abs(positions - std::round(positions)) < 1e-6
             ? static_cast<int>(std::round(positions))
             : 0;
}

int PedalControl::decimals() const {
  if (step <= 0) return std::abs(max - min) >= 100 ? 0 : 2;
  for (int d = 0; d < 4; ++d) {
    const double scaled = step * std::pow(10.0, d);
    if (std::abs(scaled - std::round(scaled)) < 1e-6) return d;
  }
  return 4;
}

juce::String PedalControl::format(double v) const {
  if (!choices.isEmpty()) return choices[juce::jlimit(0, choices.size() - 1, juce::roundToInt(v - min))];
  const auto text = labels::toFixed(v, decimals());
  return unit.isEmpty() ? text : text + " " + unit;
}

bool PedalControl::sameAs(const PedalControl& o) const {
  return id == o.id && label == o.label && unit == o.unit && choices == o.choices && shape == o.shape &&
         juce::exactlyEqual(min, o.min) && juce::exactlyEqual(max, o.max) && juce::exactlyEqual(def, o.def) &&
         juce::exactlyEqual(step, o.step) && juce::exactlyEqual(modifier, o.modifier);
}

}  // namespace t3k::ui
