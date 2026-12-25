#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class BassifyAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit BassifyAudioProcessorEditor (BassifyAudioProcessor&);
    ~BassifyAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    BassifyAudioProcessor& proc;

    juce::Slider bassifySlider, growlSlider, metallicSlider, subSlider, crushSlider;
    juce::Label  bassifyLabel,  growlLabel,  metallicLabel,  subLabel,  crushLabel;

    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> bassifyAtt, growlAtt, metallicAtt, subAtt, crushAtt;

    float envMeter   = 0.0f;
    float pitchMeter = 110.0f;

    void setupKnob (juce::Slider&, juce::Label&, const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassifyAudioProcessorEditor)
};
