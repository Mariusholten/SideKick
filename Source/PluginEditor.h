#pragma once
#include "PluginProcessor.h"

class SideKickEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit SideKickEditor(SideKickProcessor&);
    ~SideKickEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(meterArea); }

    SideKickProcessor& proc;

    juce::Slider threshold, ratio, attack, release, makeup, mix;
    juce::Label thresholdL, ratioL, attackL, releaseL, makeupL, mixL;
    juce::ToggleButton listen { "SC Listen" }, extSc { "Ext SC" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;

    juce::Rectangle<int> meterArea;

    void setupKnob(juce::Slider& s, juce::Label& l,
                   const juce::String& paramId, const juce::String& name);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SideKickEditor)
};
