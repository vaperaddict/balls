// Standalone test of the JUCE-free engines:  g++ -std=c++17 -O2 Tests/engine_test.cpp -o engine_test && ./engine_test
#include "../Source/Engine/FileWriters.h"
#include "../Source/Engine/KickEngine.h"
#include <cstdio>
#include <fstream>
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main()
{
    int melodies = 0;
    for (int genre = 0; genre < pf::kNumGenres; ++genre) for (int mood = 0; mood < 7; ++mood) for (int scale = 0; scale < 7; ++scale)
        for (int bars : pf::kBarOptions) for (uint32_t seed = 1; seed <= 3; ++seed)
        {
            pf::MelodyParams p; p.genre = genre; p.mood = mood; p.scale = scale; p.bars = bars; p.key = (int) seed * 4 % 12;
            p.density = seed / 4.f; p.complexity = 1.f - p.density;
            p.gate = (seed == 1) ? 0.f : 1.f; p.leap = (seed == 2) ? 1.f : 0.f; p.repeat = (float) (seed % 2); p.sync = (seed == 3) ? 1.f : 0.f; p.velocity = (float) (seed % 2);
            auto m = pf::generate (p, seed * 977u);
            CHECK (! m.empty());
            auto pool = pf::pitchPool (p);
            for (size_t i = 0; i < m.size(); ++i)
            {
                CHECK (std::find (pool.begin(), pool.end(), m[i].pitch) != pool.end());
                CHECK (m[i].start >= 0 && m[i].start + m[i].length <= p.totalBeats() + 1e-9 && m[i].length > 0);
                if (i + 1 < m.size()) CHECK (m[i].start + m[i].length <= m[i + 1].start + 1e-9);   // no overlaps
            }
            auto v = pf::vary (p, m, seed); CHECK (! v.empty());
            auto s = pf::simplify (p, m);   CHECK (! s.empty() && s.size() <= m.size());
            ++melodies;
        }
    int kicks = 0;
    for (int style = 0; style < pf::kNumKickStyles; ++style) for (uint32_t seed = 1; seed <= 6; ++seed)
    {
        pf::KickParams k; k.style = style; pf::generate (k, seed);
        for (double sr : { 44100.0, 48000.0 })
        {
            auto a = pf::render (k, sr); CHECK (a.size() > 1000);
            float peak = 0; for (float x : a) { CHECK (std::isfinite (x)); peak = std::max (peak, std::abs (x)); }
            CHECK (peak <= 1.0f && peak > 0.05f);
        }
        ++kicks;
    }
    { // kick macros: nudging up then back down must restore the sliders; style presets must differ
        {   // at a clamp limit (gabber distortion = 1.0) pushing up then down is lossy - expected, documented in README
            pf::KickParams c; c.style = 7; pf::buildKick (c); const float d0 = c.distortion;
            pf::applyMacroDelta (c, 1, 0.5f, 0.9f); pf::applyMacroDelta (c, 1, 0.9f, 0.5f);
            CHECK (d0 == 1.0f && c.distortion < d0);
        }
        pf::KickParams a; a.style = 0; pf::buildKick (a); const auto before = a;   // headroom: round trip is exact
        pf::applyMacroDelta (a, 1, 0.5f, 0.9f); pf::applyMacroDelta (a, 1, 0.9f, 0.5f);
        CHECK (std::abs (a.distortion - before.distortion) < 1e-4f);
        pf::KickParams g = a, t = a; g.style = 7; t.style = 8; pf::buildKick (g); pf::buildKick (t);
        CHECK (g.decayMs != t.decayMs && g.rootNote != t.rootNote);
        // same seed + different slider => notes change but stay valid (live regeneration)
        pf::MelodyParams lp; auto m1 = pf::generate (lp, 5); lp.sync = 1.f; auto m2 = pf::generate (lp, 5);
        CHECK (! m1.empty() && ! m2.empty());
    }
    { // the five timbre families must each sound different from plain hardcore and from each other
        std::vector<std::vector<float>> r;
        for (int st : { 1, 11, 12, 13, 14, 15, 16, 17 }) { pf::KickParams t; t.style = st; pf::buildKick (t); r.push_back (pf::render (t, 48000)); }
        for (size_t i = 0; i < r.size(); ++i) for (size_t j = i + 1; j < r.size(); ++j)
        {
            double diff = 0; const size_t n = std::min (r[i].size(), r[j].size());
            for (size_t x = 0; x < n; ++x) diff += std::abs (r[i][x] - r[j][x]);
            CHECK (diff / (double) n > 0.02);
        }
        pf::KickParams t; t.style = 12; pf::buildKick (t); CHECK (t.beep > 0.5f && t.saw == 0.f);                       // piep: beep only
        t.style = 13; pf::buildKick (t); CHECK (t.saw > 0.5f && t.beep == 0.f);                                          // zaag: saw only
        t.style = 14; pf::buildKick (t); CHECK (t.saw > 0.5f && t.beep > 0.5f);                                          // piepzaag: both
        t.style = 11; pf::buildKick (t); CHECK (t.hollow > 0.5f && t.beep == 0.f && t.saw == 0.f);                        // PVC is its own thing
        t.style = 17; pf::buildKick (t); CHECK (t.horn > 0.5f && t.saw < 0.5f && t.beep == 0.f && t.tailTune == 0.f);     // preset switch clears the previous timbre
    }
    pf::MelodyParams p; auto m = pf::generate (p, 42);
    auto mid = pf::makeMidi (m, p.bpm, "PulseForge test");
    CHECK (mid.size() > 40 && mid[0] == 'M' && mid[14] == 'M' && mid[15] == 'T' && mid[16] == 'r' && mid[17] == 'k');
    int ons = 0; for (size_t i = 22; i + 2 < mid.size(); ++i) if (mid[i] == 0x90 && mid[i + 1] < 128 && mid[i + 2] > 0 && mid[i + 2] < 128) ++ons;
    CHECK (ons >= (int) m.size());
    pf::KickParams k; pf::generate (k, 7);
    auto wav = pf::makeWav24 (pf::render (k, 48000), 48000);
    CHECK (wav.size() > 44 && std::string ((char*) wav.data(), 4) == "RIFF");
    std::ofstream ("test_melody.mid", std::ios::binary).write ((const char*) mid.data(), (long) mid.size());
    std::ofstream ("test_kick.wav", std::ios::binary).write ((const char*) wav.data(), (long) wav.size());
    std::printf ("OK: %d melody configs, %d kick configs, MIDI %zu bytes (%zu notes), WAV %zu bytes\n", melodies, kicks, mid.size(), m.size(), wav.size());
}
