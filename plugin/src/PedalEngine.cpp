#include "PedalEngine.h"

#include <ysfx.h>

#include <cmath>
#include <cstring>
#include <mutex>

namespace {

// EEL2 (the JSFX language's compiler) keeps some state per process and ysfx
// gives it no lock of its own. Block loads run on several threads, so
// compiling is one at a time here. Running compiled code needs no lock.
std::mutex& compileMutex() {
  static std::mutex m;
  return m;
}

// ysfx reports through the log callback only; the first error is the one
// worth showing.
struct LogCapture {
  juce::String error;
  static void report(intptr_t user, ysfx_log_level level, const char* message) {
    auto* self = reinterpret_cast<LogCapture*>(user);
    if (self != nullptr && level == ysfx_log_error && self->error.isEmpty())
      self->error = juce::String::fromUTF8(message);
  }
};

// The header: everything before the first @section.
juce::StringArray headerLines(const juce::String& text) {
  juce::StringArray lines;
  lines.addLines(text);
  for (int i = 0; i < lines.size(); ++i)
    if (lines[i].startsWithChar('@')) {
      lines.removeRange(i, lines.size() - i);
      break;
    }
  return lines;
}

// "Rate (Hz)" -> "Rate" + "Hz". Only a short parenthesis at the very end is
// a unit: "Wet Mix (dB)" has one, "Speed (Hz) (0=tempo sync)" keeps its name.
void splitUnit(const juce::String& name, juce::String& label, juce::String& unit) {
  label = name.trim();
  unit.clear();
  if (!label.endsWithChar(')'))
    return;
  const int open = label.lastIndexOfChar('(');
  if (open <= 0)
    return;
  const auto inside = label.substring(open + 1, label.length() - 1).trim();
  if (inside.isEmpty() || inside.length() > 4)
    return;
  unit = inside;
  label = label.substring(0, open).trim();
}

// EEL2 otherwise allocates its memory in 512 KB blocks as the code first
// touches them, so a delay line would call calloc from the audio thread until
// it has wrapped once. prealloc=* asks for all of it up front; those pages
// cost no memory before they are used. The option takes the place of a blank
// or comment line when the header has one, so the line numbers in compile
// errors still match the author's file.
juce::String withPrealloc(const juce::String& text) {
  const juce::String option("options:prealloc=*");
  juce::StringArray lines;
  lines.addLines(text);
  for (int i = 0; i < lines.size(); ++i) {
    const auto line = lines[i].trim();
    if (line.startsWithChar('@') || line.contains("/*"))
      break;
    if (line.isEmpty() || line.startsWith("//")) {
      lines.set(i, option);
      return lines.joinIntoString("\n") + "\n";
    }
  }
  return option + "\n" + text;
}

}  // namespace

struct PedalEngine::Effect {
  ysfx_t* fx = nullptr;
  std::vector<double> applied;  // what the code last received
  ~Effect() { ysfx_free(fx); }
};

PedalEngine::~PedalEngine() = default;

bool PedalEngine::looksLikeJsfx(const juce::String& text) {
  juce::StringArray lines;
  lines.addLines(text);
  bool desc = false, code = false;
  for (const auto& line : lines) {
    desc = desc || line.startsWith("desc:");
    code = code || line.startsWith("@sample") || line.startsWith("@block");
  }
  return desc && code;
}

PedalInfo PedalEngine::readInfo(const juce::String& text) {
  PedalInfo info;
  for (const auto& line : headerLines(text)) {
    if (info.name.isEmpty() && line.startsWith("desc:"))
      info.name = line.fromFirstOccurrenceOf(":", false, false).trim();
    if (!line.startsWith("//t3k:"))
      continue;
    for (const auto& token : juce::StringArray::fromTokens(line.substring(6), " \t", {})) {
      const auto key = token.upToFirstOccurrenceOf("=", false, false);
      const auto value = token.fromFirstOccurrenceOf("=", false, false);
      if (key == "mix" && value.isNotEmpty())
        info.defaultMix = juce::jlimit(0.0f, 1.0f, value.getFloatValue() / 100.0f);
      else if (key == "color" && value.length() == 7 && value.startsWithChar('#') &&
               value.substring(1).containsOnly("0123456789abcdefABCDEF"))
        info.colour = value.toLowerCase();
    }
  }
  return info;
}

