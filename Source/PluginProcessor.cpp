#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;

const juce::StringArray FractalCortexProcessor::functionParamIds {
    "rise", "fall", "curve", "strength", "spread", "osc", "shape", "rate", "focus", "bloom", "bend", "swell"
};

static juce::StringArray noteNames()
{
    juce::StringArray s;
    for (int i = 0; i < cortex::kNumNotes; ++i) s.add (cortex::kNoteNames[i]);
    return s;
}

static juce::String msText (float v)
{
    if (v >= 1000.f) return juce::String (v / 1000.f, 2) + " s";
    if (v >= 100.f) return juce::String ((int) std::round (v)) + " ms";
    return juce::String (v, 1) + " ms";
}

juce::AudioProcessorValueTreeState::ParameterLayout FractalCortexProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto pct = [] (float v, int) { return juce::String ((int) std::round (v * 100.f)) + " %"; };
    auto spct = [] (float v, int) { const int x = (int) std::round (v * 100.f); return (x > 0 ? "+" : "") + juce::String (x) + " %"; };
    auto ms = [] (float v, int) { return msText (v); };
    auto attr = [] (std::function<juce::String (float, int)> f) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction (std::move (f)); };
    auto range = [] (float a, float b, float centre) { juce::NormalisableRange<float> r (a, b); r.setSkewForCentre (centre); return r; };

    // WEB
    p.push_back (std::make_unique<APF> (juce::ParameterID { "web", 1 }, "Web", juce::NormalisableRange<float> (0.f, 1.f), 0.5f,
        attr ([] (float v, int) {
            const int x = (int) std::round (v * 100.f);
            return juce::String (v < 0.34f ? "ISOLATED " : v < 0.67f ? "RING " : "ENTANGLED ") + juce::String (x);
        })));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "size", 1 }, "Size", range (5.f, 2000.f, 150.f), 250.f, attr (ms)));
    p.push_back (std::make_unique<APB> (juce::ParameterID { "sizeSync", 1 }, "Size Sync", false));
    p.push_back (std::make_unique<APC> (juce::ParameterID { "sizeNote", 1 }, "Size Note", noteNames(), 8));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "decay", 1 }, "Decay", juce::NormalisableRange<float> (0.f, 1.f), 0.5f,
        attr ([] (float v, int) { return v > 0.9f ? "SELF " + juce::String (v, 2) : juce::String (v, 2); })));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "diffuse", 1 }, "Diffuse", juce::NormalisableRange<float> (0.f, 1.f), 0.3f, attr (pct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "color", 1 }, "Color", juce::NormalisableRange<float> (-1.f, 1.f), 0.f,
        attr ([] (float v, int) {
            const int x = (int) std::round (std::abs (v) * 100.f);
            return x == 0 ? juce::String ("NEUTRAL") : (v < 0 ? "DARK " : "BRIGHT ") + juce::String (x);
        })));
    // STEREO
    p.push_back (std::make_unique<APF> (juce::ParameterID { "couple", 1 }, "Couple", juce::NormalisableRange<float> (0.f, 1.f), 0.5f, attr (pct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "skew", 1 }, "Skew", juce::NormalisableRange<float> (-1.f, 1.f), 0.f, attr (spct)));
    // FUNCTIONS
    p.push_back (std::make_unique<APF> (juce::ParameterID { "rise", 1 }, "Rise", range (0.1f, 2000.f, 60.f), 8.f, attr (ms)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "fall", 1 }, "Fall", range (5.f, 10000.f, 700.f), 900.f, attr (ms)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "curve", 1 }, "Curve", juce::NormalisableRange<float> (-1.f, 1.f), 0.f, attr (spct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "strength", 1 }, "Strength", juce::NormalisableRange<float> (0.f, 1.f), 1.f, attr (pct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "spread", 1 }, "Spread", juce::NormalisableRange<float> (-1.f, 1.f), 0.3f, attr (spct)));
    p.push_back (std::make_unique<API> (juce::ParameterID { "span", 1 }, "Span", 1, 8, 1,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return "STEP +" + juce::String (v); })));
    p.push_back (std::make_unique<APC> (juce::ParameterID { "trigger", 1 }, "Trigger", juce::StringArray { "INPUT", "CLOCK", "BOTH", "HAND" }, 0));
    p.push_back (std::make_unique<APC> (juce::ParameterID { "clockNote", 1 }, "Clock", noteNames(), 8));
    p.push_back (std::make_unique<APC> (juce::ParameterID { "mode", 1 }, "Mode", juce::StringArray { "INDEX", "ROUND", "PARALLEL", "CASCADE", "CYCLE" }, 1));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "sense", 1 }, "Sense", juce::NormalisableRange<float> (0.f, 1.f), 0.7f, attr (pct)));
    // TOUCH
    p.push_back (std::make_unique<APF> (juce::ParameterID { "focus", 1 }, "Focus", juce::NormalisableRange<float> (0.f, 1.f), 0.5f, attr (pct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "bloom", 1 }, "Bloom", juce::NormalisableRange<float> (-1.f, 1.f), 0.5f,
        attr ([] (float v, int) { const int x = (int) std::round (v * 100.f); return x < 0 ? "GATE " + juce::String (-x) + " %" : "+" + juce::String (x) + " %"; })));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "bend", 1 }, "Bend", juce::NormalisableRange<float> (-12.f, 12.f), 0.f,
        attr ([] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st"; })));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "osc", 1 }, "Osc", juce::NormalisableRange<float> (0.f, 1.f), 0.f, attr (pct)));
    p.push_back (std::make_unique<APC> (juce::ParameterID { "shape", 1 }, "Shape", juce::StringArray { "RAMP", "TRI", "STEP", "DRIFT" }, 1));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "rate", 1 }, "Rate", range (0.01f, 2000.f, 4.f), 0.5f,
        attr ([] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz" : v >= 10.f ? juce::String (v, 1) + " Hz" : juce::String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "swell", 1 }, "Swell", juce::NormalisableRange<float> (0.f, 1.f), 0.5f, attr (pct)));
    // OUTPUT
    p.push_back (std::make_unique<APF> (juce::ParameterID { "mix", 1 }, "Mix", juce::NormalisableRange<float> (0.f, 1.f), 0.3f, attr (pct)));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "output", 1 }, "Output", juce::NormalisableRange<float> (-24.f, 12.f), 0.f,
        attr ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    // PLAY
    p.push_back (std::make_unique<APB> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    p.push_back (std::make_unique<APB> (juce::ParameterID { "thru", 1 }, "Functions Thru", false));
    p.push_back (std::make_unique<APB> (juce::ParameterID { "fire", 1 }, "Fire", false));
    return { p.begin(), p.end() };
}

