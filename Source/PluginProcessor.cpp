#include "PluginProcessor.h"
#include "PluginEditor.h"

BassifyAudioProcessor::BassifyAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    pBassify  = apvts.getRawParameterValue ("bassify");
    pGrowl    = apvts.getRawParameterValue ("growl");
    pMetallic = apvts.getRawParameterValue ("metallic");
    pSub      = apvts.getRawParameterValue ("sub");
    pCrush    = apvts.getRawParameterValue ("crush");
}

BassifyAudioProcessor::~BassifyAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout
BassifyAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto add = [&params] (const char* id, const char* name, float def)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def));
    };

    add ("bassify",  "Bassify",  0.50f);
    add ("growl",    "Growl",    0.50f);
    add ("metallic", "Metallic", 0.40f);
    add ("sub",      "Sub",      0.50f);
    add ("crush",    "Crush",    0.50f);

    return juce::AudioProcessorValueTreeState::ParameterLayout (std::move (params));
}

void BassifyAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    attackAlpha  = 1.0f - std::exp (-1.0f / (float) (0.001 * sr));
    releaseAlpha = 1.0f - std::exp (-1.0f / (float) (0.050 * sr));

    combBufSize = (int) (sr / 30.0) + 8;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sr;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels      = 1;

    for (auto& c : ch)
    {
        c.formant1.prepare (spec);
        c.formant2.prepare (spec);
        c.formant1.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
        c.formant2.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
        c.formant1.setResonance (6.0f);
        c.formant2.setResonance (6.0f);
        c.formant1.reset();
        c.formant2.reset();
        c.combBuf.assign ((size_t) combBufSize, 0.0f);
        c.combWrite = 0;
        c.wtPhase   = 0.0f;
        c.subPhase  = 0.0f;
        c.compEnv   = 0.0f;
    }

    envFollow = 0.0f;
    zcrPrev = 0.0f; zcrCount = 0; zcrCounter = 0;
    trackedPitch = 110.0f;
}

void BassifyAudioProcessor::releaseResources() {}

bool BassifyAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

float BassifyAudioProcessor::computeDelay (float pitchHz, float metallic) const
{
    const float mult = 1.0f + metallic * 3.0f;
    const float freq = juce::jmax (pitchHz * mult, 30.0f);
    return juce::jlimit (4.0f, (float) (combBufSize - 4), (float) sr / freq);
}

float BassifyAudioProcessor::computeSubFreq (float pitchHz) const
{
    float f = pitchHz;
    while (f > 120.0f) f *= 0.5f;
    while (f <  40.0f) f *= 2.0f;
    return f;
}

float BassifyAudioProcessor::combProcess (ChannelState& st, float input,
                                          float delaySamples, float feedback)
{
    const int   delayInt = (int) delaySamples;
    const float frac     = delaySamples - (float) delayInt;

    int r1 = st.combWrite - delayInt; if (r1 < 0) r1 += combBufSize;
    int r2 = r1 - 1;                  if (r2 < 0) r2 += combBufSize;

    const float delayed = st.combBuf[(size_t) r1] * (1.0f - frac)
                        + st.combBuf[(size_t) r2] * frac;

    float out = input + delayed * feedback;
    out = std::tanh (out * 0.8f) * 1.25f;

    st.combBuf[(size_t) st.combWrite] = out;
    st.combWrite = (st.combWrite + 1) % combBufSize;
    return out;
}

