#pragma once
#include "PianoRoll.h"

// ===================================================================== Melody Maker
class MelodyPanel : public juce::Component, private juce::Timer
{
public:
    MelodyPanel (PulseForgeProcessor& p, PanelHost& h)
        : proc (p), host (h), roll (p),
          feel ("Tempo feel", { "Slow tempo", "Mid-tempo", "Uptempo", "Custom BPM" }, "Quick tempo presets (90 / 128 / 160 BPM). Pick Custom BPM to type your own."),
          genre ("Genre", juce::StringArray (pf::kGenres, pf::kNumGenres), "Shapes the rhythm and note length. Uptempo Hardcore, Frenchcore and Terror suit 190+ BPM. 'All of the above' picks a random style each time."),
          mood ("Mood", juce::StringArray (pf::kMoods, 7), "Sets how the melody moves: direction, leaps, repetition and velocity. Custom = neutral, use Density and Complexity."),
          key ("Key", juce::StringArray (pf::kKeys, 12), "Root note of the scale."),
          scale ("Scale", juce::StringArray (pf::kScales, 7), "Which notes the melody may use."),
          bars ("Length", { "1 bar", "2 bars", "4 bars", "8 bars" }, "Length of the melody."),
          oct ("Octave", 1, 6, 4, 1, "Lowest octave of the note range (FL Studio naming: C5 = middle C)."),
          span ("Range", 1, 4, 2, 1, "How many octaves the melody may span.", " oct"),
          density ("Density", 0, 1, 0.5, 0.01, "How many notes are played. Low = sparse, high = busy."),
          complexity ("Complexity", 0, 1, 0.5, 0.01, "Low = repetitive and simple. High = more leaps and changes from bar to bar."),
          lengthK ("Note length", 0, 1, 0.5, 0.01, "Short and stabby (left) to long and sustained (right)."),
          leapK ("Leaps", 0, 1, 0.5, 0.01, "Stepwise and smooth (left) to big jumps (right)."),
          repK ("Repetition", 0, 1, 0.5, 0.01, "Constantly changing pitches (left) to hypnotic repeated notes (right)."),
          syncK ("Syncopation", 0, 1, 0.5, 0.01, "Straight on-beat notes (left) to off-beat / syncopated rhythm (right)."),
          velK ("Velocity", 0, 1, 0.5, 0.01, "Softer (left) to harder-hitting (right) notes."),
          drag ("Drag MIDI  >>  FL Studio", [this] { return proc.makeTempMidi(); }, [this] { host.showStatus ("Nothing to drag yet – press Generate first.", true); },
                "Drag this onto FL Studio's Channel Rack or Piano roll. If dragging doesn't work in your setup, use Export MIDI.")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &feel, &genre, &mood, &key, &scale, &bars, &oct, &span, &density, &complexity, &lengthK, &leapK, &repK, &syncK, &velK, &roll, &drag })
            addAndMakeVisible (c);
        addAndMakeVisible (bpm); addAndMakeVisible (bpmLabel);
        bpmLabel.setText ("BPM", juce::dontSendNotification); bpmLabel.setColour (juce::Label::textColourId, pfui::dim);
        bpm.setRange (40, 260, 1); bpm.setTooltip ("Tempo in beats per minute. Drag, or double-click to type a value.");
        for (auto* b : { &generate, &regen, &vary, &simplify, &play, &stop, &exportBtn }) addAndMakeVisible (b);
        addAndMakeVisible (loopBtn);
        pfui::primary (generate); generate.setTooltip ("Create a brand-new melody from the settings above.");
        regen.setTooltip ("Roll a fresh melody with exactly the same settings.");
        vary.setTooltip ("Keep the character of the current melody but change some notes and rhythms.");
        simplify.setTooltip ("Thin out the current melody: fewer notes, calmer leaps.");
        play.setTooltip ("Preview the melody with the built-in synth. Use your own FL instrument by dragging the MIDI out.");
        stop.setTooltip ("Stop the preview and return to the start."); loopBtn.setTooltip ("Loop the preview.");
        exportBtn.setTooltip ("Save the melody as a .mid file you can drag into FL Studio.");
        loopBtn.setToggleState (true, juce::dontSendNotification);

        auto hookChoice = [this] (Choice& c, auto setter) { c.box.onChange = [this, &c, setter] { proc.beginEdit(); proc.edit ([&] { setter (proc.melodyParams, c.get()); }); proc.regenerateLive(); roll.repaint(); }; };
        hookChoice (genre, [] (pf::MelodyParams& m, int v) { m.genre = v; });
        hookChoice (mood,  [] (pf::MelodyParams& m, int v) { m.mood = v; });
        hookChoice (key,   [] (pf::MelodyParams& m, int v) { m.key = v; });
        hookChoice (scale, [] (pf::MelodyParams& m, int v) { m.scale = v; });
        hookChoice (bars,  [] (pf::MelodyParams& m, int v) { m.bars = pf::kBarOptions[juce::jlimit (0, 3, v)]; });
        auto hookKnob = [this] (Knob& k, auto setter) {
            k.slider.onDragStart = [this] { proc.beginEdit(); };
            k.slider.onValueChange = [this, &k, setter] { if (! k.slider.isMouseButtonDown()) proc.beginEdit(); proc.edit ([&] { setter (proc.melodyParams, (float) k.slider.getValue()); }); proc.regenerateLive(); roll.repaint(); };
        };
        hookKnob (oct,        [] (pf::MelodyParams& m, float v) { m.octave = (int) v; });
        hookKnob (span,       [] (pf::MelodyParams& m, float v) { m.octaveSpan = (int) v; });
        hookKnob (density,    [] (pf::MelodyParams& m, float v) { m.density = v; });
        hookKnob (complexity, [] (pf::MelodyParams& m, float v) { m.complexity = v; });
        hookKnob (lengthK,    [] (pf::MelodyParams& m, float v) { m.gate = v; });
        hookKnob (leapK,      [] (pf::MelodyParams& m, float v) { m.leap = v; });
        hookKnob (repK,       [] (pf::MelodyParams& m, float v) { m.repeat = v; });
        hookKnob (syncK,      [] (pf::MelodyParams& m, float v) { m.sync = v; });
        hookKnob (velK,       [] (pf::MelodyParams& m, float v) { m.velocity = v; });

        feel.box.onChange = [this] {
            proc.beginEdit(); proc.edit ([&] { proc.melodyParams.bpm = pf::feelToBpm (feel.get(), proc.melodyParams.bpm); });
            bpm.setValue (proc.melodyParams.bpm, juce::dontSendNotification);
        };
        bpm.onDragStart = [this] { proc.beginEdit(); };
        bpm.onValueChange = [this] {
            if (! bpm.isMouseButtonDown()) proc.beginEdit();
            proc.edit ([&] { proc.melodyParams.bpm = bpm.getValue(); });
            feel.set (bpm.getValue() == 90 ? 0 : bpm.getValue() == 128 ? 1 : bpm.getValue() == 160 ? 2 : 3);
        };

        auto doGenerate = [this] (PulseForgeProcessor::MelodyAction a, const juce::String& busy, const juce::String& done) {
            host.runWithStatus (busy, [this, a, done] {
                if (! proc.generateMelody (a)) return juce::String ("Could not generate a melody with these settings – try a wider octave range.");
                if (proc.autoPreview) proc.playMelody();
                return done + " – " + juce::String ((int) proc.notes.size()) + " notes";
            });
        };
        generate.onClick = [=] { doGenerate (PulseForgeProcessor::MelodyAction::Generate, "Generating melody", "Melody generated"); };
        regen.onClick    = [=] { doGenerate (PulseForgeProcessor::MelodyAction::Generate, "Regenerating melody", "New melody rolled"); };
        vary.onClick     = [=] { doGenerate (PulseForgeProcessor::MelodyAction::Variation, "Creating variation", "Variation created"); };
        simplify.onClick = [=] { doGenerate (PulseForgeProcessor::MelodyAction::Simplify, "Simplifying", "Melody simplified"); };
        play.onClick = [this] { if (proc.isMelodyPlaying()) proc.pauseMelody(); else proc.playMelody(); };
        stop.onClick = [this] { proc.stopPreview(); };
        loopBtn.onClick = [this] { proc.loopMelody = loopBtn.getToggleState(); };
        exportBtn.onClick = [this] {
            host.chooseSaveFile ("Export MIDI", proc.exportFolder().getChildFile (proc.defaultMidiName()), "*.mid", [this] (const juce::File& f) {
                auto r = proc.exportMidi (f);
                host.showStatus (r.wasOk() ? "MIDI exported: " + f.getFullPathName() : r.getErrorMessage(), r.failed());
            });
        };
        refresh(); startTimerHz (10);
    }

    void refresh()
    {
        const auto& m = proc.melodyParams;
        genre.set (m.genre); mood.set (m.mood); key.set (m.key); scale.set (m.scale);
        bars.set (m.bars == 1 ? 0 : m.bars == 2 ? 1 : m.bars == 4 ? 2 : 3);
        oct.set (m.octave); span.set (m.octaveSpan); density.set (m.density); complexity.set (m.complexity);
        lengthK.set (m.gate); leapK.set (m.leap); repK.set (m.repeat); syncK.set (m.sync); velK.set (m.velocity);
        bpm.setValue (m.bpm, juce::dontSendNotification); feel.set (m.bpm == 90 ? 0 : m.bpm == 128 ? 1 : m.bpm == 160 ? 2 : 3);
        roll.repaint(); updateButtons();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        auto top = r.removeFromTop (48); const int w = top.getWidth() / 7;
        feel.setBounds (top.removeFromLeft (w).reduced (4, 0));
        auto cell = top.removeFromLeft (w).reduced (4, 0); bpmLabel.setBounds (cell.removeFromTop (16)); bpm.setBounds (cell.removeFromTop (28));
        for (auto* c : { &genre, &mood, &key, &scale }) c->setBounds (top.removeFromLeft (w).reduced (4, 0));
        bars.setBounds (top.reduced (4, 0));
        auto row2 = r.removeFromTop (100);
        std::initializer_list<juce::Component*> ks { &oct, &span, &density, &complexity, &lengthK, &leapK, &repK, &syncK, &velK };
        const int kw = row2.getWidth() / (int) ks.size();
        for (auto* k : ks) k->setBounds (row2.removeFromLeft (kw));
        auto btns = r.removeFromTop (50).reduced (0, 4);
        generate.setBounds (btns.removeFromLeft (200)); btns.removeFromLeft (10);
        for (auto* b : { &regen, &vary, &simplify }) { b->setBounds (btns.removeFromLeft (120)); btns.removeFromLeft (8); }
        auto bottom = r.removeFromBottom (36);
        play.setBounds (bottom.removeFromLeft (90)); bottom.removeFromLeft (6); stop.setBounds (bottom.removeFromLeft (80)); bottom.removeFromLeft (10); loopBtn.setBounds (bottom.removeFromLeft (80));
        exportBtn.setBounds (bottom.removeFromRight (130)); bottom.removeFromRight (8); drag.setBounds (bottom.removeFromRight (240));
        roll.setBounds (r.reduced (0, 6));
    }