FractalCortexProcessor::FractalCortexProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FractalCortex", createLayout())
{
}

bool FractalCortexProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void FractalCortexProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void FractalCortexProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        if (ch > 1) buffer.clear (ch, 0, n);

    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto i = [this] (const char* id) { return (int) std::round (apvts.getRawParameterValue (id)->load()); };

    cortex::Params p;
    p.web = v ("web"); p.sizeMs = v ("size"); p.sizeSync = v ("sizeSync") > 0.5f; p.sizeNote = i ("sizeNote");
    p.decay = v ("decay"); p.diffuse = v ("diffuse"); p.color = v ("color");
    p.couple = v ("couple"); p.skew = v ("skew");
    p.riseMs = v ("rise"); p.fallMs = v ("fall"); p.curve = v ("curve"); p.strength = v ("strength"); p.spread = v ("spread");
    p.span = i ("span"); p.trigger = i ("trigger"); p.clockNote = i ("clockNote"); p.mode = i ("mode"); p.sense = v ("sense");
    p.focus = v ("focus"); p.bloom = v ("bloom"); p.bendSt = v ("bend"); p.osc = v ("osc"); p.shape = i ("shape");
    p.rateHz = v ("rate"); p.swell = v ("swell");
    p.mix = v ("mix"); p.outDb = v ("output");
    p.freeze = v ("freeze") > 0.5f; p.thru = v ("thru") > 0.5f;

    const bool fireNow = v ("fire") > 0.5f;
    if (fireNow && ! lastFireState) engine.triggerRequest = true;
    lastFireState = fireNow;

    cortex::Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.ppqValid = true; }
            t.playing = pos->getIsPlaying();
        }
    lastBpm = t.bpm;

    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, p, t);
}

juce::AudioProcessorEditor* FractalCortexProcessor::createEditor() { return new FractalCortexEditor (*this); }

void FractalCortexProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void FractalCortexProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPresetName = tree.getProperty ("presetName", "Init").toString();
            apvts.replaceState (tree);
        }
}

