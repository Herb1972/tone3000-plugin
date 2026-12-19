// A pedal's own presets: the control values and Mix of one pedal block, by
// name, as opposed to the chain presets (PresetManager), which hold the whole
// rig. One small JSON file each, in "Pedals/Presets/<pedal>/": they belong to
// the pedal, so every block running it offers them, in any chain, and they
// can be copied to another machine along with the .jsfx files.
#include "PedalEngine.h"
#include "PresetFile.h"
#include "Processor.h"

#include <cmath>

namespace {
constexpr double kSameValue = 1e-6;
constexpr double kSameMix = 1e-4;  // Mix is a float normalised 0..1

juce::File presetDir(const juce::String& pedal) {
  return TONE3000Processor::pedalsDir().getChildFile("Presets").getChildFile(
      t3k::presetfile::sanitizeStem(pedal));
}

struct StoredPreset {
  juce::File file;
  juce::String name;
  juce::var data;
};

std::vector<StoredPreset> storedPresets(const juce::String& pedal) {
  std::vector<StoredPreset> out;
  for (const auto& file :
       presetDir(pedal).findChildFiles(juce::File::findFiles, false, "*.json")) {
    const auto data = juce::JSON::parse(file);
    const auto name = data["name"].toString();
    if (name.isNotEmpty() && data["values"].isObject())
      out.push_back({file, name, data});
  }
  std::sort(out.begin(), out.end(), [](const StoredPreset& a, const StoredPreset& b) {
    return a.name.compareNatural(b.name) < 0;
  });
  return out;
}

const StoredPreset* findPreset(const std::vector<StoredPreset>& presets, const juce::String& name) {
  for (const auto& preset : presets)
    if (preset.name.equalsIgnoreCase(name))
      return &preset;
  return nullptr;
}

// A control the preset doesn't know (the pedal has gained one since) is at
// its default.
double valueIn(const juce::var& data, const PedalParam& param) {
  const auto& stored = data["values"][juce::Identifier(param.id)];
  const double value = static_cast<double>(stored);
  return stored.isVoid() || !std::isfinite(value) ? param.def
                                                  : juce::jlimit(std::min(param.min, param.max),
                                                                 std::max(param.min, param.max), value);
}

float mixIn(const juce::var& data, const PedalEngine& pedal) {
  const auto& stored = data["mix"];
  const double mix = static_cast<double>(stored);
  return stored.isVoid() || !std::isfinite(mix)
             ? pedal.info().defaultMix
             : juce::jlimit(0.0f, 1.0f, static_cast<float>(mix));
}
}  // namespace

// The block when it runs a pedal that is settled (mid-swap, the engine is
// still the previous tone's). chainMutex held.
ChainBlock* TONE3000Processor::findPedalBlock(const std::string& blockId) {
  ChainBlock* block = findBlockById(blockId);
  return block != nullptr && block->type == ChainBlockType::PEDAL && block->pedalEngine != nullptr &&
                 !block->modelLoading
             ? block
             : nullptr;
}

juce::var TONE3000Processor::listPedalPresets(const std::string& blockId) {
  juce::String pedal;
  std::vector<std::pair<PedalParam, double>> values;
  float mix = 1.0f, defaultMix = 1.0f;
  {
    juce::ScopedLock lock(chainMutex);
    const ChainBlock* block = findPedalBlock(blockId);
    if (block == nullptr)
      return juce::Array<juce::var>();
    pedal = block->pedalEngine->info().name;
    defaultMix = block->pedalEngine->info().defaultMix;
    mix = block->mixNormalized;
    const auto& params = block->pedalEngine->params();
    for (size_t i = 0; i < params.size(); ++i)
      values.emplace_back(params[i], block->pedalEngine->getParam(static_cast<int>(i)));
  }

  // Files are read outside the lock. "active": what the controls stand at.
  juce::Array<juce::var> out;
  for (const auto& preset : storedPresets(pedal)) {
    const auto& storedMix = preset.data["mix"];
    bool active = std::abs((storedMix.isVoid() ? defaultMix : static_cast<float>(storedMix)) - mix) < kSameMix;
    for (const auto& [param, value] : values)
      active = active && std::abs(valueIn(preset.data, param) - value) < kSameValue;
    juce::DynamicObject::Ptr item = new juce::DynamicObject();
    item->setProperty("name", preset.name);
    item->setProperty("active", active);
    out.add(juce::var(item.get()));
  }
  return out;
}

bool TONE3000Processor::savePedalPreset(const std::string& blockId, const juce::String& rawName) {
  const auto name = rawName.trim();
  if (name.isEmpty())
    return false;
  juce::String pedal;
  juce::DynamicObject::Ptr data = new juce::DynamicObject(), values = new juce::DynamicObject();
  {
    juce::ScopedLock lock(chainMutex);
    const ChainBlock* block = findPedalBlock(blockId);
    if (block == nullptr)
      return false;
    pedal = block->pedalEngine->info().name;
    const auto& params = block->pedalEngine->params();
    for (size_t i = 0; i < params.size(); ++i)
      values->setProperty(params[i].id, block->pedalEngine->getParam(static_cast<int>(i)));
    data->setProperty("name", name);
    data->setProperty("pedal", pedal);
    data->setProperty("mix", static_cast<double>(block->mixNormalized));
    data->setProperty("values", juce::var(values.get()));
  }

  // Saving under a name that exists replaces it, as with chain presets.
  const auto presets = storedPresets(pedal);
  juce::File target;
  if (const auto* existing = findPreset(presets, name)) {
    target = existing->file;
  } else {
    if (!ensureWritableDir(presetDir(pedal)))
      return false;
    target = presetDir(pedal).getNonexistentChildFile(t3k::presetfile::sanitizeStem(name), ".json");
  }
  return target.replaceWithText(juce::JSON::toString(juce::var(data.get())));
}

bool TONE3000Processor::loadPedalPreset(const std::string& blockId, const juce::String& name) {
  juce::String pedal;
  {
    juce::ScopedLock lock(chainMutex);
    const ChainBlock* block = findPedalBlock(blockId);
    if (block == nullptr)
      return false;
    pedal = block->pedalEngine->info().name;
  }
  juce::var data;  // void = the pedal's defaults
  if (name.isNotEmpty()) {
    const auto presets = storedPresets(pedal);
    const auto* preset = findPreset(presets, name);
    if (preset == nullptr)
      return false;
    data = preset->data;
  }

  juce::ScopedLock lock(chainMutex);
  ChainBlock* block = findPedalBlock(blockId);
  if (block == nullptr || block->pedalEngine->info().name != pedal)
    return false;
  pushChainHistory();  // one step, however many controls move
  block->pedalValues.clear();
  for (const auto& param : block->pedalEngine->params())
    if (const double value = valueIn(data, param); !juce::exactlyEqual(value, param.def))
      block->pedalValues[param.id] = value;
  block->applyPedalValues();
  block->mixNormalized = mixIn(data, *block->pedalEngine);
  bumpChainRevision();
  return true;
}

bool TONE3000Processor::deletePedalPreset(const std::string& blockId, const juce::String& name) {
  juce::String pedal;
  {
    juce::ScopedLock lock(chainMutex);
    const ChainBlock* block = findPedalBlock(blockId);
    if (block == nullptr)
      return false;
    pedal = block->pedalEngine->info().name;
  }
  const auto presets = storedPresets(pedal);
  const auto* preset = findPreset(presets, name);
  return preset != nullptr && preset->file.deleteFile();
}
