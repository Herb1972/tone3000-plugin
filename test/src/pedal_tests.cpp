// Pedal tests
//
// A pedal block runs a JSFX file (PedalEngine.h) where a NAM or IR engine
// sits. Pinned here:
//
//   - the file's own words become the control table: ranges, units, knob law,
//     choices, hidden sliders left out, default mix and colour,
//   - files that can't run are refused with a reason, at load,
//   - the shipped pedals (resources/pedals) sound like the C++ effects they
//     were ported from (test/reference/effects, kept for this alone), at 1x
//     and 4x, and stay finite at both ends of every control,
//   - one channel, two channels and dual mono; a fresh start after a bypass;
//     an infinite output reported instead of passed on,
//   - in the chain: values clamp, survive a saved state, undo, duplicate and
//     paste, and start over when the tone is swapped.
#include "PedalEngine.h"
#include "Processor.h"
#include "chain_test_helpers.h"
#include "test_helpers.h"

#include "../reference/effects/Chorus.h"
#include "../reference/effects/Delay.h"
#include "../reference/effects/Flanger.h"
#include "../reference/effects/Phaser.h"
#include "../reference/effects/Reverb.h"
#include "../reference/effects/Tremolo.h"

#include <gtest/gtest.h>

#include <cmath>

namespace {

constexpr int kBlock = 128;

juce::File shippedPedal(const juce::String& name) {
  return juce::File(T3K_TEST_FILES_DIR)
      .getParentDirectory()
      .getSiblingFile("resources")
      .getChildFile("pedals")
      .getChildFile(name + ".jsfx");
}

std::unique_ptr<PedalEngine> compile(const juce::String& text, juce::String* why = nullptr) {
  juce::String error;
  auto engine = PedalEngine::create(text.toRawUTF8(), text.getNumBytesAsUTF8(), error);
  EXPECT_EQ(engine == nullptr, error.isNotEmpty());
  if (why != nullptr)
    *why = error;
  return engine;
}

std::unique_ptr<PedalEngine> load(const juce::String& name) {
  auto engine = compile(shippedPedal(name).loadFileAsString());
  EXPECT_NE(engine, nullptr) << name;
  return engine;
}

using Stereo = juce::AudioBuffer<float>;

Stereo stereoNoise(int frames) {
  Stereo b(2, frames);
  const auto l = makeNoise(frames, 11, 0.3f), r = makeNoise(frames, 12, 0.3f);
  b.copyFrom(0, 0, l.data(), frames);
  b.copyFrom(1, 0, r.data(), frames);
  return b;
}

bool runPedal(PedalEngine& pedal, Stereo& audio, bool dualMono = false) {
  for (int at = 0; at < audio.getNumSamples(); at += kBlock) {
    float* ch[2] = {audio.getWritePointer(0) + at,
                    audio.getNumChannels() > 1 ? audio.getWritePointer(1) + at : nullptr};
    if (!pedal.process(ch, audio.getNumChannels(), std::min(kBlock, audio.getNumSamples() - at), dualMono))
      return false;
  }
  return true;
}

// RMS of the difference relative to the reference, in dB.
double errorDb(const Stereo& got, const Stereo& want) {
  double diff = 0.0, ref = 0.0;
  for (int ch = 0; ch < want.getNumChannels(); ++ch)
    for (int i = 0; i < want.getNumSamples(); ++i) {
      const double w = want.getSample(ch, i), d = got.getSample(ch, i) - w;
      diff += d * d;
      ref += w * w;
    }
  return 10.0 * std::log10(std::max(diff, 1e-30) / std::max(ref, 1e-30));
}

// A tiny effect for engine tests.
const char* const kGainPedal =
    "desc:Test Gain\n"
    "//t3k: mix=40 color=#AB12ef\n"
    "slider1:1<0,2,0.1>Gain (dB)\n"
    "slider2:100<10,1000,1:log>Speed (Hz) (0=off)\n"
    "slider3:1<0,2,1{Low,Mid,High}>Mode\n"
    "slider4:0<0,1>-Internal\n"
    "@slider\ng = slider1;\n"
    "@sample\nspl0 *= g;\nspl1 *= g;\n";

const PedalParam* paramOf(const PedalEngine& e, const char* id) {
  const int i = e.paramIndex(id);
  return i < 0 ? nullptr : &e.params()[static_cast<size_t>(i)];
}

// The pedal block of a mono chain, and its control values.
juce::var pedalRow(const juce::var& state) {
  if (const auto* lane = state["chain"].getArray())
    for (const auto& item : *lane)
      if (item["tone"]["format"].toString() == "jsfx")
        return item;
  return {};
}

double valueOf(const juce::var& row, const juce::String& id) {
  if (const auto* params = row["params"]["pedal"].getArray())
    for (const auto& p : *params)
      if (p["id"].toString() == id)
        return p["value"];
  return std::nan("");
}

bool settled(TONE3000Processor& proc) {
  for (int i = 0; i < 1000; ++i) {
    bool busy = false;
    const juce::var state = proc.getChainState(-1);
    for (const auto& item : *state["chain"].getArray())
      busy = busy || static_cast<bool>(item["modelLoading"]);
    if (!busy)
      return true;
    juce::Thread::sleep(10);
  }
  return false;
}

std::string addPedal(TONE3000Processor& proc, const juce::String& name) {
  const juce::var res = proc.loadLocalTonePath(shippedPedal(name));
  EXPECT_EQ(res["error"].toString(), juce::String());
  EXPECT_TRUE(settled(proc));
  return res["blockId"].toString().toStdString();
}

}  // namespace

