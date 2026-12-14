#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "CortexEngine.h"

class FractalCortexProcessor : public juce::AudioProcessor
{
public:
    FractalCortexProcessor();
    ~FractalCortexProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FractalCortex"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return currentPresetName; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- presets
    struct PresetEntry { juce::String name; bool factory; int factoryIndex; juce::File file; };
    std::vector<PresetEntry> getPresetList() const;
    void loadPreset (const PresetEntry&);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    static juce::File getPresetFolder();
    juce::String currentPresetName { "Init" };

    // ---- play functions (message thread)
    void randomizeFunctions();
    void mutateFunctions();
    bool undoLast();
    bool canUndo() const { return ! undoStack.empty(); }

    juce::AudioProcessorValueTreeState apvts;
    cortex::Engine engine;
    double getBpm() const { return lastBpm.load(); }

    static const juce::StringArray functionParamIds;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float plainValue);
    void resetAllToDefault();
    void pushUndo();

    std::vector<std::vector<std::pair<juce::String, float>>> undoStack;
    std::atomic<double> lastBpm { 120.0 };
    bool lastFireState = false;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalCortexProcessor)
};
