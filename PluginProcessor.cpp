#include "PluginProcessor.h"
#include "PluginEditor.h"

PulseForgeProcessor::PulseForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    juce::PropertiesFile::Options o;
    o.applicationName = "PulseForge"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (o);
    autoPreview = settings->getBoolValue ("autoPreview", true);
    liveMelody = settings->getBoolValue ("liveMelody", true);
}

void PulseForgeProcessor::prepareToPlay (double sr, int)
{
    if (sr > 0) sampleRate = sr;
    const juce::ScopedLock sl (dataLock);
    for (auto& k : kicks) renderKickAudio (k);   // re-render at the host sample rate so pitch stays correct
    resetPending = true;
}

juce::AudioProcessorEditor* PulseForgeProcessor::createEditor() { return new PulseForgeEditor (*this); }

// ------------------------------------------------------------------ audio
void PulseForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    for (const auto m : midi) if (m.getMessage().isNoteOn()) kickTrigger = true;   // play the kick from FL's piano roll / keyboard
    midi.clear();

    const juce::CriticalSection::ScopedTryLockType lock (dataLock);
    if (! lock.isLocked()) return;

    const int num = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const float gain = previewGain.load();
    const int mode = previewMode.load();

    if (resetPending.exchange (false)) { beatPos = 0; nextIdx = 0; for (auto& v : voices) v.on = false; }
    if (notesDirty.exchange (false))
        nextIdx = (size_t) (std::lower_bound (notes.begin(), notes.end(), beatPos, [] (const pf::Note& n, double b) { return n.start < b; }) - notes.begin());
    if (kickTrigger.exchange (false) && selectedKick >= 0 && selectedKick < (int) kicks.size()) kickPos = 0;

    const bool playing = mode == 1 && ! paused.load();
    const double inc = melodyParams.bpm / 60.0 / sampleRate, total = melodyParams.totalBeats();
    const bool loop = loopMelody.load();
    for (int s = 0; s < num; ++s)
    {
        if (playing && previewMode.load() == 1)
        {
            while (nextIdx < notes.size() && notes[nextIdx].start <= beatPos)
            {
                Voice* v = nullptr;
                for (auto& c : voices) if (! c.on) { v = &c; break; }
                if (v == nullptr) v = &voices[0];
                *v = Voice();
                v->on = true; v->vel = notes[nextIdx].velocity / 127.f;
                v->inc = juce::MidiMessage::getMidiNoteInHertz (notes[nextIdx].pitch) / sampleRate;
                v->left = std::max (1, (int) (notes[nextIdx].length / inc));
                ++nextIdx;
            }
            beatPos += inc;
            if (beatPos >= total)
            {
                if (loop) { beatPos -= total; nextIdx = 0; } else { previewMode = 0; beatPos = 0; nextIdx = 0; }
            }
        }
        float mix = 0.f;
        for (auto& v : voices) if (v.on) mix += v.tick();
        L[s] += mix * gain; if (R) R[s] += mix * gain;
    }
    if (mode == 1) playBeat = beatPos;

    if (kickPos >= 0 && selectedKick >= 0 && selectedKick < (int) kicks.size())
    {
        const auto& a = kicks[(size_t) selectedKick].audio;
        const int beatSamples = std::max (1, (int) (60.0 / melodyParams.bpm * sampleRate));
        const bool kmode = previewMode.load() == 2, kloop = loopKick.load();
        for (int s = 0; s < num && kickPos >= 0; ++s)
        {
            if (kickPos < (int) a.size()) { L[s] += a[(size_t) kickPos] * gain; if (R) R[s] += a[(size_t) kickPos] * gain; }
            ++kickPos;
            if (kmode) { if (kloop && kickPos >= beatSamples) kickPos = 0; else if (! kloop && kickPos >= (int) a.size()) { kickPos = -1; previewMode = 0; } }
            else if (kickPos >= (int) a.size()) kickPos = -1;
        }
    }
}

// ------------------------------------------------------------------ melody
bool PulseForgeProcessor::generateMelody (MelodyAction a)
{
    beginEdit();
    std::vector<pf::Note> result;
    const uint32_t seed = std::random_device{}();
    if (a == MelodyAction::Generate) melodySeed = seed;
    switch (a)
    {
        case MelodyAction::Generate:  result = pf::generate (melodyParams, melodySeed); break;
        case MelodyAction::Variation: result = pf::vary (melodyParams, notes, seed); break;
        case MelodyAction::Simplify:  result = pf::simplify (melodyParams, notes); break;
    }
    if (result.empty()) { undoStack.pop_back(); return false; }
    edit ([&] { notes = std::move (result); });
    notesDirty = true; resetPending = true;
    sendChangeMessage();
    return true;
}

