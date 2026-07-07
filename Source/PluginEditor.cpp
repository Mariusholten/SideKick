#include "PluginEditor.h"

// ============================ CurveEditor ============================

juce::Point<float> CurveEditor::toScreen(float x, float y) const
{
    auto b = getLocalBounds().toFloat().reduced(pointRadius + 2.0f);
    return { b.getX() + x * b.getWidth(),
             b.getY() + (1.0f - y) * b.getHeight() };
}

juce::Point<float> CurveEditor::toNorm(juce::Point<float> s) const
{
    auto b = getLocalBounds().toFloat().reduced(pointRadius + 2.0f);
    return { juce::jlimit(0.0f, 1.0f, (s.x - b.getX()) / b.getWidth()),
             juce::jlimit(0.0f, 1.0f, 1.0f - (s.y - b.getY()) / b.getHeight()) };
}

int CurveEditor::hitPoint(juce::Point<float> s) const
{
    const auto& pts = proc.getCurve().points;
    for (int i = 0; i < (int) pts.size(); ++i)
        if (toScreen(pts[i].x, pts[i].y).getDistanceFrom(s) < pointRadius + 4.0f)
            return i;
    return -1;
}

int CurveEditor::hitTension(juce::Point<float> s) const
{
    const auto& c = proc.getCurve();
    for (int i = 0; i + 1 < (int) c.points.size(); ++i)
    {
        const float mx = (c.points[i].x + c.points[i + 1].x) * 0.5f;
        const float my = c.evaluate(mx);
        if (toScreen(mx, my).getDistanceFrom(s) < pointRadius + 3.0f)
            return i;
    }
    return -1;
}

void CurveEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff15181d));
    g.fillRoundedRectangle(bounds, 6.0f);

    // Grid (quarters)
    g.setColour(juce::Colour(0xff262b33));
    for (int i = 1; i < 4; ++i)
    {
        const float gx = toScreen(i / 4.0f, 0).x;
        g.drawVerticalLine((int) gx, 4.0f, bounds.getHeight() - 4.0f);
        const float gy = toScreen(0, i / 4.0f).y;
        g.drawHorizontalLine((int) gy, 4.0f, bounds.getWidth() - 4.0f);
    }

    const auto& c = proc.getCurve();

    // Curve path + fill under it
    juce::Path path;
    const int steps = juce::jmax(64, getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / (float) steps;
        const auto pt = toScreen(x, c.evaluate(x));
        if (i == 0) path.startNewSubPath(pt);
        else        path.lineTo(pt);
    }

    juce::Path fill(path);
    fill.lineTo(toScreen(1.0f, 0.0f));
    fill.lineTo(toScreen(0.0f, 0.0f));
    fill.closeSubPath();
    g.setColour(juce::Colour(0x332f7fbf));
    g.fillPath(fill);

    g.setColour(juce::Colour(0xff4da3e0));
    g.strokePath(path, juce::PathStrokeType(2.2f));

    // Playhead cursor
    const float phase = proc.currentPhase.load();
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    const float cx = toScreen(phase, 0).x;
    g.drawVerticalLine((int) cx, 4.0f, bounds.getHeight() - 4.0f);

    // Tension handles (hollow) at segment midpoints
    for (int i = 0; i + 1 < (int) c.points.size(); ++i)
    {
        const float mx = (c.points[i].x + c.points[i + 1].x) * 0.5f;
        const auto p = toScreen(mx, c.evaluate(mx));
        g.setColour(juce::Colour(0xff4da3e0));
        g.drawEllipse(p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f, 1.5f);
    }

    // Points (filled)
    for (const auto& pt : c.points)
    {
        const auto p = toScreen(pt.x, pt.y);
        g.setColour(juce::Colour(0xff4da3e0));
        g.fillEllipse(p.x - pointRadius, p.y - pointRadius,
                      pointRadius * 2.0f, pointRadius * 2.0f);
    }
}

