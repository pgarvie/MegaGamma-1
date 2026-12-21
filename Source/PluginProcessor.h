#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/Engine.h"
#include "Parameters.h"
#include "FactoryPresets.h"

class MegaGammaProcessor : public juce::AudioProcessor
{
public:
    MegaGammaProcessor();
    ~MegaGammaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MegaGamma-1"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- presets ----
    int  numFactoryPresets() const { return (int) factory::numPresets; }
    juce::String factoryName (int i) const { return factory::presets[i].name; }
    void loadFactoryPreset (int index);
    juce::File userPresetDir() const;
    juce::StringArray userPresetNames() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void resetAllToDefault (bool includeOptionsAndService);
    juce::String currentPresetName() const { return apvts.state.getProperty ("presetName", "Init").toString(); }
    void setCurrentPresetName (const juce::String& n) { apvts.state.setProperty ("presetName", n, nullptr); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::atomic<bool> lfoLed { false };

private:
    mg::Params readParams() const;
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    static int mapNote (int n, bool fold);
    mg::Engine engine;
    float hostBend = 0.0f;
    std::vector<float> scratchBuffer;
};