private:
    void timerCallback() override { updateButtons(); }
    void updateButtons()
    {
        const bool has = ! proc.notes.empty();
        for (auto* b : { &regen, &vary, &simplify, &play, &stop, &exportBtn }) b->setEnabled (b == &regen || has);
        drag.setEnabled (has); drag.repaint();
        play.setButtonText (proc.isMelodyPlaying() ? "Pause" : "Play");
    }

    PulseForgeProcessor& proc; PanelHost& host; PianoRoll roll;
    Choice feel, genre, mood, key, scale, bars; Knob oct, span, density, complexity, lengthK, leapK, repK, syncK, velK;
    juce::Slider bpm { juce::Slider::LinearBar, juce::Slider::TextBoxInside }; juce::Label bpmLabel;
    juce::TextButton generate { "GENERATE" }, regen { "Regenerate" }, vary { "Variation" }, simplify { "Simplify" }, play { "Play" }, stop { "Stop" }, exportBtn { "Export MIDI" };
    juce::ToggleButton loopBtn { "Loop" }; DragZone drag;
};

// ===================================================================== Kick Builder
class KickPanel : public juce::Component, private juce::Timer
{
public:
    KickPanel (PulseForgeProcessor& p, PanelHost& h)
        : proc (p), host (h),
          style ("Kick style", juce::StringArray (pf::kKickStyles, pf::kNumKickStyles), "Picking a style loads its sound onto the sliders below, so you can fine-tune it. Uptempo Hardcore, Gabber, Terror, Frenchcore and Industrial are made for 190+ BPM. PVC, Piep, Zaag, Piepzaag, Microwave, Colorkick and Stoomboot use the Timbre sliders. Custom keeps your settings."),
          tail ("Short", "Long tail", "Short or long tail"), dirt ("Clean", "Distorted", "Clean or distorted"),
          bright ("Dark", "Bright", "Dark or bright"), aggr ("Soft", "Aggressive", "Soft or aggressive"),
          root ("Root note", 24, 48, 29, 1, "Pitch of the kick's tail. Tune it to the key of your bassline. Shown in FL Studio note names (C5 = middle C)."),
          pEnv ("Pitch env", 0, 60, 40, 0.1, "How far above the root the pitch starts. More = a longer 'zap' at the start.", " st"),
          pTime ("Env time", 5, 200, 45, 1, "How fast the pitch falls to the root note.", " ms"),
          tune ("Tail tune", -12, 12, 0, 0.01, "Fine-tune the tail relative to the root note.", " st"),
          curve ("Pitch curve", 0.4, 2.5, 1.0, 0.01, "Shape of the pitch drop. Low = fast initial zap, high = slower, rounder sweep."),
          punch ("Punch", 0, 1, 0.6, 0.01, "Strength of the initial hit."),
          click ("Click", 0, 1, 0.5, 0.01, "Amount of noisy transient at the very start."), decay ("Decay", 60, 1200, 450, 1, "Length of the kick body and tail.", " ms"),
          drive ("Drive", 0, 1, 0.6, 0.01, "Soft saturation before the distortion stage."), dist ("Distortion", 0, 1, 0.6, 0.01, "Hard clipping – the characteristic hardstyle crunch."),
          tone ("Tone", 0, 1, 0.55, 0.01, "Low-pass filter: lower = darker, higher = brighter."), volume ("Volume", 0, 1, 0.9, 0.01, "Peak level of the rendered kick."),
          sawK ("Saw", 0, 1, 0, 0.01, "Blends a sawtooth into the kick: the buzzy 'zaag' sound. Combine with Beep for 'piepzaag'."),
          fmK ("FM", 0, 1, 0, 0.01, "Metallic FM beep on the tail - the 'microwave' kick sound."),
          harmK ("Harmonics", 0, 1, 0, 0.01, "Adds overtones to the tail so it sounds tuned and coloured ('colorkick'). Set the pitch with Root note / Tail tune."),
          hornK ("Horn", 0, 1, 0, 0.01, "Adds a ship's-horn chord (root + fifth) to the tail - the 'stoomboot' kick."),
          hollowK ("Hollow", 0, 1, 0, 0.01, "Hollow pipe resonance - the 'PVC' kick sound. Higher = more ringing."),
          beepK ("Beep", 0, 1, 0, 0.01, "Adds a clean sine 'piep' tone on the tail (not distorted)."),
          beepTuneK ("Beep pitch", 0, 48, 24, 1, "Pitch of the beep in semitones above the kick tail.", " st"),
          drag ("Drag WAV  >>  FL Studio", [this] { return proc.makeTempKick(); }, [this] { host.showStatus ("Nothing to drag yet – press Generate first.", true); },
                "Drag this onto FL Studio's Channel Rack or a Playlist track. If dragging doesn't work, use Export WAV.")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &style, &tail, &dirt, &bright, &aggr, &root, &pEnv, &pTime, &tune, &curve, &punch, &click, &decay, &drive, &dist, &tone, &volume, &sawK, &fmK, &harmK, &hornK, &hollowK, &beepK, &beepTuneK, &drag })
            addAndMakeVisible (c);
        for (auto& t : tiles) { t = std::make_unique<KickTile> (proc, (int) (&t - tiles)); addAndMakeVisible (*t); t->onClick = [this] (int i) { proc.selectKick (i); proc.playKick(); }; }
        for (auto* b : { &generate, &play, &stop, &saveBtn, &exportBtn }) addAndMakeVisible (b);
        addAndMakeVisible (loopBtn);
        root.slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 5); };
        pfui::primary (generate); generate.setTooltip ("Generate 6 kick variations from the style and character settings.");
        play.setTooltip ("Play the selected kick (also plays when you hit any key from FL Studio's piano roll)."); stop.setTooltip ("Stop the preview.");
        loopBtn.setTooltip ("Repeat the kick once per beat at the Melody Maker's BPM."); saveBtn.setTooltip ("Save the selected kick into your PulseForge export folder.");
        exportBtn.setTooltip ("Choose where to save the selected kick as a 24-bit WAV.");

        style.box.onChange = [this] { proc.setKickStyle (style.get()); };   // loads the preset onto the sliders and auditions it
        auto hookMacro = [this] (Macro& m, int which) {
            m.s.onDragStart = [this] { proc.beginEdit(); };
            m.s.onDragEnd = [this] { proc.playKick(); };
            m.s.onValueChange = [this, &m, which] {
                if (! m.s.isMouseButtonDown()) proc.beginEdit();
                const float v = (float) m.s.getValue();
                proc.nudgeKickMacro (which, m.last, v); m.last = v;   // nudges the current sliders, keeps your manual tweaks
            };
        };
        hookMacro (tail, 0); hookMacro (dirt, 1); hookMacro (bright, 2); hookMacro (aggr, 3);
        auto hookKnob = [this] (Knob& kn, auto setter) {
            kn.slider.onDragStart = [this] { proc.beginEdit(); };
            kn.slider.onValueChange = [this, &kn, setter] {
                if (! kn.slider.isMouseButtonDown()) proc.beginEdit();
                proc.edit ([&] { setter (proc.kickParams, (float) kn.slider.getValue()); });
                proc.kickParamsChanged(); repaint();
            };
            kn.slider.onDragEnd = [this] { proc.playKick(); };   // audition after each tweak
        };
        hookKnob (root,   [] (pf::KickParams& k, float v) { k.rootNote = (int) v; });  hookKnob (pEnv,  [] (pf::KickParams& k, float v) { k.pitchEnv = v; });
        hookKnob (pTime,  [] (pf::KickParams& k, float v) { k.pitchEnvMs = v; });      hookKnob (tune,  [] (pf::KickParams& k, float v) { k.tailTune = v; });
        hookKnob (punch,  [] (pf::KickParams& k, float v) { k.punch = v; });           hookKnob (decay, [] (pf::KickParams& k, float v) { k.decayMs = v; });
        hookKnob (drive,  [] (pf::KickParams& k, float v) { k.drive = v; });           hookKnob (dist,  [] (pf::KickParams& k, float v) { k.distortion = v; });
        hookKnob (tone,   [] (pf::KickParams& k, float v) { k.tone = v; });            hookKnob (volume, [] (pf::KickParams& k, float v) { k.volume = v; });
        hookKnob (sawK,   [] (pf::KickParams& k, float v) { k.saw = v; });         hookKnob (fmK,    [] (pf::KickParams& k, float v) { k.fm = v; });
        hookKnob (harmK,  [] (pf::KickParams& k, float v) { k.harm = v; });        hookKnob (hornK,  [] (pf::KickParams& k, float v) { k.horn = v; });
        hookKnob (hollowK, [] (pf::KickParams& k, float v) { k.hollow = v; });
        hookKnob (beepK,  [] (pf::KickParams& k, float v) { k.beep = v; });        hookKnob (beepTuneK, [] (pf::KickParams& k, float v) { k.beepTune = v; });
        hookKnob (curve,  [] (pf::KickParams& k, float v) { k.pitchCurve = v; });      hookKnob (click,  [] (pf::KickParams& k, float v) { k.click = v; });

        generate.onClick = [this] {
            host.runWithStatus ("Generating kicks", [this] { proc.generateKicks (6); if (proc.autoPreview) proc.playKick(); return juce::String ("6 kick variations generated – click a tile to audition"); });
        };
        play.onClick = [this] {
            if (proc.kicks.empty()) proc.generateKicks (6);
            proc.playKick();
        };
        stop.onClick = [this] { proc.stopPreview(); };
        loopBtn.onClick = [this] { proc.loopKick = loopBtn.getToggleState(); };
        saveBtn.onClick = [this] { auto f = proc.exportFolder().getChildFile ("Kicks").getChildFile (proc.defaultKickName()); auto r = proc.exportKick (f); host.showStatus (r.wasOk() ? "Kick saved: " + f.getFullPathName() : r.getErrorMessage(), r.failed()); };
        exportBtn.onClick = [this] {
            host.chooseSaveFile ("Export kick", proc.exportFolder().getChildFile (proc.defaultKickName()), "*.wav", [this] (const juce::File& f) {
                auto r = proc.exportKick (f); host.showStatus (r.wasOk() ? "Kick exported: " + f.getFullPathName() : r.getErrorMessage(), r.failed());
            });
        };
        refresh(); startTimerHz (10);
    }

    void refresh()
    {
        const auto& k = proc.kickParams;
        style.set (k.style); tail.s.setValue (k.tail, juce::dontSendNotification); dirt.s.setValue (k.dirt, juce::dontSendNotification);
        bright.s.setValue (k.bright, juce::dontSendNotification); aggr.s.setValue (k.aggression, juce::dontSendNotification);
        root.set (k.rootNote); pEnv.set (k.pitchEnv); pTime.set (k.pitchEnvMs); tune.set (k.tailTune); punch.set (k.punch);
        curve.set (k.pitchCurve); click.set (k.click); sawK.set (k.saw); fmK.set (k.fm); harmK.set (k.harm); hornK.set (k.horn); hollowK.set (k.hollow); beepK.set (k.beep); beepTuneK.set (k.beepTune);
        tail.last = k.tail; dirt.last = k.dirt; bright.last = k.bright; aggr.last = k.aggression;
        decay.set (k.decayMs); drive.set (k.drive); dist.set (k.distortion); tone.set (k.tone); volume.set (k.volume);
        repaint(); updateButtons();
    }

    void paint (juce::Graphics& g) override
    {
        for (auto* r : { &pitchBox, &timbreBox, &soundBox, &waveBox })
        { g.setColour (pfui::panel); g.fillRoundedRectangle (r->toFloat(), 8.f); }
        g.setColour (pfui::accent); g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
        g.drawText ("PITCH & TUNING", pitchBox.withHeight (22).reduced (10, 0), juce::Justification::centredLeft);
        g.drawText ("SOUND SHAPING", soundBox.withHeight (22).reduced (10, 0), juce::Justification::centredLeft);
        g.drawText ("TIMBRE  (PVC / PIEP / ZAAG / MICROWAVE / COLOR / STOOMBOOT)", timbreBox.withHeight (22).reduced (10, 0), juce::Justification::centredLeft);
        if (proc.selectedKick >= 0 && proc.selectedKick < (int) proc.kicks.size())
            drawWave (g, waveBox.toFloat().reduced (8), proc.kicks[(size_t) proc.selectedKick].audio, pfui::accent);
        else
        { g.setColour (pfui::dim); g.setFont (16.f); g.drawText ("Press GENERATE to create kick variations", waveBox, juce::Justification::centred); }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        auto top = r.removeFromTop (140);
        auto left = top.removeFromLeft (top.getWidth() / 2 - 6);
        style.setBounds (left.removeFromTop (48).removeFromLeft (200).reduced (4, 0));
        for (auto* m : { &tail, &dirt, &bright, &aggr }) m->setBounds (left.removeFromTop (24));
        top.removeFromLeft (12);
        generate.setBounds (top.removeFromTop (56).removeFromLeft (220)); top.removeFromTop (8);
        auto tr = top.removeFromTop (34);
        play.setBounds (tr.removeFromLeft (90)); tr.removeFromLeft (6); stop.setBounds (tr.removeFromLeft (80)); tr.removeFromLeft (10); loopBtn.setBounds (tr.removeFromLeft (80));
        r.removeFromTop (8);
        auto rowA = r.removeFromTop (120);
        pitchBox = rowA.removeFromLeft (rowA.getWidth() / 2 - 4); rowA.removeFromLeft (8); timbreBox = rowA;
        r.removeFromTop (6);
        soundBox = r.removeFromTop (120);
        auto spread = [] (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items)
        {
            const int w = area.getWidth() / (int) items.size();
            for (auto* c : items) c->setBounds (area.removeFromLeft (w));
        };
        spread (pitchBox.withTrimmedTop (22).reduced (6, 2), { &root, &pEnv, &pTime, &tune, &curve });
        spread (timbreBox.withTrimmedTop (22).reduced (6, 2), { &sawK, &fmK, &harmK, &hornK, &hollowK, &beepK, &beepTuneK });
        spread (soundBox.withTrimmedTop (22).reduced (6, 2), { &punch, &click, &decay, &drive, &dist, &tone, &volume });
        r.removeFromTop (8);
        auto bottom = r.removeFromBottom (36);
        exportBtn.setBounds (bottom.removeFromRight (120)); bottom.removeFromRight (8); saveBtn.setBounds (bottom.removeFromRight (110)); bottom.removeFromRight (8); drag.setBounds (bottom.removeFromRight (230));
        r.removeFromBottom (6);
        auto tileRow = r.removeFromBottom (80);
        const int tw = tileRow.getWidth() / 6; for (auto& t : tiles) t->setBounds (tileRow.removeFromLeft (tw));
        r.removeFromBottom (6); waveBox = r;
    }

