// SNARE DEBLEEDER - Scumlight Studio - editor
#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
// Futura / Copperplate ship with macOS only; use Windows system fonts there.
#if JUCE_WINDOWS
constexpr const char* bodyFace = "Segoe UI";
constexpr const char* titleFace = "Segoe UI Black";
#else
constexpr const char* bodyFace = "Futura";
constexpr const char* titleFace = "Copperplate";
#endif

juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (bodyFace, h, bold ? juce::Font::bold : juce::Font::plain));
}
juce::Font titleFont (float h) { return juce::Font (juce::FontOptions (titleFace, h, juce::Font::bold)); }
}

// ---------------------------------------------------------------- look and feel
void ui::LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    using namespace juce;
    const auto b = Rectangle<int> (x, y, w, h).toFloat();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f - 2.0f;
    const auto c = b.getCentre();
    const auto tick = col::cream.withAlpha (0.55f);
    const float ang = a0 + pos * (a1 - a0);

    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const bool maj = (i % 5) == 0;
        g.setColour (tick);
        g.drawLine ({ c.getPointOnCircumference (R * (maj ? 0.83f : 0.89f), a), c.getPointOnCircumference (R, a) }, maj ? 2.0f : 1.2f);
    }

    const float arcR = R * 0.76f;
    Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, ang, true);
    g.setColour (tick.withMultipliedAlpha (0.3f));
    g.strokePath (track, PathStrokeType (3.0f));
    g.setColour (col::orange);
    g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = R * 0.64f;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - kr, c.y - kr + 4.0f, kr * 2.0f, kr * 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xff35302b), c.x, c.y - kr, Colour (0xff0b0908), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

    g.setColour (Colours::black.withAlpha (0.6f));
    for (int i = 0; i < 36; ++i)
    {
        const float a = ang + MathConstants<float>::twoPi * (float) i / 36.0f;
        g.drawLine ({ c.getPointOnCircumference (kr * 0.84f, a), c.getPointOnCircumference (kr * 0.99f, a) }, 1.2f);
    }

    const float cr = kr * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff4a423b), c.x - cr * 0.5f, c.y - cr, Colour (0xff15120f), c.x + cr * 0.4f, c.y + cr, false));
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillEllipse (c.x - cr * 0.7f, c.y - cr * 0.85f, cr * 1.1f, cr * 0.8f);

    g.setColour (col::cream);
    g.drawLine ({ c.getPointOnCircumference (kr * 0.12f, ang), c.getPointOnCircumference (kr * 0.72f, ang) }, 3.0f);
    g.setColour (col::orange);
    g.drawLine ({ c.getPointOnCircumference (kr * 0.74f, ang), c.getPointOnCircumference (kr * 0.98f, ang) }, 4.0f);
}

juce::Font ui::LookAndFeel::getLabelFont (juce::Label& l)
{
    if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
        return font (22.0f, true);
    return LookAndFeel_V4::getLabelFont (l);
}

juce::Label* ui::LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (20.0f, true));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::textColourId, col::cream);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::textColourId, col::ink);
    l->setColour (juce::TextEditor::backgroundColourId, col::cream);
    l->setColour (juce::TextEditor::highlightColourId, col::orange.withAlpha (0.4f));
    return l;
}

// ---------------------------------------------------------------- meter
void GainReductionMeter::setValueDb (float db)
{
    const float v = juce::jlimit (0.0f, 36.0f, -db);
    shown = v > shown ? v : shown + (v - shown) * 0.25f;  // fast rise, smooth fall
    if (v >= hold) { hold = v; holdTicks = 45; }
    else if (--holdTicks <= 0) hold = juce::jmax (shown, hold - 0.6f);
    repaint();
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat();
    auto label = r.removeFromTop (16.0f);
    g.setFont (font (11.0f, true).withExtraKerningFactor (0.25f));
    g.setColour (ui::col::cream.withAlpha (0.7f));
    g.drawText ("TOP-END REDUCTION", label, Justification::centredLeft);
    g.setColour (ui::col::orange);
    g.drawText (shown < 0.05f ? String ("0.0 dB") : String (-shown, 1) + " dB", label, Justification::centredRight);

    auto bar = r.removeFromTop (14.0f);
    g.setColour (Colour (0xff0c0a09));
    g.fillRoundedRectangle (bar, 3.0f);
    const float frac = shown / 36.0f;
    // reduction grows from the left
    auto fill = bar.reduced (2.0f);
    fill = fill.withWidth (fill.getWidth() * frac);
    g.setGradientFill (ColourGradient (ui::col::amber, fill.getX(), 0, ui::col::red, bar.getRight(), 0, false));
    g.fillRoundedRectangle (fill, 2.0f);
    const float hx = bar.getX() + 2.0f + (bar.getWidth() - 4.0f) * hold / 36.0f;
    g.setColour (ui::col::cream);
    g.fillRect (hx - 1.0f, bar.getY() + 2.0f, 2.0f, bar.getHeight() - 4.0f);
    g.setColour (ui::col::cream.withAlpha (0.18f));
    g.drawRoundedRectangle (bar, 3.0f, 1.0f);

    g.setFont (font (10.0f));
    g.setColour (ui::col::cream.withAlpha (0.45f));
    auto scale = r.removeFromTop (14.0f);
    for (int db : { 0, 12, 24, 36 })
    {
        const float x = bar.getX() + 2.0f + (bar.getWidth() - 4.0f) * (float) db / 36.0f;
        auto cell = Rectangle<float> (x - 15.0f, scale.getY(), 30.0f, scale.getHeight());
        if (db == 0)  cell.setX (bar.getX());
        if (db == 36) cell.setX (bar.getRight() - 30.0f);
        g.drawText (db == 0 ? String ("0") : "-" + String (db), cell,
                    db == 0 ? Justification::centredLeft : (db == 36 ? Justification::centredRight : Justification::centred));
    }
}