TEST(PedalEngineTest, ReadsTheControlTable) {
  const auto e = compile(kGainPedal);
  ASSERT_NE(e, nullptr);
  EXPECT_EQ(e->info().name, "Test Gain");
  EXPECT_FLOAT_EQ(e->info().defaultMix, 0.4f);
  EXPECT_EQ(e->info().colour, "#ab12ef");
  ASSERT_EQ(e->params().size(), 3u) << "the hidden slider is not a control";

  const auto* gain = paramOf(*e, "slider1");
  ASSERT_NE(gain, nullptr);
  EXPECT_EQ(gain->label, "Gain");
  EXPECT_EQ(gain->unit, "dB");
  EXPECT_DOUBLE_EQ(gain->max, 2.0);
  EXPECT_DOUBLE_EQ(gain->step, 0.1);
  EXPECT_EQ(gain->shape, 0);

  const auto* speed = paramOf(*e, "slider2");
  ASSERT_NE(speed, nullptr);
  EXPECT_EQ(speed->label, "Speed (Hz) (0=off)");
  EXPECT_EQ(speed->unit, "");
  EXPECT_EQ(speed->shape, 1);

  const auto* mode = paramOf(*e, "slider3");
  ASSERT_NE(mode, nullptr);
  EXPECT_EQ(mode->choices.joinIntoString("|"), "Low|Mid|High");
}

TEST(PedalEngineTest, RefusesWhatItCannotRun) {
  juce::String why;
  EXPECT_EQ(compile("just some text", &why), nullptr);
  EXPECT_TRUE(why.contains("not a JSFX")) << why;
  EXPECT_EQ(compile("desc:X\nimport lib.jsfx-inc\n@sample\nspl0=0;\n", &why), nullptr);
  EXPECT_TRUE(why.contains("imports")) << why;
  // The line in the message is the author's line 5.
  EXPECT_EQ(compile("desc:X\n\n@sample\na = 1;\nb = nosuchfunction(1);\n", &why), nullptr);
  EXPECT_TRUE(why.contains("@sample") && why.contains("5:")) << why;
}

TEST(PedalEngineTest, ValuesClampAndApply) {
  const auto e = compile(kGainPedal);
  ASSERT_NE(e, nullptr);
  e->prepare(48000.0, kBlock);
  e->setParam(0, 99.0);
  EXPECT_DOUBLE_EQ(e->getParam(0), 2.0);
  e->setParam(0, std::nan(""));
  EXPECT_DOUBLE_EQ(e->getParam(0), 2.0);
  e->setParam(17, 1.0);  // no such control

  auto audio = stereoNoise(kBlock);
  const auto in = audio;
  ASSERT_TRUE(runPedal(*e, audio));
  for (int i = 0; i < kBlock; ++i)
    ASSERT_NEAR(audio.getSample(1, i), 2.0f * in.getSample(1, i), 1e-6);
}