int PedalEngine::countControls(const juce::String& text) {
  int count = 0;
  for (const auto& line : headerLines(text)) {
    // "slider3:0.5<0,1>Name"; a name that starts with "-" is hidden.
    if (!line.startsWith("slider") || !juce::CharacterFunctions::isDigit(line[6]))
      continue;
    const auto name = line.fromFirstOccurrenceOf(">", false, false);
    if (name.isNotEmpty() && !name.startsWithChar('-'))
      ++count;
  }
  return count;
}

std::unique_ptr<PedalEngine> PedalEngine::create(const void* data, size_t size,
                                                 juce::String& error) {
  error.clear();
  const auto text = juce::String::createStringFromData(data, static_cast<int>(size));
  if (!looksLikeJsfx(text)) {
    error = "This is not a JSFX effect.";
    return nullptr;
  }
  bool ownsPrealloc = false;
  for (const auto& line : headerLines(text)) {
    if (line.startsWith("import ") || line.startsWith("import\t")) {
      error = "This effect imports other files, which pedals can't do.";
      return nullptr;
    }
    ownsPrealloc = ownsPrealloc || (line.startsWith("options:") && line.contains("prealloc"));
  }

  // ysfx loads from a path. The file is only read by ysfx_load_file.
  const juce::TemporaryFile temp(".jsfx");
  if (!temp.getFile().replaceWithText(ownsPrealloc ? text : withPrealloc(text), false, false, nullptr)) {
    error = "Couldn't write a temporary file.";
    return nullptr;
  }

  std::unique_ptr<PedalEngine> engine(new PedalEngine());
  engine->pedalInfo = readInfo(text);

  const std::lock_guard<std::mutex> lock(compileMutex());
  for (auto& slot : engine->effects) {
    LogCapture log;
    ysfx_config_t* config = ysfx_config_new();
    ysfx_set_log_reporter(config, &LogCapture::report);
    ysfx_set_user_data(config, reinterpret_cast<intptr_t>(&log));
    auto effect = std::make_unique<Effect>();
    effect->fx = ysfx_new(config);
    const bool ok =
        ysfx_load_file(effect->fx, temp.getFile().getFullPathName().toRawUTF8(), 0) &&
        ysfx_compile(effect->fx, ysfx_compile_no_gfx | ysfx_compile_no_serialize);
    // The effect keeps the config alive past this scope; `log` does not live
    // that long.
    ysfx_set_log_reporter(config, nullptr);
    ysfx_set_user_data(config, 0);
    ysfx_config_free(config);
    if (!ok) {
      error = "The effect doesn't compile: " + (log.error.isNotEmpty() ? log.error : juce::String("unknown error"));
      return nullptr;
    }
    slot = std::move(effect);
  }

  ysfx_t* fx = engine->effects[0]->fx;
  for (uint32_t i = 0; i < ysfx_max_sliders; ++i) {
    // Hidden sliders ("-Name") are the file's internals, and path sliders
    // pick from REAPER's data folder; neither is a control here.
    if (!ysfx_slider_exists(fx, i) || ysfx_slider_is_path(fx, i) ||
        !ysfx_slider_is_initially_visible(fx, i))
      continue;
    ysfx_slider_curve_t curve{};
    if (!ysfx_slider_get_curve(fx, i, &curve))
      continue;
    PedalParam p;
    p.slider = static_cast<int>(i) + 1;
    p.id = "slider" + juce::String(p.slider);
    splitUnit(juce::String::fromUTF8(ysfx_slider_get_name(fx, i)), p.label, p.unit);
    p.min = std::min(curve.min, curve.max);
    p.max = std::max(curve.min, curve.max);
    p.def = juce::jlimit(p.min, p.max, curve.def);
    p.step = std::abs(curve.inc);
    p.shape = curve.shape;
    p.modifier = curve.modifier;
    if (ysfx_slider_is_enum(fx, i))
      for (uint32_t n = 0, count = ysfx_slider_get_enum_size(fx, i); n < count; ++n)
        p.choices.add(juce::String::fromUTF8(ysfx_slider_get_enum_name(fx, i, n)));
    if (p.max > p.min)
      engine->table.push_back(std::move(p));
  }
  engine->values = std::make_unique<std::atomic<double>[]>(engine->table.size());
  for (auto& effect : engine->effects)
    effect->applied.resize(engine->table.size());
  engine->resetParamsToDefault();
  return engine;
}

