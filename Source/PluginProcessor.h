#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// A single curve point. x/y in [0,1] (x = phase within cycle, y = gain).
// tension bends the segment from this point to the next: 0 = linear.
struct CurvePoint
{
    float x = 0.0f, y = 1.0f, tension = 0.0f;
};

struct CurveState
{
    std::vector<CurvePoint> points { { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } };

    // Evaluate gain at phase in [0,1)
    float evaluate(float phase) const
    {
        if (points.empty()) return 1.0f;
        if (phase <= points.front().x) return points.front().y;
        if (phase >= points.back().x)  return points.back().y;

        for (size_t i = 0; i + 1 < points.size(); ++i)
        {
            const auto& a = points[i];
            const auto& b = points[i + 1];
            if (phase >= a.x && phase <= b.x)
            {
                const float span = juce::jmax(1.0e-6f, b.x - a.x);
                float t = (phase - a.x) / span;
                // tension in [-1,1] -> exponent in [1/8, 8]
                const float e = std::pow(2.0f, a.tension * 3.0f);
                t = std::pow(t, e);
                return a.y + (b.y - a.y) * t;
            }
        }
        return points.back().y;
    }

    void sortPoints()
    {
        std::sort(points.begin(), points.end(),
                  [](const CurvePoint& a, const CurvePoint& b) { return a.x < b.x; });
        if (!points.empty())
        {
            points.front().x = 0.0f;
            points.back().x  = 1.0f;
        }
    }
};

class ShaperProcessor : public juce::AudioProcessor
{
public:
    ShaperProcessor();
    ~ShaperProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
            && (layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono()
             || layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo());
    }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SideKick"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // --- Curve shared between editor (writer) and audio thread (reader) ---
    CurveState& getCurve() { return curve; }
    juce::SpinLock curveLock;
    void curveChanged() { curveVersion.fetch_add(1); }

    // For playhead cursor drawing in the editor
    std::atomic<float> currentPhase { 0.0f };
    std::atomic<float> currentGain  { 1.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    double getCycleQuarters() const;

    CurveState curve;                 // authoritative copy (edited under curveLock)
    CurveState audioCurve;            // audio-thread local copy
    std::atomic<int> curveVersion { 1 };
    int audioCurveVersion = 0;

    double sr = 44100.0;
    double freePhase = 0.0;           // fallback phase when transport is stopped
    float smoothedGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShaperProcessor)
};