// EEL2 turns NaN and Inf into 0 whenever it stores a value, so what can still
// get out is a number too big for a float.
TEST(PedalEngineTest, ReportsAnOutputThatIsNoNumber) {
  const auto e = compile("desc:X\n@sample\nspl0 = 10 ^ 300;\n");
  ASSERT_NE(e, nullptr);
  e->prepare(48000.0, kBlock);
  auto audio = stereoNoise(kBlock);
  EXPECT_FALSE(runPedal(*e, audio));
}

// The right channel of a dual-mono rig is an instrument of its own: nothing
// of the left one may reach it, though a reverb mixes its inputs.
TEST(PedalEngineTest, DualMonoKeepsTheChannelsApart) {
  const auto e = load("reverb");
  e->prepare(48000.0, kBlock);
  auto audio = stereoNoise(48000);
  audio.clear(1, 0, audio.getNumSamples());
  ASSERT_TRUE(runPedal(*e, audio, true));
  EXPECT_GT(audio.getMagnitude(0, 0, audio.getNumSamples()), 0.001f);
  EXPECT_LT(audio.getMagnitude(1, 0, audio.getNumSamples()), 1e-6f);
}

TEST(PedalEngineTest, OneChannelMatchesTheLeftOfTwoEqualOnes) {
  for (const char* name : {"chorus", "reverb", "delay"}) {
    const auto a = load(name), b = load(name);
    a->prepare(48000.0, kBlock);
    b->prepare(48000.0, kBlock);
    auto two = stereoNoise(24000);
    two.copyFrom(1, 0, two, 0, 0, 24000);
    Stereo one(1, 24000);
    one.copyFrom(0, 0, two, 0, 0, 24000);
    ASSERT_TRUE(runPedal(*a, two));
    ASSERT_TRUE(runPedal(*b, one));
    for (int i = 0; i < 24000; ++i)
      ASSERT_FLOAT_EQ(one.getSample(0, i), two.getSample(0, i)) << name << " @ " << i;
  }
}

TEST(PedalEngineTest, BypassForgetsTheTail) {
  for (const char* name : {"reverb", "delay", "chorus", "flanger", "phaser"}) {
    const auto e = load(name);
    e->prepare(48000.0, kBlock);
    auto audio = stereoNoise(48000);
    ASSERT_TRUE(runPedal(*e, audio));
    e->markIdle();
    Stereo silence(2, 48000);
    silence.clear();
    ASSERT_TRUE(runPedal(*e, silence));
    EXPECT_LT(silence.getMagnitude(0, silence.getNumSamples()), 1e-6f) << name;
  }
}

TEST(ShippedPedalsTest, SoundLikeTheirCppOriginals) {
  struct Case {
    const char* file;
    std::unique_ptr<EffectProcessor> reference;
  };
  std::vector<Case> cases;
  cases.push_back({"chorus", std::make_unique<Chorus>()});
  cases.push_back({"reverb", std::make_unique<Reverb>()});
  cases.push_back({"delay", std::make_unique<Delay>()});
  cases.push_back({"flanger", std::make_unique<Flanger>()});
  cases.push_back({"phaser", std::make_unique<Phaser>()});
  cases.push_back({"tremolo", std::make_unique<Tremolo>()});

  for (auto& c : cases) {
    const auto pedal = load(c.file);
    ASSERT_NE(pedal, nullptr);
    EXPECT_NEAR(pedal->info().defaultMix, c.reference->defaultMix(), 1e-6) << c.file;
    const auto& specs = c.reference->specs();
    ASSERT_GE(pedal->params().size(), specs.size()) << c.file;
    for (size_t i = 0; i < specs.size(); ++i) {
      const auto& p = pedal->params()[i];
      EXPECT_EQ(p.label, juce::String(specs[i].label)) << c.file;
      EXPECT_EQ(p.unit, juce::String::fromUTF8(specs[i].unit)) << c.file;
      EXPECT_NEAR(p.min, specs[i].min, 1e-6) << c.file << " " << p.label;
      EXPECT_NEAR(p.max, specs[i].max, 1e-6) << c.file << " " << p.label;
      EXPECT_NEAR(p.def, specs[i].def, 1e-6) << c.file << " " << p.label;
      EXPECT_EQ(p.shape == 1, specs[i].scale == EffectParamScale::Log) << c.file << " " << p.label;
    }
    for (const double rate : {48000.0, 192000.0}) {
      c.reference->resetParamsToDefault();
      c.reference->prepare(rate, kBlock);
      pedal->prepare(rate, kBlock);
      auto want = stereoNoise(static_cast<int>(rate / 2));
      auto got = want;
      c.reference->process(want, 2, want.getNumSamples());
      ASSERT_TRUE(runPedal(*pedal, got));
      const double err = errorDb(got, want);
      std::cout << "  " << c.file << " @ " << rate << ": " << err << " dB\n";
      EXPECT_LT(err, -80.0) << c.file << " @ " << rate;
    }
  }
}

