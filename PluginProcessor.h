#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/FileWriters.h"
#include "Engine/KickEngine.h"
#include "Engine/MelodyEngine.h"

class PulseForgeProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    enum class MelodyAction { Generate, Variation, Simplify };
    struct KickVariation { pf::KickParams params; std::vector<float> audio; };
    struct Snapshot { pf::MelodyParams mp; std::vector<pf::Note> notes; pf::KickParams kp; };

    PulseForgeProcessor();

    // ---- state (written on the UI thread under dataLock, read by the audio thread under try-lock)
    pf::MelodyParams melodyParams;
    std::vector<pf::Note> notes;
    pf::KickParams kickParams;
    std::vector<KickVariation> kicks;
    int selectedKick = -1;
    juce::CriticalSection dataLock;

    // ---- preview transport
    std::atomic<int> previewMode { 0 };            // 0 off, 1 melody, 2 kick
    std::atomic<bool> paused { false }, loopMelody { true }, loopKick { false };
    std::atomic<double> playBeat { 0.0 };
    std::atomic<float> previewGain { 0.8f };
    bool autoPreview = true, liveMelody = true;
    uint32_t melodySeed = 1;
    std::unique_ptr<juce::PropertiesFile> settings;

    template <class F> void edit (F&& f) { const juce::ScopedLock sl (dataLock); f(); }

    // ---- melody
    bool generateMelody (MelodyAction a);          // false if nothing could be generated
    void notesEdited();                            // call after manual piano-roll edits
    void regenerateLive();                         // re-forms the melody with the same seed after a slider/setting change
    void playMelody(); void pauseMelody(); void stopPreview();
    bool isMelodyPlaying() const { return previewMode == 1 && ! paused; }

    // ---- kick
    void generateKicks (int count = 6);
    void selectKick (int i);
    void kickParamsChanged();                      // re-render the selected kick after a knob move
    void playKick();
    void setKickStyle (int style);                 // loads the style preset onto the sliders
    void nudgeKickMacro (int which, float oldV, float newV);
    bool isKickPlaying() const { return previewMode == 2; }

    // ---- undo / redo
    void beginEdit(); void undo(); void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    // ---- files
    juce::File exportFolder() const;
    void setExportFolder (const juce::File& f);
    juce::String defaultMidiName() const;
    juce::String defaultKickName() const;
    juce::Result exportMidi (const juce::File& f) const;
    juce::Result exportKick (const juce::File& f) const;     // 24-bit WAV, 48 kHz
    juce::File makeTempMidi() const;                          // for drag & drop
    juce::File makeTempKick() const;
    std::unique_ptr<juce::XmlElement> toXml() const;
    juce::Result fromXml (const juce::XmlElement& x);
    juce::Result savePreset (const juce::File& f) const;
    juce::Result loadPreset (const juce::File& f);

    // ---- juce::AudioProcessor
    const juce::String getName() const override { return "PulseForge"; }
    void prepareToPlay (double sr, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    struct Voice
    {
        bool on = false; double p1 = 0, p2 = 0, inc = 0; int left = 0; float env = 0, vel = 0, lp = 0;
        float tick()
        {
            p1 += inc; if (p1 >= 1.0) p1 -= 1.0;
            p2 += inc * 1.007; if (p2 >= 1.0) p2 -= 1.0;
            lp += 0.35f * (float) ((2 * p1 - 1) + (2 * p2 - 1) - lp);
            if (left > 0) { --left; env = std::min (1.f, env + 0.01f); } else { env *= 0.9985f; if (env < 0.001f) on = false; }
            return lp * env * vel * 0.12f;
        }
    };
    void renderKickAudio (KickVariation& k) const;
    void apply (const Snapshot& s);
    Snapshot capture() const { return { melodyParams, notes, kickParams }; }

    std::vector<Snapshot> undoStack, redoStack;
    double sampleRate = 44100.0;
    // audio-thread-only
    Voice voices[16]; double beatPos = 0.0; size_t nextIdx = 0; int kickPos = -1;
    std::atomic<bool> notesDirty { false }, resetPending { false }, kickTrigger { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PulseForgeProcessor)
};
