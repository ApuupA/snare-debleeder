// SNARE DEBLEEDER - Scumlight Studio - processor
#include "PluginProcessor.h"
#include "PluginEditor.h"

DebleederProcessor::DebleederProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::mono(), true)
                          .withOutput ("Output", juce::AudioChannelSet::mono(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    amount = apvts.getRawParameterValue (amountId);
}

juce::AudioProcessorValueTreeState::ParameterLayout DebleederProcessor::createLayout()
{
    using namespace juce;
    auto attrs = AudioParameterFloatAttributes()
                     .withLabel ("%")
                     .withStringFromValueFunction ([] (float v, int) { return String (v, 0) + " %"; })
                     .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); });
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { amountId, 1 }, "Debleed",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, attrs));
    return layout;
}

bool DebleederProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void DebleederProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate, getTotalNumInputChannels());
    dsp.setAmount (amount->load() * 0.01f);
    dsp.reset();  // start at the current knob position, no ramp
    setLatencySamples (dsp.getLatencySamples());
}

void DebleederProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    dsp.setAmount (amount->load() * 0.01f);
    dsp.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

void DebleederProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    dsp.processBypassed (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

void DebleederProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void DebleederProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DebleederProcessor::createEditor() { return new DebleederEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DebleederProcessor(); }