TEST(ShippedPedalsTest, StayFiniteAtTheEndsOfEveryControl) {
  for (const auto& file :
       shippedPedal("x").getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.jsfx")) {
    const auto e = load(file.getFileNameWithoutExtension());
    ASSERT_NE(e, nullptr);
    for (const double rate : {48000.0, 192000.0}) {
      e->resetParamsToDefault();
      e->prepare(rate, kBlock);
      for (size_t i = 0; i <= e->params().size() * 2; ++i) {
        // Each control at each end, then all of them at the top together.
        e->resetParamsToDefault();
        if (i < e->params().size() * 2)
          e->setParam(static_cast<int>(i / 2), i % 2 ? e->params()[i / 2].max : e->params()[i / 2].min);
        else
          for (size_t p = 0; p < e->params().size(); ++p)
            e->setParam(static_cast<int>(p), e->params()[p].max);
        auto audio = stereoNoise(static_cast<int>(rate / 4));
        ASSERT_TRUE(runPedal(*e, audio)) << file.getFileName();
        EXPECT_LT(audio.getMagnitude(0, audio.getNumSamples()), 8.0f) << file.getFileName() << " " << i;
      }
    }
  }
}

TEST(PedalChainTest, LoadsWithItsOwnMixAndShipsItsControls) {
  ChainTestProcessor proc;
  addPedal(proc, "reverb");
  const juce::var row = pedalRow(proc.getChainState(-1));
  ASSERT_TRUE(row.isObject());
  EXPECT_TRUE(static_cast<bool>(row["loaded"]));
  EXPECT_EQ(row["tone"]["title"].toString(), "Reverb");
  EXPECT_EQ(row["tone"]["gear"].toString(), "pedal");
  EXPECT_EQ(row["tone"]["pedal_color"].toString(), "#3d8c7a");
  EXPECT_NEAR(static_cast<double>(row["params"]["mix"]), 0.3, 1e-6);
  EXPECT_DOUBLE_EQ(valueOf(row, "slider1"), 50.0);
}

TEST(PedalChainTest, ReportsABrokenFile) {
  const juce::TemporaryFile temp(".jsfx");
  temp.getFile().replaceWithText("desc:Broken\n@sample\nspl0 = (;\n");
  ChainTestProcessor proc;
  EXPECT_TRUE(proc.loadLocalTonePath(temp.getFile())["error"].toString().contains("compile"));
}

TEST(PedalChainTest, ControlsClampAndUnknownOnesAreRefused) {
  ChainTestProcessor proc;
  const auto id = addPedal(proc, "chorus");
  EXPECT_TRUE(proc.setBlockParam(id, "slider1", 500.0));
  EXPECT_FALSE(proc.setBlockParam(id, "slider77", 1.0));
  EXPECT_FALSE(proc.setBlockParam(id, "slider1", std::nan("")));
  EXPECT_DOUBLE_EQ(valueOf(pedalRow(proc.getChainState(-1)), "slider1"), 10.0);
}