// ---------------------------------------------------------------- editor
DebleederEditor::DebleederEditor (DebleederProcessor& p)
    : AudioProcessorEditor (p), proc (p), attachment (p.apvts, DebleederProcessor::amountId, knob)
{
    setLookAndFeel (&lnf);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 120, 28);
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    knob.setDoubleClickReturnValue (true, 50.0);
    knob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    knob.setColour (juce::Slider::textBoxTextColourId, ui::col::cream);
    knob.setMouseDragSensitivity (300);
    knob.setTooltip ("How much cymbal bleed to remove above 1 kHz");
    addAndMakeVisible (knob);
    addAndMakeVisible (meter);

    setSize (W, H);
    startTimerHz (30);
}

DebleederEditor::~DebleederEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DebleederEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    g.setGradientFill (ColourGradient (Colour (0xff2a2420), 0, 0, Colour (0xff120f0d), 0, (float) H, false));
    g.fillAll();

    auto header = Rectangle<float> (0, 0, (float) W, 78);
    g.setGradientFill (ColourGradient (Colour (0xff0c0a09), 0, 0, Colour (0xff1b1714), 0, header.getBottom(), false));
    g.fillRect (header);
    g.setColour (ui::col::orange);
    g.fillRect (0.0f, header.getBottom() - 3.0f, (float) W, 2.0f);
    g.setColour (ui::col::red);
    g.fillRect (0.0f, header.getBottom() - 1.0f, (float) W, 1.0f);

    if (logo.isValid())
        g.drawImage (logo, Rectangle<float> (10, 6, 64, 64), RectanglePlacement::centred);

    const auto titleArea = Rectangle<float> (82, 10, (float) W - 90, 36);
    g.setFont (titleFont (23.0f));
    g.setColour (ui::col::orange);
    g.drawText ("SNARE DEBLEEDER", titleArea.translated (2, 2), Justification::centredLeft);
    g.setColour (ui::col::cream);
    g.drawText ("SNARE DEBLEEDER", titleArea, Justification::centredLeft);
    g.setFont (font (11.0f, true).withExtraKerningFactor (0.35f));
    g.setColour (ui::col::orange);
    g.drawText ("SCUMLIGHT STUDIO", Rectangle<float> (84, 46, (float) W - 90, 16), Justification::centredLeft);

    // version, from the single VERSION in CMakeLists.txt
    g.setFont (font (11.0f).withExtraKerningFactor (0.1f));
    g.setColour (ui::col::cream.withAlpha (0.5f));
    g.drawText ("v" JucePlugin_VersionString, Rectangle<float> (84, 46, (float) W - 98, 16), Justification::centredRight);

    g.setFont (font (14.0f, true).withExtraKerningFactor (0.4f));
    g.setColour (ui::col::cream.withAlpha (0.8f));
    g.drawText ("DEBLEED", Rectangle<float> (0, 92, (float) W, 20), Justification::centred);

    g.setFont (font (10.5f).withExtraKerningFactor (0.15f));
    g.setColour (ui::col::cream.withAlpha (0.35f));
    g.drawText (String::fromUTF8 ("1 kHz SPLIT  \xc2\xb7  LINEAR PHASE  \xc2\xb7  TOP BAND ONLY"),
                Rectangle<float> (0, (float) H - 24, (float) W, 16), Justification::centred);
}

void DebleederEditor::resized()
{
    knob.setBounds ((W - 250) / 2, 116, 250, 250 + 28);
    meter.setBounds (28, 398, W - 56, 46);
}