// ------------------------------------------------------------------ presets
namespace
{
struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
// choice/int values are given as index; trigger: 0 INPUT 1 CLOCK 2 BOTH 3 HAND; mode: 0 INDEX 1 ROUND 2 PARALLEL 3 CASCADE 4 CYCLE
// notes: 5 = 1/16, 8 = 1/8, 10 = 1/8D, 11 = 1/4 ; shape: 0 RAMP 1 TRI 2 STEP 3 DRIFT
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list {
        { "Init", {} },
        { "Dotted Spiral", { { "web", 0.5f }, { "sizeSync", 1 }, { "sizeNote", 10 }, { "decay", 0.55f }, { "diffuse", 0.1f }, { "color", -0.2f },
                             { "trigger", 1 }, { "clockNote", 8 }, { "mode", 1 }, { "fall", 600 }, { "focus", 0.6f }, { "bloom", 0.4f }, { "swell", 0.5f } } },
        { "Cortex Hall", { { "web", 1.f }, { "size", 90 }, { "decay", 0.82f }, { "diffuse", 0.75f }, { "color", -0.3f }, { "couple", 1.f },
                           { "trigger", 3 }, { "focus", 0.f }, { "bloom", 0.f }, { "swell", 0.f }, { "osc", 0.1f }, { "shape", 3 }, { "rate", 0.3f },
                           { "bend", 0.2f }, { "mix", 0.35f } } },
        { "Kick Chamber", { { "web", 0.7f }, { "size", 74 }, { "decay", 0.6f }, { "diffuse", 0.55f }, { "color", -0.2f }, { "trigger", 0 },
                            { "sense", 0.7f }, { "rise", 8 }, { "fall", 900 }, { "mode", 1 }, { "focus", 1.f }, { "bloom", 0.8f }, { "swell", 0.8f } } },
        { "Titan Shimmer", { { "web", 0.9f }, { "size", 140 }, { "decay", 0.85f }, { "diffuse", 0.6f }, { "color", 0.5f }, { "bend", 12 },
                             { "rise", 300 }, { "fall", 2500 }, { "trigger", 0 }, { "mode", 1 }, { "focus", 0.4f }, { "bloom", 0.6f },
                             { "swell", 0.5f }, { "mix", 0.35f } } },
        { "Rust Tape Swoops", { { "web", 0.45f }, { "size", 380 }, { "decay", 0.65f }, { "diffuse", 0.15f }, { "color", -0.45f }, { "bend", -5 },
                                { "rise", 40 }, { "fall", 1200 }, { "curve", 0.4f }, { "trigger", 0 }, { "mode", 1 }, { "focus", 0.7f },
                                { "bloom", 0.5f }, { "swell", 0.6f }, { "osc", 0.15f }, { "shape", 3 }, { "rate", 0.4f } } },
        { "Cascade Sixteenths", { { "web", 0.55f }, { "sizeSync", 1 }, { "sizeNote", 5 }, { "decay", 0.5f }, { "diffuse", 0.2f }, { "trigger", 1 },
                                  { "clockNote", 11 }, { "mode", 3 }, { "rise", 5 }, { "fall", 120 }, { "focus", 1.f }, { "bloom", 0.3f },
                                  { "swell", 0.9f }, { "mix", 0.35f } } },
        { "Copper Dub", { { "web", 0.3f }, { "sizeSync", 1 }, { "sizeNote", 10 }, { "decay", 0.78f }, { "diffuse", 0.1f }, { "color", -0.6f },
                          { "trigger", 1 }, { "clockNote", 8 }, { "mode", 2 }, { "focus", 0.8f }, { "bloom", -0.3f }, { "swell", 0.7f }, { "mix", 0.35f } } },
        { "Oxide Drift", { { "web", 0.75f }, { "size", 600 }, { "decay", 0.8f }, { "diffuse", 0.5f }, { "mode", 4 }, { "trigger", 3 },
                           { "rise", 900 }, { "fall", 2500 }, { "osc", 0.4f }, { "shape", 3 }, { "rate", 0.15f }, { "bend", 1.5f },
                           { "focus", 0.5f }, { "bloom", 0.6f }, { "swell", 0.5f }, { "spread", 0.8f }, { "mix", 0.4f } } },
        { "Split Stereo", { { "couple", 0.f }, { "skew", 0.7f }, { "web", 0.5f }, { "size", 220 }, { "decay", 0.6f }, { "trigger", 0 },
                            { "mode", 1 }, { "focus", 0.6f } } },
        { "Radio Chatter", { { "color", 0.85f }, { "web", 0.4f }, { "size", 45 }, { "decay", 0.6f }, { "diffuse", 0.2f }, { "osc", 0.5f },
                             { "shape", 2 }, { "rate", 800 }, { "bend", 3 }, { "mode", 1 }, { "trigger", 0 }, { "focus", 1.f },
                             { "swell", 1.f }, { "rise", 2 }, { "fall", 250 } } },
        { "Iron Drone", { { "decay", 0.96f }, { "web", 0.85f }, { "size", 160 }, { "diffuse", 0.7f }, { "color", -0.4f }, { "trigger", 3 },
                          { "mode", 4 }, { "rise", 2000 }, { "fall", 6000 }, { "osc", 0.3f }, { "shape", 3 }, { "rate", 0.08f },
                          { "bend", 0.3f }, { "focus", 0.3f }, { "bloom", 0.5f }, { "swell", 0.3f }, { "mix", 0.5f } } },
    };
    return list;
}
} // namespace