void PulseForgeProcessor::notesEdited()
{
    edit ([&] { std::stable_sort (notes.begin(), notes.end(), [] (const pf::Note& a, const pf::Note& b) { return a.start < b.start; }); });
    notesDirty = true;
}

void PulseForgeProcessor::regenerateLive()
{
    if (! liveMelody || notes.empty()) return;
    auto r = pf::generate (melodyParams, melodySeed);
    if (r.empty()) return;
    edit ([&] { notes = std::move (r); });
    notesDirty = true;
}

void PulseForgeProcessor::playMelody()
{
    if (notes.empty()) return;
    if (previewMode == 1 && paused) { paused = false; return; }
    resetPending = true; paused = false; previewMode = 1;
}
void PulseForgeProcessor::pauseMelody() { if (previewMode == 1) paused = true; }
void PulseForgeProcessor::stopPreview() { previewMode = 0; paused = false; resetPending = true; playBeat = 0.0; }

// ------------------------------------------------------------------ kick
void PulseForgeProcessor::renderKickAudio (KickVariation& k) const { k.audio = pf::render (k.params, sampleRate); }

void PulseForgeProcessor::generateKicks (int count)
{
    beginEdit();
    const uint32_t seed = std::random_device{}();
    std::vector<KickVariation> list;
    for (int i = 0; i < count; ++i)
    {
        KickVariation v; v.params = kickParams; pf::generate (v.params, seed + (uint32_t) i * 7919u);
        renderKickAudio (v); list.push_back (std::move (v));
    }
    edit ([&] { kicks = std::move (list); selectedKick = 0; kickParams = kicks[0].params; });
    sendChangeMessage();
}

void PulseForgeProcessor::selectKick (int i)
{
    if (i < 0 || i >= (int) kicks.size()) return;
    edit ([&] { selectedKick = i; kickParams = kicks[(size_t) i].params; });
    sendChangeMessage();
}

void PulseForgeProcessor::kickParamsChanged()
{
    edit ([&] {
        if (selectedKick < 0 || selectedKick >= (int) kicks.size()) { kicks.clear(); kicks.push_back ({ kickParams, {} }); selectedKick = 0; }
        kicks[(size_t) selectedKick].params = kickParams;
        renderKickAudio (kicks[(size_t) selectedKick]);
    });
}

void PulseForgeProcessor::setKickStyle (int style)
{
    beginEdit();
    edit ([&] { kickParams.style = juce::jlimit (0, pf::kNumKickStyles - 1, style); pf::buildKick (kickParams); });
    kickParamsChanged();
    sendChangeMessage();   // moves the sliders to the new preset
    playKick();
}

void PulseForgeProcessor::nudgeKickMacro (int which, float oldV, float newV)
{
    edit ([&] { pf::applyMacroDelta (kickParams, which, oldV, newV); });
    kickParamsChanged();
    sendChangeMessage();
}

void PulseForgeProcessor::playKick()
{
    if (kicks.empty()) return;
    previewMode = 2; paused = false; kickTrigger = true;
}

// ------------------------------------------------------------------ undo / redo
void PulseForgeProcessor::beginEdit()
{
    undoStack.push_back (capture());
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}
void PulseForgeProcessor::apply (const Snapshot& s)
{
    edit ([&] { melodyParams = s.mp; notes = s.notes; kickParams = s.kp; });
    if (selectedKick >= 0) kickParamsChanged();
    notesDirty = true; resetPending = true;
    sendChangeMessage();
}
void PulseForgeProcessor::undo() { if (undoStack.empty()) return; redoStack.push_back (capture()); auto s = undoStack.back(); undoStack.pop_back(); apply (s); }
void PulseForgeProcessor::redo() { if (redoStack.empty()) return; undoStack.push_back (capture()); auto s = redoStack.back(); redoStack.pop_back(); apply (s); }