TEST(PedalChainTest, ControlsSurviveStateUndoAndCopies) {
  ChainTestProcessor proc;
  const auto id = addPedal(proc, "chorus");
  ASSERT_TRUE(proc.setBlockParam(id, "slider2", 7.5));

  juce::MemoryBlock saved;
  proc.getStateInformation(saved);
  ChainTestProcessor reopened;
  reopened.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
  ASSERT_TRUE(settled(reopened));
  const juce::var row = pedalRow(reopened.getChainState(-1));
  EXPECT_TRUE(static_cast<bool>(row["loaded"]));
  EXPECT_DOUBLE_EQ(valueOf(row, "slider2"), 7.5);
  EXPECT_DOUBLE_EQ(valueOf(row, "slider1"), 0.8);

  ASSERT_TRUE(proc.copyChainBlock(id));
  const auto pasted = proc.pasteChainBlock("left", 3);
  ASSERT_FALSE(pasted.empty());
  ASSERT_TRUE(settled(proc));
  const juce::var state = proc.getChainState(-1);
  for (const auto& item : *state["chain"].getArray())
    if (item["blockId"].toString() == juce::String(pasted)) {
      EXPECT_DOUBLE_EQ(valueOf(item, "slider2"), 7.5);
    }

  ASSERT_TRUE(proc.undoChain());  // the paste
  ASSERT_TRUE(proc.undoChain());  // the knob
  ASSERT_TRUE(settled(proc));
  EXPECT_DOUBLE_EQ(valueOf(pedalRow(proc.getChainState(-1)), "slider2"), 3.0);
  ASSERT_TRUE(proc.redoChain());
  ASSERT_TRUE(settled(proc));
  EXPECT_DOUBLE_EQ(valueOf(pedalRow(proc.getChainState(-1)), "slider2"), 7.5);
}

TEST(PedalChainTest, ASwapStartsTheControlsAndMixOver) {
  ChainTestProcessor proc;
  const auto id = addPedal(proc, "chorus");
  ASSERT_TRUE(proc.setBlockParam(id, "slider2", 9.0));
  proc.loadLocalTonePath(shippedPedal("reverb"), id);
  ASSERT_TRUE(settled(proc));
  juce::var row = pedalRow(proc.getChainState(-1));
  EXPECT_EQ(row["tone"]["title"].toString(), "Reverb");
  EXPECT_DOUBLE_EQ(valueOf(row, "slider2"), 50.0);
  EXPECT_NEAR(static_cast<double>(row["params"]["mix"]), 0.3, 1e-6);

  // An auditioned tone in its place, cancelled: the pedal is back as it was.
  ASSERT_TRUE(proc.setBlockParam(id, "slider2", 20.0));
  ASSERT_TRUE(proc.setBlockParam(id, "mix", 0.45));
  const juce::String ir = "{\"id\":9,\"title\":\"A\",\"format\":\"ir\",\"models\":[{\"id\":90,\"name\":\"c\",\"model_url\":" +
                          juce::JSON::toString(juce::var(juce::URL(testFile("cab-ir-test-2.wav")).toString(false))) + "}]}";
  ASSERT_TRUE(proc.beginAudition(ir, id));
  ASSERT_TRUE(settled(proc));
  ASSERT_TRUE(proc.cancelAudition());
  ASSERT_TRUE(settled(proc));
  row = pedalRow(proc.getChainState(-1));
  EXPECT_DOUBLE_EQ(valueOf(row, "slider2"), 20.0);
  EXPECT_NEAR(static_cast<double>(row["params"]["mix"]), 0.45, 1e-6);

  // An amp in a reverb's place plays at full mix, not at the reverb's 45 %.
  proc.loadLocalTonePath(testFile("a2-amp-test.nam"), id);
  ASSERT_TRUE(settled(proc));
  const juce::var state = proc.getChainState(-1);
  for (const auto& item : *state["chain"].getArray())
    if (item["blockId"].toString() == juce::String(id)) {
      EXPECT_NEAR(static_cast<double>(item["params"]["mix"]), 1.0, 1e-6);
    }
}

