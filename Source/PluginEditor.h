// SNARE DEBLEEDER - Scumlight Studio - editor
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui
{
namespace col
{
    const juce::Colour cream  { 0xfff4ead2 };
    const juce::Colour ink    { 0xff16120f };
    const juce::Colour red    { 0xffc8380a };
    const juce::Colour orange { 0xffe8700a };
    const juce::Colour gold   { 0xffc9971a };
    const juce::Colour amber  { 0xffffa31a };
}

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override;
};
}

class GainReductionMeter final : public juce::Component
{
public:
    void setValueDb (float db);
    void paint (juce::Graphics&) override;

private:
    float shown = 0.0f, hold = 0.0f;
    int holdTicks = 0;
};

class DebleederEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 360, H = 470;

    explicit DebleederEditor (DebleederProcessor&);
    ~DebleederEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { meter.setValueDb (proc.getGainReductionDb()); }

    DebleederProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Image logo;
    juce::Slider knob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    GainReductionMeter meter;
};