float BassifyAudioProcessor::processChannel (ChannelState& st, float input,
                                             float env, float pitchHz,
                                             float bassify, float growl,
                                             float metallic, float sub, float crush)
{
    constexpr float TWO_PI = juce::MathConstants<float>::twoPi;

    const float oscFreq = juce::jlimit (30.0f, 1000.0f,
                                        pitchHz * (0.5f + bassify * 2.0f));
    st.wtPhase += oscFreq / (float) sr;
    if (st.wtPhase >= 1.0f) st.wtPhase -= 1.0f;

    const float modOsc    = std::sin (TWO_PI * st.wtPhase * 0.5f);
    const float fmDepth   = bassify * 4.0f;
    const float carrierPh = st.wtPhase + modOsc * fmDepth * 0.25f * (1.0f + env * 2.0f);

    float osc = std::sin (TWO_PI * carrierPh);
    if (pitchHz < sr * 0.125f) osc += 0.5f * std::sin (TWO_PI * carrierPh * 2.0f);
    if (pitchHz < sr * 0.083f) osc += 0.3f * std::sin (TWO_PI * carrierPh * 3.0f);
    if (pitchHz < sr * 0.062f) osc += 0.2f * std::sin (TWO_PI * carrierPh * 4.0f);
    osc *= 0.5f;

    float growlSrc = input * (1.0f - bassify * 0.6f) + osc * (0.4f + bassify * 0.8f);
    growlSrc = std::tanh (growlSrc * (1.5f + bassify * 3.0f));

    const float baseFormant = 200.0f + growl * 900.0f;
    const float envMod      = env * 2000.0f * growl;
    const float f1 = juce::jlimit (60.0f, 8000.0f, baseFormant + envMod);
    const float f2 = juce::jlimit (100.0f, 8000.0f, baseFormant * 1.8f + envMod * 1.5f);

    st.formant1.setCutoffFrequency (f1);
    st.formant2.setCutoffFrequency (f2);

    const float f1Out = st.formant1.processSample (0, growlSrc);
    const float f2Out = st.formant2.processSample (0, growlSrc);
    const float formantMix = f1Out * 0.6f + f2Out * 0.4f;

    const float body = growlSrc * 0.4f + formantMix * 1.2f;

    const float combDelay = computeDelay (pitchHz, metallic);
    const float combFb    = 0.40f + metallic * 0.55f;
    const float combOut   = combProcess (st, body, combDelay, combFb);
    const float metalMix  = body * (1.0f - metallic * 0.5f) + combOut * metallic * 0.8f;

    const float subFreq = computeSubFreq (pitchHz);
    st.subPhase += subFreq / (float) sr;
    if (st.subPhase >= 1.0f) st.subPhase -= 1.0f;
    const float subSig = std::sin (TWO_PI * st.subPhase) * env * sub * 0.9f;

    float mix = metalMix * (0.6f + crush * 0.5f) + subSig;

    const float absMix = std::fabs (mix);
    if (absMix > st.compEnv) st.compEnv += (absMix - st.compEnv) * 0.3f;
    else                     st.compEnv += (absMix - st.compEnv) * 0.005f;

    float gain = 1.0f;
    const float thUp   = 0.05f;
    const float thDown = 0.30f;
    const float rUp    = 1.0f + crush * 3.0f;
    const float rDn    = 1.0f + crush * 6.0f;

    if (st.compEnv < thUp)
        gain *= std::pow (thUp / juce::jmax (st.compEnv, 1e-5f), 1.0f - 1.0f / rUp);
    if (st.compEnv > thDown)
        gain *= std::pow (thDown / st.compEnv, 1.0f - 1.0f / rDn);

    float out = mix * gain;

    const float drive = 1.0f + crush * 3.0f;
    out = std::tanh (out * drive);

    return out;
}

void BassifyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numCh      = juce::jmin (buffer.getNumChannels(), 2);
    if (numCh <= 0 || numSamples <= 0) return;

    const float bassify  = pBassify->load();
    const float growl    = pGrowl->load();
    const float metallic = pMetallic->load();
    const float sub      = pSub->load();
    const float crush    = pCrush->load();

    juce::AudioBuffer<float> inCopy (numCh, numSamples);
    for (int c = 0; c < numCh; ++c)
        inCopy.copyFrom (c, 0, buffer, c, 0, numSamples);

    const float* inL = inCopy.getReadPointer (0);
    const float* inR = (numCh > 1) ? inCopy.getReadPointer (1) : inL;

    for (int i = 0; i < numSamples; ++i)
    {
        const float mono = 0.5f * (inL[i] + inR[i]);

        const float a = std::fabs (mono);
        if (a > envFollow) envFollow += (a - envFollow) * attackAlpha;
        else               envFollow += (a - envFollow) * releaseAlpha;

        if ((mono > 0.0f) != (zcrPrev > 0.0f)) ++zcrCount;
        zcrPrev = mono;
        ++zcrCounter;
        if (zcrCounter >= 1024)
        {
            const float est = (zcrCount * 0.5f) * (float) (sr / zcrCounter);
            if (est > 40.0f && est < 2000.0f)
                trackedPitch = trackedPitch * 0.9f + est * 0.1f;
            zcrCount = 0;
            zcrCounter = 0;
        }

        for (int c = 0; c < numCh; ++c)
        {
            float* data = buffer.getWritePointer (c);
            data[i] = processChannel (ch[(size_t) c], data[i], envFollow,
                                      trackedPitch, bassify, growl,
                                      metallic, sub, crush);
        }
    }

    currentEnv.store (envFollow);
    currentPitchHz.store (trackedPitch);
}

void BassifyAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BassifyAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BassifyAudioProcessor::createEditor()
{
    return new BassifyAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BassifyAudioProcessor();
}