// The audio path end to end: a tremolo at full depth carves its dips into
// the chain's output, on both channels, and the pedal counts as stereo.
TEST(PedalChainTest, PlaysInTheChain) {
  ChainTestProcessor proc;
  proc.setPlayConfigDetails(2, 2, 48000.0, kBlock);
  proc.prepareToPlay(48000.0, kBlock);
  const auto id = addPedal(proc, "tremolo");
  ASSERT_TRUE(proc.setBlockParam(id, "slider2", 100.0));
  ASSERT_TRUE(proc.setBlockParam(id, "slider1", 10.0));
  float low = 1.0f, high = 0.0f;
  juce::MidiBuffer midi;
  int n = 0;
  for (int b = 0; b < 750; ++b) {
    Stereo buffer(2, kBlock);
    for (int i = 0; i < kBlock; ++i, ++n)
      for (int ch = 0; ch < 2; ++ch)
        buffer.setSample(ch, i, 0.2f * std::sin(2.0f * juce::MathConstants<float>::pi * 1500.0f * static_cast<float>(n) / 48000.0f));
    proc.processBlock(buffer, midi);
    if (b < 300)
      continue;
    const float level = buffer.getMagnitude(1, 0, kBlock);
    low = std::min(low, level);
    high = std::max(high, level);
  }
  EXPECT_GT(high, 0.1f);
  EXPECT_LT(low, high * 0.05f);
  EXPECT_TRUE(static_cast<bool>(proc.getChainState(-1)["stereoIrActive"]));
}

// A pedal's presets belong to the pedal: saved from one block, offered by
// another, in another session; loading is one undo step.
TEST(PedalPresetTest, SaveLoadReplaceDelete) {
  const auto folder = TONE3000Processor::pedalsDir().getChildFile("Presets").getChildFile("Chorus");
  folder.deleteRecursively();
  {
    ChainTestProcessor proc;
    const auto id = addPedal(proc, "chorus");
    ASSERT_TRUE(proc.setBlockParam(id, "slider2", 7.5));
    ASSERT_TRUE(proc.setBlockParam(id, "mix", 0.6));
    EXPECT_FALSE(proc.savePedalPreset(id, "  "));
    EXPECT_TRUE(proc.savePedalPreset(id, "Wide / slow"));
    EXPECT_FALSE(proc.savePedalPreset("no-such-block", "X"));
  }
  ChainTestProcessor proc;
  const auto id = addPedal(proc, "chorus");
  auto list = proc.listPedalPresets(id);
  ASSERT_EQ(list.size(), 1);
  EXPECT_EQ(list[0]["name"].toString(), "Wide / slow");
  EXPECT_FALSE(static_cast<bool>(list[0]["active"]));

  ASSERT_TRUE(proc.setBlockParam(id, "slider1", 2.0));
  ASSERT_TRUE(proc.loadPedalPreset(id, "Wide / slow"));
  auto row = pedalRow(proc.getChainState(-1));
  EXPECT_DOUBLE_EQ(valueOf(row, "slider2"), 7.5);
  EXPECT_DOUBLE_EQ(valueOf(row, "slider1"), 0.8) << "controls the preset has at default go back";
  EXPECT_NEAR(static_cast<double>(row["params"]["mix"]), 0.6, 1e-6);
  EXPECT_TRUE(static_cast<bool>(proc.listPedalPresets(id)[0]["active"]));

  ASSERT_TRUE(proc.undoChain());
  ASSERT_TRUE(settled(proc));
  row = pedalRow(proc.getChainState(-1));
  EXPECT_DOUBLE_EQ(valueOf(row, "slider2"), 3.0);
  EXPECT_DOUBLE_EQ(valueOf(row, "slider1"), 2.0);

  // Same name, other case: replaced, not doubled.
  ASSERT_TRUE(proc.savePedalPreset(id, "wide / SLOW"));
  EXPECT_EQ(proc.listPedalPresets(id).size(), 1);
  EXPECT_TRUE(static_cast<bool>(proc.listPedalPresets(id)[0]["active"]));

  ASSERT_TRUE(proc.loadPedalPreset(id, {}));
  EXPECT_DOUBLE_EQ(valueOf(pedalRow(proc.getChainState(-1)), "slider1"), 0.8);
  EXPECT_FALSE(proc.loadPedalPreset(id, "unknown"));

  // Another pedal has presets of its own.
  proc.loadLocalTonePath(shippedPedal("flanger"), id);
  ASSERT_TRUE(settled(proc));
  EXPECT_EQ(proc.listPedalPresets(id).size(), 0);
  EXPECT_FALSE(proc.deletePedalPreset(id, "wide / SLOW"));
  proc.loadLocalTonePath(shippedPedal("chorus"), id);
  ASSERT_TRUE(settled(proc));
  EXPECT_TRUE(proc.deletePedalPreset(id, "wide / SLOW"));
  EXPECT_EQ(proc.listPedalPresets(id).size(), 0);
  folder.deleteRecursively();
}
