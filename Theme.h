#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace pfui
{
const juce::Colour bg { 0xff101218 }, panel { 0xff1a1d26 }, panel2 { 0xff252a38 }, grid { 0xff303647 },
                   accent { 0xff19e6c1 }, accent2 { 0xffff3d81 }, text { 0xffeef1f8 }, dim { 0xff9099ae };

struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        using namespace juce;
        setColour (ResizableWindow::backgroundColourId, bg);
        setColour (Slider::rotarySliderFillColourId, accent);       setColour (Slider::rotarySliderOutlineColourId, panel2);
        setColour (Slider::thumbColourId, text);                    setColour (Slider::trackColourId, accent);
        setColour (Slider::backgroundColourId, panel2);
        setColour (Slider::textBoxTextColourId, text);              setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextButton::buttonColourId, panel2);             setColour (TextButton::buttonOnColourId, accent);
        setColour (TextButton::textColourOffId, text);              setColour (TextButton::textColourOnId, bg);
        setColour (ToggleButton::textColourId, text);               setColour (ToggleButton::tickColourId, accent);
        setColour (ComboBox::backgroundColourId, panel2);           setColour (ComboBox::textColourId, text);
        setColour (ComboBox::outlineColourId, grid);                setColour (ComboBox::arrowColourId, accent);
        setColour (Label::textColourId, text);
        setColour (PopupMenu::backgroundColourId, panel);           setColour (PopupMenu::textColourId, text);
        setColour (PopupMenu::highlightedBackgroundColourId, accent); setColour (PopupMenu::highlightedTextColourId, bg);
        setColour (TooltipWindow::backgroundColourId, panel2);      setColour (TooltipWindow::textColourId, text);
        setColour (TooltipWindow::outlineColourId, accent);
        setColour (TabbedButtonBar::tabTextColourId, dim);          setColour (TabbedButtonBar::frontTextColourId, accent);
        setColour (TabbedComponent::backgroundColourId, bg);        setColour (TabbedComponent::outlineColourId, Colours::transparentBlack);
        setColour (AlertWindow::backgroundColourId, panel);         setColour (AlertWindow::textColourId, text);
    }
};

inline void primary (juce::TextButton& b) { b.setColour (juce::TextButton::buttonColourId, accent); b.setColour (juce::TextButton::textColourOffId, bg); }
} // namespace pfui
