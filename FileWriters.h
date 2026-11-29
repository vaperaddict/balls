// PulseForge – Standard MIDI File and 24-bit WAV writers (no JUCE dependency)
#pragma once
#include "MelodyEngine.h"
#include <cstdint>
#include <string>
#include <vector>

namespace pf
{
inline std::vector<uint8_t> makeWav24 (const std::vector<float>& s, int sr)
{
    std::vector<uint8_t> b;
    auto w32 = [&] (uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back ((uint8_t) ((v >> (8 * i)) & 255)); };
    auto w16 = [&] (uint16_t v) { b.push_back ((uint8_t) (v & 255)); b.push_back ((uint8_t) (v >> 8)); };
    auto tag = [&] (const char* t) { b.insert (b.end(), t, t + 4); };
    const uint32_t dataBytes = (uint32_t) s.size() * 3;
    tag ("RIFF"); w32 (36 + dataBytes); tag ("WAVE"); tag ("fmt "); w32 (16); w16 (1); w16 (1);
    w32 ((uint32_t) sr); w32 ((uint32_t) sr * 3); w16 (3); w16 (24); tag ("data"); w32 (dataBytes);
    for (float f : s)
    {
        const int32_t v = (int32_t) std::lround (std::clamp (f, -1.f, 1.f) * 8388607.0);
        b.push_back ((uint8_t) (v & 255)); b.push_back ((uint8_t) ((v >> 8) & 255)); b.push_back ((uint8_t) ((v >> 16) & 255));
    }
    return b;
}

inline std::vector<uint8_t> makeMidi (const std::vector<Note>& notes, double bpm, const std::string& name)
{
    constexpr int PPQ = 480;
    struct Ev { uint32_t tick; int order; uint8_t status, d1, d2; };
    std::vector<Ev> evs;
    for (auto& n : notes)
    {
        const uint32_t on = (uint32_t) std::lround (n.start * PPQ);
        const uint32_t off = std::max (on + 1, (uint32_t) std::lround ((n.start + n.length) * PPQ));
        evs.push_back ({ on, 1, 0x90, (uint8_t) std::clamp (n.pitch, 0, 127), (uint8_t) std::clamp (n.velocity, 1, 127) });
        evs.push_back ({ off, 0, 0x80, (uint8_t) std::clamp (n.pitch, 0, 127), 0 });
    }
    std::sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

    std::vector<uint8_t> t;
    auto vlq = [&] (uint32_t v) { uint8_t buf[5]; int c = 0; buf[c++] = v & 0x7F; while ((v >>= 7)) buf[c++] = (uint8_t) (0x80 | (v & 0x7F)); while (c--) t.push_back (buf[c]); };
    const uint32_t uspq = (uint32_t) std::lround (60000000.0 / std::max (20.0, bpm));
    vlq (0); t.insert (t.end(), { 0xFF, 0x51, 0x03, (uint8_t) (uspq >> 16), (uint8_t) (uspq >> 8), (uint8_t) uspq });
    vlq (0); t.insert (t.end(), { 0xFF, 0x58, 0x04, 4, 2, 24, 8 });
    vlq (0); t.insert (t.end(), { 0xFF, 0x03, (uint8_t) std::min<size_t> (name.size(), 100) });
    t.insert (t.end(), name.begin(), name.begin() + (long) std::min<size_t> (name.size(), 100));
    uint32_t last = 0;
    for (auto& e : evs) { vlq (e.tick - last); last = e.tick; t.push_back (e.status); t.push_back (e.d1); t.push_back (e.d2); }
    vlq (0); t.insert (t.end(), { 0xFF, 0x2F, 0x00 });

    std::vector<uint8_t> f = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, (uint8_t) (PPQ >> 8), (uint8_t) (PPQ & 255), 'M','T','r','k',
                               (uint8_t) (t.size() >> 24), (uint8_t) (t.size() >> 16), (uint8_t) (t.size() >> 8), (uint8_t) t.size() };
    f.insert (f.end(), t.begin(), t.end());
    return f;
}
} // namespace pf
