#include "PluginEditor.h"

PulseForgeEditor::PulseForgeEditor (PulseForgeProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    setResizable (true, true); setResizeLimits (980, 700, 1800, 1100); setSize (1100, 780);

    melody = new MelodyPanel (proc, *this); kick = new KickPanel (proc, *this); settingsPanel = new SettingsPanel (proc, *this);
    tabs.setTabBarDepth (34);
    tabs.addTab ("Melody Maker", pfui::bg, melody, true);
    tabs.addTab ("Kick Builder", pfui::bg, kick, true);
    tabs.addTab ("Settings", pfui::bg, settingsPanel, true);
    addAndMakeVisible (tabs);

    for (auto* b : { &undoBtn, &redoBtn, &saveBtn, &loadBtn }) addAndMakeVisible (b);
    undoBtn.setTooltip ("Undo the last change (melody, notes or kick settings)."); redoBtn.setTooltip ("Redo.");
    saveBtn.setTooltip ("Save melody + kick settings as a .pfpreset file."); loadBtn.setTooltip ("Load a .pfpreset file.");
    undoBtn.onClick = [this] { proc.undo(); }; redoBtn.onClick = [this] { proc.redo(); };

    saveBtn.onClick = [this] {
        chooseSaveFile ("Save preset", proc.exportFolder().getChildFile ("Presets").getChildFile ("My preset.pfpreset"), "*.pfpreset", [this] (const juce::File& f) {
            auto r = proc.savePreset (f.withFileExtension ("pfpreset")); showStatus (r.wasOk() ? "Preset saved: " + f.getFileName() : r.getErrorMessage(), r.failed());
        });
    };
    loadBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Load preset", proc.exportFolder().getChildFile ("Presets"), "*.pfpreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            auto r = proc.loadPreset (fc.getResult()); showStatus (r.wasOk() ? "Preset loaded: " + fc.getResult().getFileName() : r.getErrorMessage(), r.failed());
        });
    };

    status.setJustificationType (juce::Justification::centredRight); addAndMakeVisible (status);
    hint.setText ("Welcome to PulseForge!  1) Pick a genre and mood   2) Press GENERATE   3) Click the piano roll to edit notes   "
                  "4) Drag the MIDI chip into FL Studio.  Hover any control for help.", juce::dontSendNotification);
    hint.setColour (juce::Label::textColourId, pfui::bg); hint.setColour (juce::Label::backgroundColourId, pfui::accent); hint.setJustificationType (juce::Justification::centredLeft);
    hint.setFont (juce::Font (juce::FontOptions (14.f)));
    hintOk.onClick = [this] { proc.settings->setValue ("onboardingSeen", true); proc.settings->saveIfNeeded(); resized(); };
    addAndMakeVisible (hint); addAndMakeVisible (hintOk);

    proc.addChangeListener (this);
    startTimerHz (10);
    resized();
}

PulseForgeEditor::~PulseForgeEditor() { proc.removeChangeListener (this); setLookAndFeel (nullptr); }

void PulseForgeEditor::paint (juce::Graphics& g)
{
    g.fillAll (pfui::bg);
    g.setColour (pfui::accent); g.setFont (juce::Font (juce::FontOptions (22.f, juce::Font::bold))); g.drawText ("PULSE", 16, 8, 70, 32, juce::Justification::centredLeft);
    g.setColour (pfui::accent2); g.drawText ("FORGE", 80, 8, 70, 32, juce::Justification::centredLeft);
}

void PulseForgeEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (48).reduced (8, 8);
    bar.removeFromLeft (150);
    for (auto* b : { &undoBtn, &redoBtn, &saveBtn, &loadBtn }) { b->setBounds (bar.removeFromLeft (b == &saveBtn || b == &loadBtn ? 100 : 64)); bar.removeFromLeft (6); }
    status.setBounds (bar);
    const bool showHint = hintVisible();
    hint.setVisible (showHint); hintOk.setVisible (showHint);
    if (showHint) { auto h = r.removeFromTop (34); hintOk.setBounds (h.removeFromRight (80).reduced (6)); hint.setBounds (h); }
    tabs.setBounds (r);
}

void PulseForgeEditor::showStatus (const juce::String& msg, bool isError)
{
    status.setColour (juce::Label::textColourId, isError ? pfui::accent2 : pfui::accent);
    status.setText (msg, juce::dontSendNotification);
    statusUntil = juce::Time::getMillisecondCounter() + (isError ? 8000u : 4000u);
    if (isError) DBG ("PulseForge: " << msg);
}

void PulseForgeEditor::runWithStatus (const juce::String& busy, std::function<juce::String()> work)
{
    status.setColour (juce::Label::textColourId, pfui::dim);
    status.setText (busy + "...", juce::dontSendNotification); statusUntil = juce::Time::getMillisecondCounter() + 60000u;
    status.repaint();
    juce::Timer::callAfterDelay (60, [safe = juce::Component::SafePointer<PulseForgeEditor> (this), work] {
        if (safe == nullptr) return;
        const auto msg = work();
        safe->showStatus (msg, msg.startsWithIgnoreCase ("Could not"));
    });
}

void PulseForgeEditor::chooseSaveFile (const juce::String& title, const juce::File& def, const juce::String& pattern, std::function<void (const juce::File&)> onChosen)
{
    chooser = std::make_unique<juce::FileChooser> (title, def, pattern);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [onChosen] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) onChosen (fc.getResult()); });
}

void PulseForgeEditor::changeListenerCallback (juce::ChangeBroadcaster*) { refreshAll(); }

void PulseForgeEditor::refreshAll()
{
    melody->refresh(); kick->refresh(); settingsPanel->refresh();
    if (hint.isVisible() != hintVisible()) resized();
}

void PulseForgeEditor::timerCallback()
{
    undoBtn.setEnabled (proc.canUndo()); redoBtn.setEnabled (proc.canRedo());
    if (statusUntil != 0 && juce::Time::getMillisecondCounter() > statusUntil) { status.setText ({}, juce::dontSendNotification); statusUntil = 0; }
}
