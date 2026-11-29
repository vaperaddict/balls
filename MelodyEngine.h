// PulseForge – melody generation (pure C++, no JUCE dependency)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace pf
{
struct Note { double start = 0.0; double length = 0.25; int pitch = 60; int velocity = 100; }; // start/length in beats

inline const char* const kGenres[] = { "Hardstyle", "Hardcore", "Techno", "Trance", "House", "Drum & Bass",
                                       "Uptempo Hardcore", "Frenchcore", "Terror", "All of the above" };
constexpr int kNumGenres = 10, kAllGenre = 9;
inline const char* const kMoods[]  = { "Dark", "Uplifting", "Aggressive", "Emotional", "Euphoric", "Mysterious", "Custom" };
inline const char* const kKeys[]   = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline const char* const kScales[] = { "Minor", "Major", "Harmonic Minor", "Phrygian", "Dorian", "Mixolydian", "Minor Pentatonic" };
inline const int kBarOptions[] = { 1, 2, 4, 8 };

struct MelodyParams
{
    double bpm = 150.0;
    int genre = 0, mood = 3, key = 9, scale = 0;   // A minor, hardstyle, emotional
    int bars = 4, octave = 4, octaveSpan = 2;
    float density = 0.5f, complexity = 0.5f;
    // shaping sliders: 0.5 = use the genre/mood default, lower/higher pushes away from it
    float gate = 0.5f, leap = 0.5f, repeat = 0.5f, sync = 0.5f, velocity = 0.5f;
    double totalBeats() const { return bars * 4.0; }
};

inline double feelToBpm (int feel, double current)   // 0 slow, 1 mid, 2 uptempo, 3 custom
{
    return feel == 0 ? 90.0 : feel == 1 ? 128.0 : feel == 2 ? 160.0 : current;
}

inline const std::vector<int>& scaleIntervals (int s)
{
    static const std::vector<std::vector<int>> t = { { 0,2,3,5,7,8,10 }, { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,11 },
        { 0,1,3,5,7,8,10 }, { 0,2,3,5,7,9,10 }, { 0,2,4,5,7,9,10 }, { 0,3,5,7,10 } };
    return t[(size_t) std::clamp (s, 0, 6)];
}

struct GenreProfile { float w[16]; float gate; };   // onset weight per 16th step, note gate
inline const GenreProfile& genreProfile (int g)
{
    static const GenreProfile t[9] = {
        { { 1,.2f,.6f,.3f, .8f,.2f,.6f,.3f, 1,.2f,.6f,.3f, .8f,.2f,.6f,.5f }, .90f },   // hardstyle
        { { 1,.6f,.8f,.6f, .9f,.6f,.8f,.6f, 1,.6f,.8f,.6f, .9f,.6f,.8f,.7f }, .70f },   // hardcore
        { { 1,.1f,.5f,.1f, .3f,.1f,.8f,.1f, .9f,.1f,.4f,.1f, .3f,.1f,.8f,.3f }, .50f },  // techno
        { { .9f,.2f,.7f,.2f, .9f,.2f,.7f,.2f, .9f,.2f,.7f,.2f, .9f,.2f,.7f,.5f }, .75f },// trance
        { { .6f,.1f,.3f,.1f, .5f,.1f,.9f,.2f, .6f,.1f,.3f,.1f, .5f,.1f,.9f,.3f }, .60f },// house
        { { 1,.1f,.3f,.1f, .2f,.1f,.5f,.6f, .3f,.1f,.9f,.1f, .5f,.2f,.4f,.3f }, .55f },  // drum & bass
        { { 1,.5f,.9f,.5f, 1,.5f,.9f,.5f, 1,.5f,.9f,.5f, 1,.5f,.9f,.7f }, .60f },        // uptempo hardcore: driving 16ths
        { { 1,.3f,.7f,.4f, .9f,.3f,.8f,.5f, 1,.3f,.7f,.4f, .9f,.3f,.8f,.6f }, .80f },    // frenchcore: rolling, melodic
        { { 1,.2f,.5f,.6f, .9f,.2f,.5f,.7f, 1,.2f,.5f,.6f, .9f,.2f,.5f,.8f }, .45f } };  // terror: sharp stabs
    return t[std::clamp (g, 0, 8)];
}

struct MoodProfile { float bias, leap, repeat; int vel; float sustain; };
inline MoodProfile moodProfile (int m)
{
    static const MoodProfile t[7] = { { -.25f,.15f,.25f, 95,1.00f }, { .30f,.25f,.15f,105,1.00f }, { 0,.35f,.40f,122,.85f },
                                      { .05f,.12f,.15f, 88,1.25f }, { .35f,.30f,.10f,110,1.00f }, { -.10f,.20f,.20f, 82,1.10f },
                                      { 0,.20f,.20f,100,1.00f } };
    return t[std::clamp (m, 0, 6)];
}

inline std::vector<int> pitchPool (const MelodyParams& p)
{
    std::vector<int> pool;
    const auto& sc = scaleIntervals (p.scale);
    const int lo = 12 * (p.octave + 1), hi = lo + 12 * std::clamp (p.octaveSpan, 1, 4);
    for (int base = 0; base <= 120; base += 12)
        for (int iv : sc) { const int m = base + p.key + iv; if (m >= lo && m < hi) pool.push_back (m); }
    std::sort (pool.begin(), pool.end());
    pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
    return pool;
}

inline bool isChordTone (int pitch, const MelodyParams& p)
{
    const auto& sc = scaleIntervals (p.scale);
    const int rel = ((pitch - p.key) % 12 + 12) % 12;
    return rel == sc[0] || rel == sc[2] || rel == sc[4];
}

// Sorts, removes duplicate onsets (monophonic lead) and derives note lengths from the gap to the next note.
inline void finalise (std::vector<Note>& n, double total, float gate)
{
    std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    n.erase (std::unique (n.begin(), n.end(), [] (const Note& a, const Note& b) { return std::abs (a.start - b.start) < 1e-6; }), n.end());
    for (size_t i = 0; i < n.size(); ++i)
    {
        const double next = i + 1 < n.size() ? n[i + 1].start : total;
        n[i].length = std::clamp ((next - n[i].start) * gate, 0.125, 2.0);
        n[i].length = std::min (n[i].length, std::max (0.125, total - n[i].start));
    }
}

inline std::vector<Note> generate (const MelodyParams& p, uint32_t seed)
{
    std::mt19937 rng (seed);
    auto U = [&] { return std::uniform_real_distribution<float> (0.f, 1.f) (rng); };
    const int g = p.genre >= kAllGenre ? (int) (rng() % (uint32_t) kAllGenre) : p.genre;
    const auto& gp = genreProfile (g);
    const auto mp = moodProfile (p.mood);
    const auto pool = pitchPool (p);
    if (pool.size() < 2) return {};
    const int n = (int) pool.size();

    int idx = n / 2;                                   // start on the root nearest the middle of the range
    for (int i = 0; i < n; ++i)
        if (((pool[(size_t) i] - p.key) % 12 + 12) % 12 == 0 && std::abs (i - n / 2) < std::abs (idx - n / 2)) idx = i;

    std::vector<std::pair<int, int>> motif;            // (16th step, pool index) for one bar
    const float dens = 0.15f + 1.35f * p.density;
    for (int s = 0; s < 16; ++s)
    {
        const float syncFactor = s % 4 == 0 ? 1.f : 0.2f + 1.6f * p.sync;   // sync slider boosts / thins off-beat notes
        float prob = std::clamp (gp.w[s] * syncFactor * dens, 0.f, 1.f);
        if (s == 0) prob = std::max (prob, 0.9f);
        if (U() >= prob) continue;
        const float dir = U() < 0.5f + mp.bias * 0.5f ? 1.f : -1.f;
        if (! motif.empty())
        {
            if (U() < mp.repeat * (1.f - p.complexity) * (p.repeat * 2.f)) { /* repeat pitch */ }
            else if (U() < mp.leap * (0.4f + p.complexity) * (p.leap * 2.f)) idx += (int) dir * (2 + (int) (rng() % 3));
            else idx += (int) dir;
        }
        idx = std::clamp (idx, 0, n - 1);
        if (s % 4 == 0 && ! isChordTone (pool[(size_t) idx], p))
            for (int d = 1; d < n; ++d)
            {
                const int a = idx - d, b = idx + d;
                if (a >= 0 && isChordTone (pool[(size_t) a], p)) { idx = a; break; }
                if (b < n && isChordTone (pool[(size_t) b], p)) { idx = b; break; }
            }
        motif.push_back ({ s, idx });
    }

    std::vector<Note> out;
    for (int b = 0; b < p.bars; ++b)
    {
        const float mut = b == 0 ? 0.f : 0.08f + 0.45f * p.complexity + (b % 4 == 3 ? 0.2f : 0.f);
        for (auto [s, i] : motif)
        {
            int ii = i;
            if (b > 0 && U() < mut)
            {
                if (U() < 0.2f * p.complexity) continue;
                ii = std::clamp (i + (U() < 0.5f ? -1 : 1) * (1 + (int) (rng() % 2)), 0, n - 1);
            }
            Note nt;
            nt.start = b * 4.0 + s * 0.25;
            nt.pitch = pool[(size_t) ii];
            nt.velocity = std::clamp (mp.vel + (int) ((p.velocity - 0.5f) * 60.f) + (int) (rng() % 11) - 5 + (s % 4 == 0 ? 8 : 0), 1, 127);
            out.push_back (nt);
        }
    }
    if (! out.empty())   // resolve to the root
    {
        int best = out.back().pitch;
        for (int pc : pool) if (((pc - p.key) % 12 + 12) % 12 == 0 && std::abs (pc - out.back().pitch) < std::abs (best - out.back().pitch)) best = pc;
        out.back().pitch = best;
    }
    finalise (out, p.totalBeats(), std::min (0.98f, gp.gate * mp.sustain * (0.4f + 1.2f * p.gate)));
    return out;
}

inline std::vector<Note> vary (const MelodyParams& p, std::vector<Note> notes, uint32_t seed)
{
    if (notes.empty()) return generate (p, seed);
    const auto pool = pitchPool (p);
    if (pool.size() < 2) return notes;
    std::mt19937 rng (seed);
    auto U = [&] { return std::uniform_real_distribution<float> (0.f, 1.f) (rng); };
    const int n = (int) pool.size();
    const double total = p.totalBeats();
    auto nearest = [&] (int pitch) { int b = 0; for (int i = 1; i < n; ++i) if (std::abs (pool[(size_t) i] - pitch) < std::abs (pool[(size_t) b] - pitch)) b = i; return b; };

    for (auto& nt : notes)
    {
        if (U() < 0.2f + 0.4f * p.complexity)
            nt.pitch = pool[(size_t) std::clamp (nearest (nt.pitch) + (U() < 0.5f ? -1 : 1) * (1 + (int) (rng() % 2)), 0, n - 1)];
        if (U() < 0.08f) nt.start = std::clamp (nt.start + (U() < 0.5f ? -0.25 : 0.25), 0.0, total - 0.25);
    }
    for (size_t i = notes.size(); i-- > 0;)
        if (notes.size() > 2 && U() < 0.1f * p.complexity) notes.erase (notes.begin() + (long) i);
    for (int k = 0, adds = 1 + (int) (rng() % 2); k < adds; ++k)
    {
        Note nt; nt.start = (double) (rng() % (uint32_t) (p.bars * 16)) * 0.25; nt.pitch = pool[rng() % (uint32_t) n]; nt.velocity = 90;
        notes.push_back (nt);
    }
    finalise (notes, total, std::min (0.98f, 0.75f * (0.4f + 1.2f * p.gate)));
    return notes;
}

inline std::vector<Note> simplify (const MelodyParams& p, const std::vector<Note>& in)
{
    std::vector<Note> out;
    for (auto& nt : in) if (std::fmod (nt.start, 0.5) < 1e-6) out.push_back (nt);   // keep 8th-grid notes
    if (out.size() == in.size())                                                    // already on-grid: thin weak beats
    {
        std::vector<Note> t;
        for (size_t i = 0; i < out.size(); ++i) if (i % 2 == 0 || std::fmod (out[i].start, 1.0) < 1e-6) t.push_back (out[i]);
        out = t;
    }
    if (out.empty() && ! in.empty()) out.push_back (in.front());
    for (size_t i = 1; i < out.size(); ++i)                                         // tame big leaps
    {
        while (out[i].pitch - out[i - 1].pitch > 7) out[i].pitch -= 12;
        while (out[i - 1].pitch - out[i].pitch > 7) out[i].pitch += 12;
    }
    finalise (out, p.totalBeats(), 0.85f);
    return out;
}
} // namespace pf
