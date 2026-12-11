// SNARE DEBLEEDER - Scumlight Studio - processor
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DebleederDSP.h"

class DebleederProcessor final : public juce::AudioProcessor
{
public:
    DebleederProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float getGainReductionDb() const { return dsp.meterDb.load(); }

    juce::AudioProcessorValueTreeState apvts;
    static constexpr const char* amountId = "amount";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    debleed::Debleeder dsp;
    std::atomic<float>* amount = nullptr;
};
