#pragma once
#include "Widgets.h"

// Editable piano roll: click empty space = add note, drag = move, drag right edge = resize, right-click / double-click = delete.
class PianoRoll : public juce::Component, private juce::Timer
{
public:
    explicit PianoRoll (PulseForgeProcessor& p) : proc (p)
    {
        setTooltip ("Piano roll – click to add a note, drag to move, drag a note's right edge to resize, right-click or double-click to delete.");
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (pfui::panel);
        const auto [lo, hi] = range();
        const float rowH = (float) getHeight() / (float) (hi - lo + 1);
        const double total = proc.melodyParams.totalBeats();
        for (int pitch = lo; pitch <= hi; ++pitch)
        {
            const float y = yOf (pitch); const int pc = pitch % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            g.setColour (black ? pfui::bg.withAlpha (0.55f) : pfui::panel2.withAlpha (0.35f)); g.fillRect (keyW, y, (float) getWidth() - keyW, rowH);
            g.setColour (black ? juce::Colours::black : juce::Colour (0xffd9dde8)); g.fillRect (0.f, y, keyW - 2, rowH - 1);
            if (pc == 0) { g.setColour (juce::Colours::black); g.setFont (juce::jmin (11.f, rowH + 2)); g.drawText ("C" + juce::String (pitch / 12), 2, (int) y, (int) keyW - 6, (int) rowH, juce::Justification::centredRight); }
        }
        for (int i = 0; i <= (int) (total * 4); ++i)
        {
            g.setColour (pfui::grid.withAlpha (i % 16 == 0 ? 1.f : i % 4 == 0 ? 0.7f : 0.3f));
            g.drawVerticalLine ((int) xOf (i * 0.25), 0.f, (float) getHeight());
        }
        for (auto& n : proc.notes)
        {
            auto r = juce::Rectangle<float> (xOf (n.start), yOf (n.pitch) + 1, std::max (3.f, xOf (n.start + n.length) - xOf (n.start) - 1), rowH - 2);
            g.setColour (pfui::accent.withAlpha (0.45f + 0.55f * (float) n.velocity / 127.f)); g.fillRoundedRectangle (r, 3.f);
            g.setColour (pfui::accent.brighter (0.4f)); g.drawRoundedRectangle (r, 3.f, 1.f);
        }
        if (proc.previewMode == 1)
        {
            g.setColour (pfui::accent2); g.fillRect (xOf (proc.playBeat), 0.f, 2.f, (float) getHeight());
        }
        if (proc.notes.empty())
        {
            g.setColour (pfui::dim); g.setFont (16.f);
            g.drawText ("Press GENERATE to create a melody – or click here to draw notes by hand", getLocalBounds(), juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitNote (e.position);
        setMouseCursor (h >= 0 && e.position.x > xOf (proc.notes[(size_t) h].start + proc.notes[(size_t) h].length) - 7 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragIdx = -1; undoPushed = false;
        const int hit = hitNote (e.position);
        if (e.mods.isPopupMenu() || (hit >= 0 && e.getNumberOfClicks() > 1))
        {
            if (hit >= 0) { proc.beginEdit(); proc.edit ([&] { proc.notes.erase (proc.notes.begin() + hit); }); proc.notesEdited(); repaint(); }
            return;
        }
        if (hit >= 0)
        {
            const auto& n = proc.notes[(size_t) hit]; dragIdx = hit;
            resizing = e.position.x > xOf (n.start + n.length) - 7; grabBeat = beatAt (e.position.x) - n.start; return;
        }
        if (e.position.x < keyW) return;
        const auto rg = range(); const int lo = rg.first, hi = rg.second; const double total = proc.melodyParams.totalBeats();
        proc.beginEdit(); undoPushed = true;
        pf::Note n; n.start = juce::jlimit (0.0, total - 0.25, snap (beatAt (e.position.x))); n.length = std::min (0.5, total - n.start);
        n.pitch = juce::jlimit (lo, hi, pitchAt (e.position.y)); n.velocity = 100;
        proc.edit ([&] { proc.notes.push_back (n); });
        dragIdx = (int) proc.notes.size() - 1; resizing = false; grabBeat = 0; repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragIdx < 0 || dragIdx >= (int) proc.notes.size() || (! undoPushed && e.getDistanceFromDragStart() < 3)) return;
        if (! undoPushed) { proc.beginEdit(); undoPushed = true; }
        const auto rg = range(); const int lo = rg.first, hi = rg.second; const double total = proc.melodyParams.totalBeats();
        proc.edit ([&] {
            auto& n = proc.notes[(size_t) dragIdx];
            if (resizing) n.length = juce::jlimit (0.25, total - n.start, snap (beatAt (e.position.x)) - n.start);
            else { n.start = juce::jlimit (0.0, total - n.length, snap (beatAt (e.position.x) - grabBeat)); n.pitch = juce::jlimit (lo, hi, pitchAt (e.position.y)); }
        });
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { if (undoPushed) proc.notesEdited(); dragIdx = -1; undoPushed = false; repaint(); }

private:
    void timerCallback() override { if (proc.previewMode == 1) repaint(); }
    std::pair<int, int> range() const
    {
        const auto& p = proc.melodyParams;
        int lo = 12 * (p.octave + 1), hi = lo + 12 * p.octaveSpan - 1;
        for (auto& n : proc.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        return { std::max (0, lo - 1), std::min (127, hi + 1) };
    }
    float xOf (double beat) const { return keyW + (float) (beat / proc.melodyParams.totalBeats()) * ((float) getWidth() - keyW); }
    double beatAt (float x) const { return (double) (x - keyW) / ((double) getWidth() - keyW) * proc.melodyParams.totalBeats(); }
    float yOf (int pitch) const { const auto [lo, hi] = range(); return (float) (hi - pitch) * (float) getHeight() / (float) (hi - lo + 1); }
    int pitchAt (float y) const { const auto [lo, hi] = range(); return hi - (int) std::floor (y / ((float) getHeight() / (float) (hi - lo + 1))); }
    static double snap (double b) { return std::round (b * 4.0) / 4.0; }
    int hitNote (juce::Point<float> pt) const
    {
        const float rowH = (float) getHeight() / (float) (range().second - range().first + 1);
        for (int i = (int) proc.notes.size(); --i >= 0;)
        {
            const auto& n = proc.notes[(size_t) i];
            if (juce::Rectangle<float> (xOf (n.start), yOf (n.pitch), std::max (6.f, xOf (n.start + n.length) - xOf (n.start)), rowH).contains (pt)) return i;
        }
        return -1;
    }

    PulseForgeProcessor& proc;
    static constexpr float keyW = 44.f;
    int dragIdx = -1; bool resizing = false, undoPushed = false; double grabBeat = 0;
};
