#pragma once
#include <JuceHeader.h>

class BassifyAudioProcessor : public juce::AudioProcessor
{
public:
    BassifyAudioProcessor();
    ~BassifyAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Bassify"; }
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

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> currentEnv     { 0.0f };
    std::atomic<float> currentPitchHz { 110.0f };

private:
    std::atomic<float>* pBassify  = nullptr;
    std::atomic<float>* pGrowl    = nullptr;
    std::atomic<float>* pMetallic = nullptr;
    std::atomic<float>* pSub      = nullptr;
    std::atomic<float>* pCrush    = nullptr;

    double sr = 44100.0;
    int    combBufSize = 0;

    float envFollow    = 0.0f;
    float attackAlpha  = 0.0f;
    float releaseAlpha = 0.0f;

    float zcrPrev      = 0.0f;
    int   zcrCount     = 0;
    int   zcrCounter   = 0;
    float trackedPitch = 110.0f;

    struct ChannelState
    {
        juce::dsp::StateVariableTPTFilter<float> formant1;
        juce::dsp::StateVariableTPTFilter<float> formant2;
        std::vector<float> combBuf;
        int   combWrite = 0;
        float wtPhase   = 0.0f;
        float subPhase  = 0.0f;
        float compEnv   = 0.0f;
    };
    std::array<ChannelState, 2> ch;

    float processChannel (ChannelState& st, float input, float env, float pitchHz,
                          float bassify, float growl, float metallic, float sub, float crush);
    float combProcess    (ChannelState& st, float input, float delaySamples, float feedback);
    float computeDelay   (float pitchHz, float metallic) const;
    float computeSubFreq (float pitchHz) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassifyAudioProcessor)
};
