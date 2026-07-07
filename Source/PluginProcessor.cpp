#include "PluginProcessor.h"
#include "PluginEditor.h"

ShaperProcessor::ShaperProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ShaperProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "rate", "Rate",
        juce::StringArray { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" },
        2)); // default 1/4 (one beat)

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f, "%"));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "smooth", "Smooth", juce::NormalisableRange<float>(0.0f, 50.0f, 0.1f, 0.5f), 2.0f, "ms"));

    return { params.begin(), params.end() };
}

double ShaperProcessor::getCycleQuarters() const
{
    // Length of one curve cycle, in quarter notes (assumes 4/4 for "bar" values)
    static constexpr double table[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
    const int idx = (int) apvts.getRawParameterValue("rate")->load();
    return table[juce::jlimit(0, 6, idx)];
}

void ShaperProcessor::prepareToPlay(double sampleRate, int)
{
    sr = sampleRate;
    freePhase = 0.0;
    smoothedGain = 1.0f;
    audioCurveVersion = 0; // force re-copy of curve
}

void ShaperProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Refresh the audio-thread curve copy if the editor changed it.
    // try-lock only: never block the audio thread.
    if (audioCurveVersion != curveVersion.load())
    {
        const juce::SpinLock::ScopedTryLockType tl(curveLock);
        if (tl.isLocked())
        {
            audioCurve = curve;
            audioCurveVersion = curveVersion.load();
        }
    }

    const float mix = apvts.getRawParameterValue("mix")->load() / 100.0f;
    const float smoothMs = apvts.getRawParameterValue("smooth")->load();
    const float smoothCoef = smoothMs <= 0.01f ? 0.0f
        : std::exp(-1.0f / (0.001f * smoothMs * (float) sr));

    const double cycleQuarters = getCycleQuarters();

    // --- Determine phase from host transport ---
    double bpm = 120.0;
    double phase = freePhase;
    bool hostDriven = false;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying())
            {
                if (auto ppq = pos->getPpqPosition())
                {
                    phase = std::fmod(*ppq / cycleQuarters, 1.0);
                    if (phase < 0.0) phase += 1.0;
                    hostDriven = true;
                }
            }
        }
    }

    const double quartersPerSample = bpm / 60.0 / sr;
    const double phaseInc = quartersPerSample / cycleQuarters;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        const float target = audioCurve.evaluate((float) phase);
        smoothedGain = smoothCoef * smoothedGain + (1.0f - smoothCoef) * target;
        const float gain = 1.0f - mix + mix * smoothedGain;

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer(ch)[i] *= gain;

        phase += phaseInc;
        if (phase >= 1.0) phase -= 1.0;
    }

    if (!hostDriven) freePhase = phase;
    currentPhase.store((float) phase);
    currentGain.store(smoothedGain);
}

void ShaperProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    juce::ValueTree curveTree("CURVE");
    {
        const juce::SpinLock::ScopedLockType sl(curveLock);
        for (const auto& p : curve.points)
        {
            juce::ValueTree pt("PT");
            pt.setProperty("x", p.x, nullptr);
            pt.setProperty("y", p.y, nullptr);
            pt.setProperty("t", p.tension, nullptr);
            curveTree.appendChild(pt, nullptr);
        }
    }
    state.appendChild(curveTree, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void ShaperProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr) return;

    auto state = juce::ValueTree::fromXml(*xml);
    auto curveTree = state.getChildWithName("CURVE");

    if (curveTree.isValid() && curveTree.getNumChildren() >= 2)
    {
        CurveState loaded;
        loaded.points.clear();
        for (const auto& pt : curveTree)
            loaded.points.push_back({ (float) pt.getProperty("x"),
                                      (float) pt.getProperty("y"),
                                      (float) pt.getProperty("t") });
        loaded.sortPoints();

        const juce::SpinLock::ScopedLockType sl(curveLock);
        curve = loaded;
        curveChanged();
        state.removeChild(curveTree, nullptr);
    }

    apvts.replaceState(state);
}

juce::AudioProcessorEditor* ShaperProcessor::createEditor()
{
    return new ShaperEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShaperProcessor();
}
