#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// Rotary knob with a caption and tooltip.
struct Knob : juce::Component
{
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;

    Knob (const juce::String& name, double lo, double hi, double def, double step, const juce::String& tip, const juce::String& suffix = {})
    {
        slider.setRange (lo, hi, step); slider.setValue (def, juce::dontSendNotification); slider.setDoubleClickReturnValue (true, def);
        slider.setTextValueSuffix (suffix); slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18); slider.setTooltip (tip + " (double-click to reset)");
        label.setText (name, juce::dontSendNotification); label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, pfui::dim); label.setTooltip (tip);
        addAndMakeVisible (slider); addAndMakeVisible (label);
    }
    void resized() override { auto r = getLocalBounds(); label.setBounds (r.removeFromTop (16)); slider.setBounds (r); }
    void set (double v) { slider.setValue (v, juce::dontSendNotification); }
};

// Combo box with a caption and tooltip.
struct Choice : juce::Component
{
    juce::Label label; juce::ComboBox box;
    Choice (const juce::String& name, const juce::StringArray& items, const juce::String& tip)
    {
        label.setText (name, juce::dontSendNotification); label.setColour (juce::Label::textColourId, pfui::dim); label.setTooltip (tip);
        box.addItemList (items, 1); box.setSelectedId (1, juce::dontSendNotification); box.setTooltip (tip);
        addAndMakeVisible (label); addAndMakeVisible (box);
    }
    void resized() override { auto r = getLocalBounds(); label.setBounds (r.removeFromTop (16)); box.setBounds (r.removeFromTop (28)); }
    int get() const { return box.getSelectedId() - 1; }
    void set (int i) { box.setSelectedId (i + 1, juce::dontSendNotification); }
};

// "Short <—o—> Long" style macro slider.
struct Macro : juce::Component
{
    juce::Slider s { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Label lo, hi; float last = 0.5f;   // last value, so changes can be applied as deltas
    Macro (const juce::String& a, const juce::String& b, const juce::String& tip)
    {
        s.setRange (0, 1, 0.01); s.setValue (0.5, juce::dontSendNotification); s.setDoubleClickReturnValue (true, 0.5); s.setTooltip (tip);
        lo.setText (a, juce::dontSendNotification); hi.setText (b, juce::dontSendNotification);
        lo.setJustificationType (juce::Justification::centredRight); hi.setJustificationType (juce::Justification::centredLeft);
        lo.setColour (juce::Label::textColourId, pfui::dim); hi.setColour (juce::Label::textColourId, pfui::dim);
        addAndMakeVisible (s); addAndMakeVisible (lo); addAndMakeVisible (hi);
    }
    void resized() override { auto r = getLocalBounds(); lo.setBounds (r.removeFromLeft (70)); hi.setBounds (r.removeFromRight (80)); s.setBounds (r); }
};

// Draws a waveform as min/max columns.
inline void drawWave (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& a, juce::Colour c)
{
    g.setColour (c);
    if (a.empty() || r.getWidth() < 2) return;
    const int w = (int) r.getWidth();
    for (int x = 0; x < w; ++x)
    {
        const size_t i0 = a.size() * (size_t) x / (size_t) w, i1 = std::max (i0 + 1, a.size() * (size_t) (x + 1) / (size_t) w);
        float mn = 0, mx = 0;
        for (size_t i = i0; i < i1 && i < a.size(); ++i) { mn = std::min (mn, a[i]); mx = std::max (mx, a[i]); }
        const float cy = r.getCentreY(), h = r.getHeight() * 0.5f;
        g.drawVerticalLine ((int) r.getX() + x, cy - mx * h, cy - mn * h + 1.f);
    }
}

// Clickable thumbnail of one generated kick.
struct KickTile : juce::Component
{
    KickTile (PulseForgeProcessor& p, int i) : proc (p), index (i) { setTooltip ("Click to select and audition this kick variation"); }
    std::function<void (int)> onClick;
    void paint (juce::Graphics& g) override
    {
        const bool has = index < (int) proc.kicks.size(), sel = has && index == proc.selectedKick;
        auto r = getLocalBounds().toFloat().reduced (2);
        g.setColour (sel ? pfui::panel2.brighter (0.1f) : pfui::panel2); g.fillRoundedRectangle (r, 6.f);
        g.setColour (sel ? pfui::accent : pfui::grid); g.drawRoundedRectangle (r, 6.f, sel ? 2.f : 1.f);
        if (has) drawWave (g, r.reduced (6, 14), proc.kicks[(size_t) index].audio, sel ? pfui::accent : pfui::dim);
        g.setColour (pfui::dim); g.setFont (11.f); g.drawText ("#" + juce::String (index + 1), r.reduced (6, 2), juce::Justification::topLeft);
    }
    void mouseDown (const juce::MouseEvent&) override { if (index < (int) proc.kicks.size() && onClick) onClick (index); }
    PulseForgeProcessor& proc; int index;
};

// Drag this onto FL Studio to drop the generated MIDI / WAV file.
struct DragZone : juce::Component
{
    DragZone (juce::String text, std::function<juce::File()> make, std::function<void()> fail, const juce::String& tip)
        : label (std::move (text)), makeFile (std::move (make)), onFail (std::move (fail)) { setTooltip (tip); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        const auto c = isEnabled() ? pfui::accent2 : pfui::grid;
        g.setColour (pfui::panel2); g.fillRoundedRectangle (r, 6.f);
        g.setColour (c); g.drawRoundedRectangle (r, 6.f, 1.5f);
        g.setColour (isEnabled() ? pfui::text : pfui::dim); g.setFont (13.f); g.drawText (label, r, juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || e.getDistanceFromDragStart() < 6) return;
        dragged = true;
        auto f = makeFile();
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        else if (onFail) onFail();
    }
    juce::String label; std::function<juce::File()> makeFile; std::function<void()> onFail; bool dragged = false;
};

// Services the panels need from the editor.
struct PanelHost
{
    virtual ~PanelHost() = default;
    virtual void showStatus (const juce::String& msg, bool isError) = 0;
    virtual void runWithStatus (const juce::String& busy, std::function<juce::String()> work) = 0;   // shows "busy…", runs work, shows result
    virtual void chooseSaveFile (const juce::String& title, const juce::File& def, const juce::String& pattern, std::function<void (const juce::File&)> onChosen) = 0;
};
