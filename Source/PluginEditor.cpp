#include "PluginEditor.h"

SideKickEditor::SideKickEditor(SideKickProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    setupKnob(threshold, thresholdL, "threshold", "Threshold");
    setupKnob(ratio,     ratioL,     "ratio",     "Ratio");
    setupKnob(attack,    attackL,    "attack",    "Attack");
    setupKnob(release,   releaseL,   "release",   "Release");
    setupKnob(makeup,    makeupL,    "makeup",    "Makeup");
    setupKnob(mix,       mixL,       "mix",       "Mix");

    for (auto* b : { &listen, &extSc })
        addAndMakeVisible(*b);

    buttonAttachments.push_back(std::make_unique<ButtonAttachment>(proc.apvts, "listen", listen));
    buttonAttachments.push_back(std::make_unique<ButtonAttachment>(proc.apvts, "extsc", extSc));

    setSize(560, 260);
    startTimerHz(30);
}

void SideKickEditor::setupKnob(juce::Slider& s, juce::Label& l,
                               const juce::String& paramId, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    addAndMakeVisible(s);

    l.setText(name, juce::dontSendNotification);
    l.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(l);

    sliderAttachments.push_back(
        std::make_unique<SliderAttachment>(proc.apvts, paramId, s));
}

void SideKickEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1b1e24));

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText("SideKick", 16, 8, 200, 26, juce::Justification::left);
    g.setFont(juce::FontOptions(12.0f));
    g.setColour(juce::Colours::grey);
    g.drawText("Sidechain Compressor", 16, 30, 220, 16, juce::Justification::left);

    // Gain reduction meter
    const float grDb = proc.currentGainReductionDb.load();
    const float norm = juce::jlimit(0.0f, 1.0f, grDb / 24.0f);

    g.setColour(juce::Colour(0xff2a2e36));
    g.fillRoundedRectangle(meterArea.toFloat(), 4.0f);

    auto fill = meterArea.toFloat();
    fill = fill.removeFromTop(fill.getHeight() * norm);
    g.setColour(juce::Colour(0xffe07a3f));
    g.fillRoundedRectangle(fill, 4.0f);

    g.setColour(juce::Colours::grey);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("GR", meterArea.getX() - 2, meterArea.getBottom() + 4,
               meterArea.getWidth() + 4, 14, juce::Justification::centred);
}

void SideKickEditor::resized()
{
    auto area = getLocalBounds().reduced(16);
    area.removeFromTop(44); // title space

    meterArea = area.removeFromRight(24).reduced(0, 20);
    area.removeFromRight(12);

    auto knobRow = [&](std::initializer_list<std::pair<juce::Slider*, juce::Label*>> knobs,
                       juce::Rectangle<int> row)
    {
        const int w = row.getWidth() / (int) knobs.size();
        for (auto& [s, l] : knobs)
        {
            auto cell = row.removeFromLeft(w);
            l->setBounds(cell.removeFromTop(16));
            s->setBounds(cell.reduced(4));
        }
    };

    auto top = area.removeFromTop((area.getHeight() - 28) / 2);
    knobRow({ { &threshold, &thresholdL }, { &ratio, &ratioL }, { &attack, &attackL } }, top);

    auto bottom = area.removeFromTop(top.getHeight());
    knobRow({ { &release, &releaseL }, { &makeup, &makeupL }, { &mix, &mixL } }, bottom);

    auto toggles = area;
    listen.setBounds(toggles.removeFromLeft(120));
    extSc.setBounds(toggles.removeFromLeft(120));
}