// ------------------------------------------------------------------ files
juce::File PulseForgeProcessor::exportFolder() const
{
    return juce::File (settings->getValue ("exportFolder", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PulseForge").getFullPathName()));
}
void PulseForgeProcessor::setExportFolder (const juce::File& f) { settings->setValue ("exportFolder", f.getFullPathName()); settings->saveIfNeeded(); }

juce::String PulseForgeProcessor::defaultMidiName() const
{
    const auto& m = melodyParams;
    return juce::File::createLegalFileName ("PulseForge_" + juce::String (m.genre >= pf::kAllGenre ? "Mixed" : pf::kGenres[m.genre]) + "_" + pf::kKeys[m.key] + "_" + juce::String (pf::kScales[m.scale]) + "_" + juce::String ((int) m.bpm) + "bpm") + ".mid";
}
juce::String PulseForgeProcessor::defaultKickName() const
{
    return juce::File::createLegalFileName ("PulseForge_Kick_" + juce::String (pf::kKickStyles[kickParams.style]) + "_" + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000)) + ".wav";
}

static juce::Result writeBytes (const juce::File& f, const std::vector<uint8_t>& d)
{
    if (! f.getParentDirectory().createDirectory()) return juce::Result::fail ("Could not create folder: " + f.getParentDirectory().getFullPathName());
    if (! f.replaceWithData (d.data(), d.size())) return juce::Result::fail ("Could not write " + f.getFullPathName() + " (is it open in another program, or is the folder read-only?)");
    return juce::Result::ok();
}

juce::Result PulseForgeProcessor::exportMidi (const juce::File& f) const
{
    if (notes.empty()) return juce::Result::fail ("There is no melody to export yet. Press Generate first.");
    return writeBytes (f, pf::makeMidi (notes, melodyParams.bpm, "PulseForge melody"));
}
juce::Result PulseForgeProcessor::exportKick (const juce::File& f) const
{
    return writeBytes (f, pf::makeWav24 (pf::render (kickParams, 48000.0), 48000));
}
juce::File PulseForgeProcessor::makeTempMidi() const
{
    if (notes.empty()) return {};
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PulseForge").getChildFile (defaultMidiName());
    return exportMidi (f).wasOk() ? f : juce::File();
}
juce::File PulseForgeProcessor::makeTempKick() const
{
    if (kicks.empty()) return {};
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PulseForge").getChildFile (defaultKickName());
    return exportKick (f).wasOk() ? f : juce::File();
}

// ------------------------------------------------------------------ state / presets
std::unique_ptr<juce::XmlElement> PulseForgeProcessor::toXml() const
{
    auto x = std::make_unique<juce::XmlElement> ("PulseForge");
    x->setAttribute ("version", 1);
    auto* m = x->createNewChildElement ("Melody");
    const auto& p = melodyParams;
    m->setAttribute ("bpm", p.bpm); m->setAttribute ("genre", p.genre); m->setAttribute ("mood", p.mood); m->setAttribute ("key", p.key);
    m->setAttribute ("scale", p.scale); m->setAttribute ("bars", p.bars); m->setAttribute ("octave", p.octave); m->setAttribute ("span", p.octaveSpan);
    m->setAttribute ("density", (double) p.density); m->setAttribute ("complexity", (double) p.complexity);
    m->setAttribute ("gate", (double) p.gate); m->setAttribute ("leap", (double) p.leap); m->setAttribute ("repeat", (double) p.repeat);
    m->setAttribute ("sync", (double) p.sync); m->setAttribute ("velocity", (double) p.velocity);
    for (auto& n : notes) { auto* e = m->createNewChildElement ("N"); e->setAttribute ("s", n.start); e->setAttribute ("l", n.length); e->setAttribute ("p", n.pitch); e->setAttribute ("v", n.velocity); }
    auto* k = x->createNewChildElement ("Kick");
    const auto& q = kickParams;
    k->setAttribute ("style", q.style); k->setAttribute ("tail", (double) q.tail); k->setAttribute ("dirt", (double) q.dirt); k->setAttribute ("bright", (double) q.bright);
    k->setAttribute ("aggr", (double) q.aggression); k->setAttribute ("root", q.rootNote); k->setAttribute ("penv", (double) q.pitchEnv); k->setAttribute ("penvms", (double) q.pitchEnvMs);
    k->setAttribute ("tune", (double) q.tailTune); k->setAttribute ("punch", (double) q.punch); k->setAttribute ("decay", (double) q.decayMs); k->setAttribute ("drive", (double) q.drive);
    k->setAttribute ("saw", (double) q.saw); k->setAttribute ("fm", (double) q.fm); k->setAttribute ("harm", (double) q.harm);
    k->setAttribute ("beep", (double) q.beep); k->setAttribute ("btune", (double) q.beepTune); k->setAttribute ("horn", (double) q.horn); k->setAttribute ("hollow", (double) q.hollow); k->setAttribute ("click", (double) q.click); k->setAttribute ("curve", (double) q.pitchCurve); k->setAttribute ("dist", (double) q.distortion); k->setAttribute ("tone", (double) q.tone); k->setAttribute ("vol", (double) q.volume);
    return x;
}

juce::Result PulseForgeProcessor::fromXml (const juce::XmlElement& x)
{
    if (! x.hasTagName ("PulseForge")) return juce::Result::fail ("This is not a PulseForge preset.");
    pf::MelodyParams p = melodyParams; pf::KickParams q = kickParams; std::vector<pf::Note> ns;
    if (auto* m = x.getChildByName ("Melody"))
    {
        p.bpm = juce::jlimit (40.0, 260.0, m->getDoubleAttribute ("bpm", p.bpm)); p.genre = juce::jlimit (0, pf::kAllGenre, m->getIntAttribute ("genre", p.genre));
        p.mood = juce::jlimit (0, 6, m->getIntAttribute ("mood", p.mood)); p.key = juce::jlimit (0, 11, m->getIntAttribute ("key", p.key));
        p.scale = juce::jlimit (0, 6, m->getIntAttribute ("scale", p.scale)); p.bars = juce::jlimit (1, 8, m->getIntAttribute ("bars", p.bars));
        p.octave = juce::jlimit (1, 6, m->getIntAttribute ("octave", p.octave)); p.octaveSpan = juce::jlimit (1, 4, m->getIntAttribute ("span", p.octaveSpan));
        p.density = (float) m->getDoubleAttribute ("density", p.density); p.complexity = (float) m->getDoubleAttribute ("complexity", p.complexity);
        p.gate = (float) m->getDoubleAttribute ("gate", p.gate); p.leap = (float) m->getDoubleAttribute ("leap", p.leap); p.repeat = (float) m->getDoubleAttribute ("repeat", p.repeat);
        p.sync = (float) m->getDoubleAttribute ("sync", p.sync); p.velocity = (float) m->getDoubleAttribute ("velocity", p.velocity);
        for (auto* e : m->getChildWithTagNameIterator ("N"))
            ns.push_back ({ e->getDoubleAttribute ("s"), juce::jmax (0.0625, e->getDoubleAttribute ("l", 0.25)), juce::jlimit (0, 127, e->getIntAttribute ("p", 60)), juce::jlimit (1, 127, e->getIntAttribute ("v", 100)) });
    }
    if (auto* k = x.getChildByName ("Kick"))
    {
        q.style = juce::jlimit (0, pf::kNumKickStyles - 1, k->getIntAttribute ("style", q.style)); q.tail = (float) k->getDoubleAttribute ("tail", q.tail); q.dirt = (float) k->getDoubleAttribute ("dirt", q.dirt);
        q.bright = (float) k->getDoubleAttribute ("bright", q.bright); q.aggression = (float) k->getDoubleAttribute ("aggr", q.aggression);
        q.rootNote = juce::jlimit (12, 72, k->getIntAttribute ("root", q.rootNote)); q.pitchEnv = (float) k->getDoubleAttribute ("penv", q.pitchEnv);
        q.pitchEnvMs = (float) k->getDoubleAttribute ("penvms", q.pitchEnvMs); q.tailTune = (float) k->getDoubleAttribute ("tune", q.tailTune);
        q.punch = (float) k->getDoubleAttribute ("punch", q.punch); q.decayMs = juce::jlimit (40.f, 1500.f, (float) k->getDoubleAttribute ("decay", q.decayMs));
        q.drive = (float) k->getDoubleAttribute ("drive", q.drive); q.distortion = (float) k->getDoubleAttribute ("dist", q.distortion);
        q.saw = (float) k->getDoubleAttribute ("saw", q.saw); q.fm = (float) k->getDoubleAttribute ("fm", q.fm); q.harm = (float) k->getDoubleAttribute ("harm", q.harm);
        q.beep = (float) k->getDoubleAttribute ("beep", q.beep); q.beepTune = (float) k->getDoubleAttribute ("btune", q.beepTune);
        q.horn = (float) k->getDoubleAttribute ("horn", q.horn); q.hollow = (float) k->getDoubleAttribute ("hollow", q.hollow);
        q.click = (float) k->getDoubleAttribute ("click", q.click); q.pitchCurve = (float) k->getDoubleAttribute ("curve", q.pitchCurve);
        q.tone = (float) k->getDoubleAttribute ("tone", q.tone); q.volume = (float) k->getDoubleAttribute ("vol", q.volume);
    }
    edit ([&] {
        melodyParams = p; notes = std::move (ns); kickParams = q;
        kicks.clear(); kicks.push_back ({ q, {} }); selectedKick = 0; renderKickAudio (kicks[0]);
    });
    notesDirty = true; resetPending = true;
    sendChangeMessage();
    return juce::Result::ok();
}

juce::Result PulseForgeProcessor::savePreset (const juce::File& f) const
{
    if (! f.getParentDirectory().createDirectory()) return juce::Result::fail ("Could not create the preset folder.");
    return toXml()->writeTo (f) ? juce::Result::ok() : juce::Result::fail ("Could not write the preset file.");
}
juce::Result PulseForgeProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return juce::Result::fail ("Could not read " + f.getFileName() + " – the file is missing or damaged.");
    beginEdit();
    auto r = fromXml (*xml);
    if (r.failed()) undoStack.pop_back();
    return r;
}

void PulseForgeProcessor::getStateInformation (juce::MemoryBlock& d) { copyXmlToBinary (*toXml(), d); }
void PulseForgeProcessor::setStateInformation (const void* data, int size) { if (auto x = getXmlFromBinary (data, size)) fromXml (*x); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PulseForgeProcessor(); }