private:
    void timerCallback() override { updateButtons(); for (auto& t : tiles) t->repaint(); }
    void updateButtons()
    {
        const bool has = ! proc.kicks.empty();
        saveBtn.setEnabled (has); exportBtn.setEnabled (has); stop.setEnabled (proc.isKickPlaying()); drag.setEnabled (has); drag.repaint();
    }

    PulseForgeProcessor& proc; PanelHost& host;
    Choice style; Macro tail, dirt, bright, aggr; Knob root, pEnv, pTime, tune, curve, punch, click, decay, drive, dist, tone, volume, sawK, fmK, harmK, hornK, hollowK, beepK, beepTuneK;
    std::unique_ptr<KickTile> tiles[6];
    juce::TextButton generate { "GENERATE" }, play { "Play" }, stop { "Stop" }, saveBtn { "Save kick" }, exportBtn { "Export WAV" };
    juce::ToggleButton loopBtn { "Loop" }; DragZone drag; juce::Rectangle<int> pitchBox, timbreBox, soundBox, waveBox;
};

// ===================================================================== Settings
class SettingsPanel : public juce::Component
{
public:
    SettingsPanel (PulseForgeProcessor& p, PanelHost& h) : proc (p), host (h)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &folderLabel, &chooseBtn, &openBtn, &autoPrev, &liveToggle, &gainLabel, &gain, &hintBtn, &help }) addAndMakeVisible (c);
        folderLabel.setColour (juce::Label::textColourId, pfui::text);
        chooseBtn.setTooltip ("Default folder for exports, saved kicks and presets."); openBtn.setTooltip ("Open the export folder in Explorer / Finder.");
        liveToggle.setToggleState (proc.liveMelody, juce::dontSendNotification);
        liveToggle.setTooltip ("When on, moving a melody slider or setting re-forms the melody instantly (same random seed, so it morphs). Turn off to protect hand-edited notes.");
        autoPrev.setToggleState (proc.autoPreview, juce::dontSendNotification);
        autoPrev.setTooltip ("Start playing a preview automatically after Generate.");
        gain.setRange (0, 1, 0.01); gain.setValue (proc.previewGain, juce::dontSendNotification); gain.setTooltip ("Level of the built-in preview sounds.");
        gainLabel.setText ("Preview volume", juce::dontSendNotification);
        help.setMultiLine (true); help.setReadOnly (true); help.setColour (juce::TextEditor::backgroundColourId, pfui::panel); help.setColour (juce::TextEditor::textColourId, pfui::dim);
        help.setColour (juce::TextEditor::outlineColourId, pfui::grid);
        help.setText ("USING PULSEFORGE IN FL STUDIO\n\n"
                      "Melodies: press Generate, edit notes in the piano roll, then drag the 'Drag MIDI' chip onto your FL instrument's Piano roll or Channel Rack, "
                      "or press Export MIDI and import the .mid (Piano roll > File > Import MIDI file).\n\n"
                      "Kicks: press Generate, click variations to audition, tweak the knobs, then drag the WAV chip into the Channel Rack / Playlist, or Export WAV and load it into FL's Sampler / Fruity Slicer.\n\n"
                      "PulseForge also plays its selected kick when it receives MIDI notes, so you can sequence it from FL's piano roll.\n\n"
                      "The built-in preview synth is only for auditioning; the exported MIDI is meant for your own FL instruments.");
        chooseBtn.onClick = [this] {
            chooser = std::make_unique<juce::FileChooser> ("Choose export folder", proc.exportFolder());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) {
                if (fc.getResult() != juce::File()) { proc.setExportFolder (fc.getResult()); refresh(); }
            });
        };
        openBtn.onClick = [this] { auto f = proc.exportFolder(); f.createDirectory(); f.revealToUser(); };
        autoPrev.onClick = [this] { proc.autoPreview = autoPrev.getToggleState(); proc.settings->setValue ("autoPreview", proc.autoPreview); proc.settings->saveIfNeeded(); };
        liveToggle.onClick = [this] { proc.liveMelody = liveToggle.getToggleState(); proc.settings->setValue ("liveMelody", proc.liveMelody); proc.settings->saveIfNeeded(); };
        gain.onValueChange = [this] { proc.previewGain = (float) gain.getValue(); };
        hintBtn.onClick = [this] { proc.settings->setValue ("onboardingSeen", false); proc.settings->saveIfNeeded(); proc.sendChangeMessage(); host.showStatus ("Welcome hint will show again.", false); };
        refresh();
    }
    void refresh() { folderLabel.setText ("Export folder:  " + proc.exportFolder().getFullPathName(), juce::dontSendNotification); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        auto row = r.removeFromTop (32); chooseBtn.setBounds (row.removeFromRight (110)); row.removeFromRight (6); openBtn.setBounds (row.removeFromRight (110)); folderLabel.setBounds (row);
        r.removeFromTop (10); autoPrev.setBounds (r.removeFromTop (28)); liveToggle.setBounds (r.removeFromTop (28)); r.removeFromTop (6);
        auto g = r.removeFromTop (28); gainLabel.setBounds (g.removeFromLeft (130)); gain.setBounds (g.removeFromLeft (280)); r.removeFromTop (10);
        hintBtn.setBounds (r.removeFromTop (30).removeFromLeft (220)); r.removeFromTop (14); help.setBounds (r);
    }
private:
    PulseForgeProcessor& proc; PanelHost& host; std::unique_ptr<juce::FileChooser> chooser;
    juce::Label folderLabel, gainLabel; juce::TextButton chooseBtn { "Choose..." }, openBtn { "Open folder" }, hintBtn { "Show welcome hint again" };
    juce::ToggleButton autoPrev { "Auto-preview after Generate" }, liveToggle { "Live sliders: re-form the melody when a setting changes" }; juce::Slider gain { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox }; juce::TextEditor help;
};
