#include "PluginProcessor.h"
#include "PluginEditor.h"

SideKickProcessor::SideKickProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout SideKickProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<P>("threshold", "Threshold",
        Range(-60.0f, 0.0f, 0.1f), -30.0f, "dB"));
    params.push_back(std::make_unique<P>("ratio", "Ratio",
        Range(1.0f, 20.0f, 0.1f, 0.4f), 4.0f, ":1"));
    params.push_back(std::make_unique<P>("attack", "Attack",
        Range(0.1f, 100.0f, 0.1f, 0.3f), 1.0f, "ms"));
    params.push_back(std::make_unique<P>("release", "Release",
        Range(10.0f, 1000.0f, 1.0f, 0.3f), 120.0f, "ms"));
    params.push_back(std::make_unique<P>("makeup", "Makeup",
        Range(0.0f, 24.0f, 0.1f), 0.0f, "dB"));
    params.push_back(std::make_unique<P>("mix", "Mix",
        Range(0.0f, 100.0f, 1.0f), 100.0f, "%"));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "listen", "SC Listen", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "extsc", "Ext Sidechain", true));

    return { params.begin(), params.end() };
}

void SideKickProcessor::prepareToPlay(double sampleRate, int)
{
    sr = sampleRate;
    envelope = 0.0f;
    grSmoothed = 1.0f;
}

bool SideKickProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Main in/out must match and be mono or stereo
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut) return false;
    if (mainIn != juce::AudioChannelSet::mono()
        && mainIn != juce::AudioChannelSet::stereo()) return false;

    // Sidechain may be mono, stereo, or disabled
    const auto sc = layouts.getChannelSet(true, 1);
    return sc.isDisabled()
        || sc == juce::AudioChannelSet::mono()
        || sc == juce::AudioChannelSet::stereo();
}

void SideKickProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                     juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainBus = getBusBuffer(buffer, true, 0);
    auto scBus   = getBusBuffer(buffer, true, 1);

    const float thresholdDb = apvts.getRawParameterValue("threshold")->load();
    const float ratio       = apvts.getRawParameterValue("ratio")->load();
    const float attackMs    = apvts.getRawParameterValue("attack")->load();
    const float releaseMs   = apvts.getRawParameterValue("release")->load();
    const float makeupDb    = apvts.getRawParameterValue("makeup")->load();
    const float mix         = apvts.getRawParameterValue("mix")->load() / 100.0f;
    const bool  listen      = apvts.getRawParameterValue("listen")->load() > 0.5f;
    const bool  extSc       = apvts.getRawParameterValue("extsc")->load() > 0.5f;

    const bool haveExtSc = extSc && scBus.getNumChannels() > 0;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = mainBus.getNumChannels();

    const float attackCoef  = std::exp(-1.0f / (0.001f * attackMs  * (float) sr));
    const float releaseCoef = std::exp(-1.0f / (0.001f * releaseMs * (float) sr));
    const float makeupLin   = juce::Decibels::decibelsToGain(makeupDb);

    float maxGrDb = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // --- Detector signal: peak across sidechain channels (or main input as fallback)
        float det = 0.0f;
        if (haveExtSc)
        {
            for (int ch = 0; ch < scBus.getNumChannels(); ++ch)
                det = juce::jmax(det, std::abs(scBus.getSample(ch, i)));
        }
        else
        {
            for (int ch = 0; ch < numChannels; ++ch)
                det = juce::jmax(det, std::abs(mainBus.getSample(ch, i)));
        }

        // --- Envelope follower (peak, attack/release)
        const float coef = det > envelope ? attackCoef : releaseCoef;
        envelope = coef * envelope + (1.0f - coef) * det;

        // --- Gain computer (hard knee, downward compression)
        const float envDb = juce::Decibels::gainToDecibels(envelope, -100.0f);
        float grDb = 0.0f;
        if (envDb > thresholdDb)
            grDb = (envDb - thresholdDb) * (1.0f - 1.0f / ratio);

        const float targetGain = juce::Decibels::decibelsToGain(-grDb);

        // light smoothing of the applied gain to avoid zipper noise
        grSmoothed = 0.999f * grSmoothed + 0.001f * targetGain;
        const float gain = juce::jmin(grSmoothed, targetGain); // fast attack path

        maxGrDb = juce::jmax(maxGrDb, grDb);

        // --- Apply
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float dry = mainBus.getSample(ch, i);

            if (listen)
            {
                const float scSample = haveExtSc
                    ? scBus.getSample(juce::jmin(ch, scBus.getNumChannels() - 1), i)
                    : dry;
                mainBus.setSample(ch, i, scSample);
                continue;
            }

            const float wet = dry * gain * makeupLin;
            mainBus.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
        }
    }

    currentGainReductionDb.store(maxGrDb);
}

void SideKickProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void SideKickProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* SideKickProcessor::createEditor()
{
    return new SideKickEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SideKickProcessor();
}
