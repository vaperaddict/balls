#pragma once
#include "PluginProcessor.h"
#include "UI/Panels.h"

class PulseForgeEditor : public juce::AudioProcessorEditor, public PanelHost, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PulseForgeEditor (PulseForgeProcessor&);
    ~PulseForgeEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void showStatus (const juce::String& msg, bool isError) override;
    void runWithStatus (const juce::String& busy, std::function<juce::String()> work) override;
    void chooseSaveFile (const juce::String&, const juce::File&, const juce::String&, std::function<void (const juce::File&)>) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refreshAll();
    bool hintVisible() const { return ! proc.settings->getBoolValue ("onboardingSeen", false); }

    PulseForgeProcessor& proc;
    pfui::LookAndFeel lnf;
    juce::TooltipWindow tooltip { this, 500 };
    juce::TextButton undoBtn { "Undo" }, redoBtn { "Redo" }, saveBtn { "Save preset" }, loadBtn { "Load preset" }, hintOk { "Got it" };
    juce::Label status, hint;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    MelodyPanel* melody = nullptr; KickPanel* kick = nullptr; SettingsPanel* settingsPanel = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint32 statusUntil = 0;
};
