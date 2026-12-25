#include "PluginEditor.h"

BassifyAudioProcessorEditor::BassifyAudioProcessorEditor (BassifyAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setupKnob (bassifySlider,  bassifyLabel,  "BASSIFY");
    setupKnob (growlSlider,    growlLabel,    "GROWL");
    setupKnob (metallicSlider, metallicLabel, "METALLIC");
    setupKnob (subSlider,      subLabel,      "SUB");
    setupKnob (crushSlider,    crushLabel,    "CRUSH");

    bassifyAtt  = std::make_unique<Att> (proc.apvts, "bassify",  bassifySlider);
    growlAtt    = std::make_unique<Att> (proc.apvts, "growl",    growlSlider);
    metallicAtt = std::make_unique<Att> (proc.apvts, "metallic", metallicSlider);
    subAtt      = std::make_unique<Att> (proc.apvts, "sub",      subSlider);
    crushAtt    = std::make_unique<Att> (proc.apvts, "crush",    crushSlider);

    setSize (640, 220);
    setResizable (false, false);
    startTimerHz (30);
}

BassifyAudioProcessorEditor::~BassifyAudioProcessorEditor()
{
    stopTimer();
}

void BassifyAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l,
                                             const juce::String& name)
{
    s.setSliderStyle  (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setColour (juce::Slider::rotarySliderFillColourId,    juce::Colour (0xff00f0ff));
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a2a2e));
    s.setColour (juce::Slider::thumbColourId,               juce::Colour (0xff00f0ff));
    s.setDoubleClickReturnValue (true, 0.5);
    addAndMakeVisible (s);

    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, juce::Colour (0xffe4e4e7));
    l.setFont (juce::Font (11.0f, juce::Font::bold));
    addAndMakeVisible (l);
}

void BassifyAudioProcessorEditor::timerCallback()
{
    envMeter   = proc.currentEnv.load();
    pitchMeter = proc.currentPitchHz.load();
    repaint (0, 0, getWidth(), 48);
}

void BassifyAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff18181b));

    g.setColour (juce::Colour (0xffa855f7));
    g.setFont (juce::Font (18.0f, juce::Font::bold));
    g.drawText ("BASSIFY", 16, 6, 200, 24, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff6a6a70));
    g.setFont (juce::Font (9.0f));
    g.drawText ("FUTURE RIDDIM ENGINE  ·  v1.0", 16, 26, 220, 14,
                juce::Justification::centredLeft);

    const int mx = 430, my = 14, mw = 190, mh = 8;

    g.setColour (juce::Colour (0xff2a2a2e));
    g.fillRoundedRectangle ((float) mx, (float) my, (float) mw, (float) mh, 4.0f);

    const float fill = juce::jlimit (0.0f, 1.0f, envMeter * 2.0f);
    g.setColour (juce::Colour (0xff00f0ff));
    g.fillRoundedRectangle ((float) mx, (float) my, (float) mw * fill, (float) mh, 4.0f);

    g.setColour (juce::Colour (0xffa855f7));
    g.setFont (juce::Font (10.0f));
    g.drawText (juce::String ((int) pitchMeter) + " Hz",
                mx, my + mh + 4, mw, 14, juce::Justification::centredRight);

    g.setColour (juce::Colour (0xff2a2a2e));
    g.fillRect (0, 46, getWidth(), 1);

    g.setColour (juce::Colour (0xff232328));
    g.fillRect (0, getHeight() - 4, getWidth(), 4);
}

void BassifyAudioProcessorEditor::resized()
{
    const int knobSize = 110;
    const int labelH   = 18;
    const int topY     = 76;
    const int W        = getWidth();
    const int spacing  = (W - 5 * knobSize) / 6;

    juce::Slider* sliders[] = { &bassifySlider, &growlSlider, &metallicSlider,
                                &subSlider, &crushSlider };
    juce::Label*  labels[]  = { &bassifyLabel, &growlLabel, &metallicLabel,
                                &subLabel, &crushLabel };

    for (int i = 0; i < 5; ++i)
    {
        const int x = spacing + i * (knobSize + spacing);
        sliders[i]->setBounds (x, topY, knobSize, knobSize);
        labels[i]->setBounds  (x, topY + knobSize + 2, knobSize, labelH);
    }
}