int PedalEngine::paramIndex(const juce::String& id) const {
  for (size_t i = 0; i < table.size(); ++i)
    if (table[i].id == id)
      return static_cast<int>(i);
  return -1;
}

void PedalEngine::setParam(int index, double value) {
  if (!juce::isPositiveAndBelow(index, static_cast<int>(table.size())) || !std::isfinite(value))
    return;
  const auto& p = table[static_cast<size_t>(index)];
  values[static_cast<size_t>(index)].store(juce::jlimit(p.min, p.max, value), std::memory_order_relaxed);
}

double PedalEngine::getParam(int index) const {
  return juce::isPositiveAndBelow(index, static_cast<int>(table.size()))
             ? values[static_cast<size_t>(index)].load(std::memory_order_relaxed)
             : 0.0;
}

void PedalEngine::resetParamsToDefault() {
  for (size_t i = 0; i < table.size(); ++i)
    values[i].store(table[i].def, std::memory_order_relaxed);
}

void PedalEngine::applyParams(Effect& effect, bool force) {
  // Compared against what was last sent, not against the slider variable:
  // some effects write their own sliders, and those must keep what they wrote.
  for (size_t i = 0; i < table.size(); ++i) {
    const double v = values[i].load(std::memory_order_relaxed);
    if (!force && v == effect.applied[i])
      continue;
    effect.applied[i] = v;
    ysfx_slider_set_value(effect.fx, static_cast<uint32_t>(table[i].slider - 1), v, true);
  }
}

void PedalEngine::prepare(double sampleRate, int maxBlockSize) {
  preparedBlock = std::max(1, maxBlockSize);
  scratch.assign(static_cast<size_t>(preparedBlock) * 2, 0.0f);
  for (auto& effect : effects) {
    ysfx_set_sample_rate(effect->fx, sampleRate);
    ysfx_set_block_size(effect->fx, static_cast<uint32_t>(preparedBlock));
    ysfx_init(effect->fx);
    applyParams(*effect, true);
    std::vector<float> left(static_cast<size_t>(preparedBlock)), right(left);
    for (int i = 0; i < 4; ++i)
      run(*effect, left.data(), right.data(), preparedBlock);
    ysfx_init(effect->fx);  // leaves @slider pending for the first real block
    applyParams(*effect, true);
  }
  idle = false;
  rightActive = false;
}

bool PedalEngine::run(Effect& effect, float* left, float* right, int numSamples) {
  applyParams(effect, false);
  const float* ins[2] = {left, right};
  float* outs[2] = {left, right};
  // In place is safe: ysfx reads a frame before it writes it.
  ysfx_process_float(effect.fx, ins, outs, 2, 2, static_cast<uint32_t>(numSamples));
  // One sum catches any NaN or Inf in the block; a huge but finite sample
  // is the code's business.
  float sum = 0.0f;
  for (int i = 0; i < numSamples; ++i)
    sum += left[i] * 0.0f + right[i] * 0.0f;
  return sum == 0.0f;
}

bool PedalEngine::process(float* const* channels, int numChannels, int numSamples, bool dualMono) {
  const bool split = dualMono && numChannels > 1;
  if (idle || (split && !rightActive)) {
    // Only a fresh right-hand copy when the routing just changed; the left
    // one keeps playing.
    if (idle) {
      ysfx_init(effects[0]->fx);
      applyParams(*effects[0], true);
    }
    if (split) {
      ysfx_init(effects[1]->fx);
      applyParams(*effects[1], true);
    }
    idle = false;
  }
  rightActive = split;

  for (int offset = 0; offset < numSamples; offset += preparedBlock) {
    const int n = std::min(preparedBlock, numSamples - offset);
    const size_t bytes = sizeof(float) * static_cast<size_t>(n);
    float* left = channels[0] + offset;
    if (numChannels > 1 && !split) {
      if (!run(*effects[0], left, channels[1] + offset, n))
        return false;
      continue;
    }
    std::memcpy(scratch.data(), left, bytes);
    if (!run(*effects[0], left, scratch.data(), n))
      return false;
    if (split) {
      float* right = channels[1] + offset;
      std::memcpy(scratch.data(), right, bytes);
      if (!run(*effects[1], right, scratch.data(), n))
        return false;
    }
  }
  return true;
}
