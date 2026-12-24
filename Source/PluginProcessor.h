#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

class DeriveProcessor : public juce::AudioProcessor
{
public:
    DeriveProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run (b); }
    void processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run (b); }
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Derive"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    // A/B comparison (session only)
    void selectAB (int slot);
    void copyToOtherSlot();
    int currentAB = 0;
    juce::ValueTree abState[2];

    float uiScale = 1.0f;
    bool uiAdvanced = false;

    juce::AudioProcessorValueTreeState apvts;
    dv::Engine engine;

private:
    template <typename F> void run (juce::AudioBuffer<F>&);
    void updateEngineParams();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeriveProcessor)
};