void CurveEditor::mouseDown(const juce::MouseEvent& e)
{
    auto& c = proc.getCurve();
    const auto pos = e.position;

    const int pi = hitPoint(pos);

    if (e.mods.isRightButtonDown())
    {
        // Delete point (but never the first/last)
        if (pi > 0 && pi < (int) c.points.size() - 1)
        {
            const juce::SpinLock::ScopedLockType sl(proc.curveLock);
            c.points.erase(c.points.begin() + pi);
            proc.curveChanged();
            repaint();
        }
        return;
    }

    if (pi >= 0) { dragPoint = pi; return; }

    const int ti = hitTension(pos);
    if (ti >= 0)
    {
        dragTension = ti;
        tensionDragStartY = pos.y;
        tensionStartValue = c.points[(size_t) ti].tension;
    }
}

void CurveEditor::mouseDrag(const juce::MouseEvent& e)
{
    auto& c = proc.getCurve();

    if (dragPoint >= 0)
    {
        const auto n = toNorm(e.position);
        const juce::SpinLock::ScopedLockType sl(proc.curveLock);
        auto& p = c.points[(size_t) dragPoint];
        p.y = n.y;
        // First and last points are locked to x=0 / x=1
        if (dragPoint > 0 && dragPoint < (int) c.points.size() - 1)
        {
            const float lo = c.points[(size_t) dragPoint - 1].x + 0.005f;
            const float hi = c.points[(size_t) dragPoint + 1].x - 0.005f;
            p.x = juce::jlimit(lo, hi, n.x);
        }
        proc.curveChanged();
        repaint();
        return;
    }

    if (dragTension >= 0)
    {
        const float delta = (e.position.y - tensionDragStartY) / 80.0f;
        const auto& a = c.points[(size_t) dragTension];
        const auto& b = c.points[(size_t) dragTension + 1];
        // Dragging the handle toward a segment endpoint should bend the curve
        // toward it regardless of whether the segment rises or falls.
        const float dir = (b.y >= a.y) ? 1.0f : -1.0f;
        const juce::SpinLock::ScopedLockType sl(proc.curveLock);
        c.points[(size_t) dragTension].tension =
            juce::jlimit(-1.0f, 1.0f, tensionStartValue + dir * delta);
        proc.curveChanged();
        repaint();
    }
}

void CurveEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (hitPoint(e.position) >= 0) return;

    const auto n = toNorm(e.position);
    const juce::SpinLock::ScopedLockType sl(proc.curveLock);
    proc.getCurve().points.push_back({ n.x, n.y, 0.0f });
    proc.getCurve().sortPoints();
    proc.curveChanged();
    repaint();
}

// ============================ ShaperEditor ============================

ShaperEditor::ShaperEditor(ShaperProcessor& p)
    : AudioProcessorEditor(&p), proc(p), curveEditor(p)
{
    addAndMakeVisible(curveEditor);

    rateBox.addItemList({ "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" }, 1);
    addAndMakeVisible(rateBox);
    rateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        proc.apvts, "rate", rateBox);

    for (auto* s : { &mix, &smooth })
    {
        s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
        addAndMakeVisible(*s);
    }
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc.apvts, "mix", mix);
    smoothAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc.apvts, "smooth", smooth);

    for (auto* l : { &rateL, &mixL, &smoothL })
    {
        l->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*l);
    }

    setSize(620, 360);
    setResizable(true, true);
    setResizeLimits(480, 280, 1400, 900);
}

void ShaperEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1b1e24));
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("SideKick Shaper", 16, 8, 250, 24, juce::Justification::left);
    g.setColour(juce::Colours::grey);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("double-click: add point   right-click: delete   drag hollow handle: bend",
               getLocalBounds().removeFromTop(34).withTrimmedLeft(200),
               juce::Justification::centredRight);
}

void ShaperEditor::resized()
{
    auto area = getLocalBounds().reduced(16);
    area.removeFromTop(28); // title

    auto controls = area.removeFromBottom(84);
    area.removeFromBottom(8);
    curveEditor.setBounds(area);

    auto rateArea = controls.removeFromLeft(120);
    rateL.setBounds(rateArea.removeFromTop(16));
    rateBox.setBounds(rateArea.removeFromTop(26));

    controls.removeFromLeft(16);
    auto mixArea = controls.removeFromLeft(90);
    mixL.setBounds(mixArea.removeFromTop(16));
    mix.setBounds(mixArea);

    controls.removeFromLeft(8);
    auto smoothArea = controls.removeFromLeft(90);
    smoothL.setBounds(smoothArea.removeFromTop(16));
    smooth.setBounds(smoothArea);
}
