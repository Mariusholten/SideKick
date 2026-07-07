#pragma once
#include "PluginProcessor.h"

// Interactive curve editor: drag points, double-click to add,
// right-click to delete, drag hollow midpoint handles for tension.
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor(ShaperProcessor& p) : proc(p) { startTimerHz(30); }

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { dragPoint = dragTension = -1; }
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    juce::Point<float> toScreen(float x, float y) const;
    juce::Point<float> toNorm(juce::Point<float> screen) const;
    int hitPoint(juce::Point<float> screen) const;    // index of curve point near screen pos, or -1
    int hitTension(juce::Point<float> screen) const;  // index of segment whose midpoint handle is near, or -1

    ShaperProcessor& proc;
    int dragPoint = -1;
    int dragTension = -1;
    float tensionDragStartY = 0.0f;
    float tensionStartValue = 0.0f;

    static constexpr float pointRadius = 6.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CurveEditor)
};

class ShaperEditor : public juce::AudioProcessorEditor
{
public:
    explicit ShaperEditor(ShaperProcessor&);
    ~ShaperEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ShaperProcessor& proc;

    CurveEditor curveEditor;
    juce::ComboBox rateBox;
    juce::Slider mix, smooth;
    juce::Label rateL { {}, "Rate" }, mixL { {}, "Mix" }, smoothL { {}, "Smooth" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment, smoothAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShaperEditor)
};