juce::File FractalCortexProcessor::getPresetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalCortex").getChildFile ("Presets");
    f.createDirectory();
    return f;
}

std::vector<FractalCortexProcessor::PresetEntry> FractalCortexProcessor::getPresetList() const
{
    std::vector<PresetEntry> list;
    const auto& fp = factoryPresets();
    for (int k = 0; k < (int) fp.size(); ++k) list.push_back ({ fp[(size_t) k].name, true, k, {} });
    auto files = getPresetFolder().findChildFiles (juce::File::findFiles, false, "*.fcxpreset");
    files.sort();
    for (auto& f : files) list.push_back ({ f.getFileNameWithoutExtension(), false, -1, f });
    return list;
}

void FractalCortexProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* prm = apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

void FractalCortexProcessor::resetAllToDefault()
{
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (r->getParameterID() != "freeze" && r->getParameterID() != "fire")
                r->setValueNotifyingHost (r->getDefaultValue());
}

void FractalCortexProcessor::loadPreset (const PresetEntry& e)
{
    if (e.factory)
    {
        resetAllToDefault();
        for (auto& kv : factoryPresets()[(size_t) e.factoryIndex].values) setParam (kv.first, kv.second);
    }
    else if (auto xml = juce::XmlDocument::parse (e.file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        for (auto* prm : getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const auto id = r->getParameterID();
                if (id == "fire" || id == "freeze") continue;
                for (int c = 0; c < tree.getNumChildren(); ++c)
                {
                    auto child = tree.getChild (c);
                    if (child.getProperty ("id").toString() == id)
                        r->setValueNotifyingHost (r->convertTo0to1 ((float) child.getProperty ("value")));
                }
            }
    }
    currentPresetName = e.name;
    undoStack.clear();
}

bool FractalCortexProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        if (xml->writeTo (getPresetFolder().getChildFile (name + ".fcxpreset")))
        {
            currentPresetName = name;
            return true;
        }
    return false;
}

bool FractalCortexProcessor::deleteUserPreset (const juce::String& name)
{
    auto f = getPresetFolder().getChildFile (name + ".fcxpreset");
    return f.existsAsFile() && f.moveToTrash();
}

// ------------------------------------------------------------------ randomize / mutate / undo
void FractalCortexProcessor::pushUndo()
{
    std::vector<std::pair<juce::String, float>> snap;
    for (auto& id : functionParamIds)
        snap.push_back ({ id, apvts.getRawParameterValue (id)->load() });
    undoStack.push_back (std::move (snap));
    if (undoStack.size() > 32) undoStack.erase (undoStack.begin());
}

bool FractalCortexProcessor::undoLast()
{
    if (undoStack.empty()) return false;
    for (auto& kv : undoStack.back()) setParam (kv.first, kv.second);
    undoStack.pop_back();
    return true;
}

void FractalCortexProcessor::randomizeFunctions()
{
    pushUndo();
    for (auto& id : functionParamIds)
        if (auto* prm = apvts.getParameter (id))
        {
            float x = random.nextFloat();
            if (id == "bend") x = 0.5f + (x - 0.5f) * (random.nextFloat() < 0.6f ? 0.25f : 1.f); // mostly gentle bends
            if (id == "osc")  x = x * x * 0.8f;                                                       // oscillation used sparingly
            if (id == "rate") x = x * 0.8f;
            prm->setValueNotifyingHost (x);
        }
}

void FractalCortexProcessor::mutateFunctions()
{
    pushUndo();
    for (auto& id : functionParamIds)
        if (auto* prm = apvts.getParameter (id))
        {
            if (id == "shape") { if (random.nextFloat() < 0.15f) prm->setValueNotifyingHost (random.nextFloat()); continue; }
            const float x = juce::jlimit (0.f, 1.f, prm->getValue() + (random.nextFloat() - 0.5f) * 0.16f);
            prm->setValueNotifyingHost (x);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FractalCortexProcessor(); }
