// PulseForge – kick synthesis (pure C++, no JUCE dependency)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace pf
{
inline const char* const kKickStyles[] = { "Hardstyle", "Hardcore", "Rawstyle", "Reverse Bass", "Punchy", "Distorted",
                                           "Uptempo Hardcore", "Gabber", "Terror", "Frenchcore", "Industrial",
                                           "PVC Kick", "Piep", "Zaag", "Piepzaag", "Microwave", "Colorkick", "Stoomboot", "Custom" };
constexpr int kNumKickStyles = 19, kCustomKick = 18, kReverseKick = 3;

struct KickParams
{
    int style = 0;
    float tail = 0.5f, dirt = 0.5f, bright = 0.5f, aggression = 0.5f;   // character macros (0..1, 0.5 = neutral)
    int rootNote = 29;                                                  // tail pitch (MIDI), F1 by default
    float pitchEnv = 40.f, pitchEnvMs = 45.f, tailTune = 0.f, pitchCurve = 1.f;   // semitones, ms, semitones, envelope shape
    // timbre layers (0 = off): saw tail, FM beep, harmonic overtones, ship-horn layer, hollow pipe resonance
    float saw = 0.f, fm = 0.f, harm = 0.f, horn = 0.f, hollow = 0.f;
    float beep = 0.f, beepTune = 24.f;   // clean sine "piep" layer and its pitch in semitones above the tail
    float punch = 0.6f, click = 0.5f, decayMs = 450.f, drive = 0.6f, distortion = 0.6f, tone = 0.55f, volume = 0.9f;
};

inline float c01 (float v) { return std::clamp (v, 0.f, 1.f); }

inline void applyStyle (KickParams& k)
{
    k.tailTune = 0.f; k.saw = k.fm = k.harm = k.horn = k.hollow = k.beep = 0.f; k.beepTune = 24.f;
    auto timbre = [&] (float saw, float fm, float harm, float horn, float hollow, float beep = 0.f) { k.saw = saw; k.fm = fm; k.harm = harm; k.horn = horn; k.hollow = hollow; k.beep = beep; };
    auto set = [&] (int root, float env, float envMs, float decay, float punch, float drive, float dist, float tone, float click, float curve)
    { k.rootNote = root; k.pitchEnv = env; k.pitchEnvMs = envMs; k.decayMs = decay; k.punch = punch; k.drive = drive; k.distortion = dist; k.tone = tone; k.click = click; k.pitchCurve = curve; };
    switch (k.style)
    {   //          root env  envMs decay punch drive dist  tone  click curve
        case 0:  set (29, 40,  45,   450,  .60f, .60f, .60f, .50f, .40f, 1.0f); break;   // hardstyle
        case 1:  set (31, 48,  30,   280,  .80f, .80f, .85f, .65f, .55f, 1.0f); break;   // hardcore
        case 2:  set (28, 36,  70,   550,  .50f, .70f, .75f, .40f, .30f, 1.0f); break;   // rawstyle
        case 3:  set (29, 12,  60,   380,  .00f, .50f, .45f, .35f, .00f, 1.0f); break;   // reverse bass
        case 4:  set (33, 30,  30,   180,  .90f, .30f, .15f, .70f, .50f, 1.0f); break;   // punchy
        case 5:  set (29, 40,  50,   400,  .60f, .90f, 1.0f, .55f, .40f, 1.0f); break;   // distorted
        case 6:  set (31, 52,  25,   230,  .85f, .85f, .90f, .65f, .60f, 0.8f); break;   // uptempo hardcore
        case 7:  set (30, 55,  35,   330,  .90f, 1.0f, 1.0f, .55f, .50f, 0.7f); break;   // gabber: long distorted thud
        case 8:  set (33, 56,  20,   190,  1.0f, .95f, 1.0f, .75f, .80f, 0.7f); break;   // terror: short, brutal
        case 9:  set (32, 48,  28,   260,  .70f, .90f, .95f, .60f, .45f, 1.2f); break;   // frenchcore: rounder, tuned tail
        case 10: set (34, 44,  18,   210,  .80f, .80f, .85f, .80f, .70f, 0.8f); break;   // industrial: metallic and bright
        case 11: set (35, 36,  22,   240,  .80f, .70f, .80f, .75f, .60f, 0.8f); timbre (0,    0,    .20f, 0,    .75f);      break;   // PVC: hollow pipe ring
        case 12: set (32, 46,  28,   320,  .75f, .85f, .85f, .60f, .45f, 0.9f); timbre (0,    0,    0,    0,    0,    .85f); k.beepTune = 24.f; break;   // piep: clean beep tone on the tail
        case 13: set (32, 48,  26,   300,  .80f, .90f, .90f, .70f, .45f, 0.8f); timbre (.90f, 0,    .10f, 0,    0);         break;   // zaag: buzzing saw kick
        case 14: set (32, 50,  26,   320,  .80f, .90f, .90f, .75f, .50f, 0.8f); timbre (.85f, 0,    .20f, 0,    0,    .70f); k.beepTune = 24.f; break;   // piepzaag: saw body + beep on top
        case 15: set (36, 40,  22,   220,  .70f, .80f, .85f, .85f, .50f, 0.8f); timbre (0,    .70f, .10f, 0,    .25f);      k.tailTune = 7.f;  break;   // microwave: metallic FM beep
        case 16: set (33, 46,  30,   420,  .75f, .85f, .75f, .65f, .40f, 1.1f); timbre (.20f, 0,    .70f, 0,    0);         break;   // colorkick: tuned, harmonic tail
        case 17: set (31, 44,  30,   520,  .75f, .90f, .85f, .55f, .40f, 1.0f); timbre (.30f, 0,    .20f, .85f, 0);         break;   // stoomboot: ship-horn tail
        default: break;   // custom: keep current settings
    }
}

// Applies the change of one character macro (0 tail, 1 clean/distorted, 2 dark/bright, 3 soft/aggressive) from oldV to newV.
// Working on the *difference* means the macros nudge your current sliders instead of resetting them.
inline void applyMacroDelta (KickParams& k, int which, float oldV, float newV)
{
    const float d = newV - oldV;
    switch (which)
    {
        case 0: k.decayMs = std::clamp (k.decayMs * (0.55f + 0.9f * newV) / (0.55f + 0.9f * oldV), 60.f, 1200.f); k.tail = newV; break;
        case 1: k.distortion = c01 (k.distortion + d * 0.7f); k.dirt = newV; break;
        case 2: k.tone = c01 (k.tone + d * 0.7f); k.bright = newV; break;
        default: k.drive = c01 (k.drive + d * 0.5f); k.punch = c01 (k.punch + d * 0.5f); k.aggression = newV; break;
    }
}

// Style preset + character macros (deterministic).
inline void buildKick (KickParams& k)
{
    if (k.style == kCustomKick) return;
    const float m[4] = { k.tail, k.dirt, k.bright, k.aggression };
    applyStyle (k);
    for (int i = 0; i < 4; ++i) applyMacroDelta (k, i, 0.5f, m[i]);
}

// One variation: buildKick plus seeded random jitter.
inline void generate (KickParams& k, uint32_t seed)
{
    std::mt19937 rng (seed);
    auto R = [&] (float a, float b) { return std::uniform_real_distribution<float> (a, b) (rng); };
    buildKick (k);
    k.pitchEnv   = std::clamp (k.pitchEnv + R (-5.f, 5.f), 0.f, 60.f);
    k.pitchEnvMs = std::clamp (k.pitchEnvMs * R (.85f, 1.2f), 5.f, 200.f);
    k.tailTune   = std::clamp (k.tailTune + R (-.25f, .25f), -12.f, 12.f);
    k.decayMs    = std::clamp (k.decayMs * R (.9f, 1.1f), 60.f, 1200.f);
    k.punch      = c01 (k.punch * R (.9f, 1.1f));
    k.tone       = c01 (k.tone + R (-.05f, .05f));
    k.pitchCurve = std::clamp (k.pitchCurve * R (.9f, 1.1f), 0.4f, 2.5f);
}

// Renders a mono kick. Peak level is normalised to `volume`.
inline std::vector<float> render (const KickParams& k, double sr)
{
    const double tailLen = std::clamp (k.decayMs, 40.f, 1500.f) * 0.001;
    const int N = (int) ((tailLen + 0.06) * sr);
    std::vector<float> y ((size_t) N, 0.f);
    const double fTail  = 440.0 * std::pow (2.0, (k.rootNote + k.tailTune - 69.0) / 12.0);
    const double fStart = fTail * std::pow (2.0, k.pitchEnv / 12.0);
    const double tau = std::max (0.002, (double) k.pitchEnvMs * 0.001);
    const double curve = std::clamp ((double) k.pitchCurve, 0.4, 2.5);
    const bool rev = k.style == kReverseKick;
    const double cutoff = std::min (250.0 * std::pow (2.0, k.tone * 6.3), sr * 0.45);
    const double a = 1.0 - std::exp (-2.0 * 3.14159265358979 * cutoff / sr);
    const double pre = 1.0 + k.drive * 5.0, dist = k.distortion;
    std::mt19937 rng (12345);
    std::uniform_real_distribution<double> noise (-1.0, 1.0);
    double bph = 0, phase = 0, mph = 0, h1 = 0, h2 = 0, lp1 = 0, lp2 = 0, hx = 0, hy = 0;
    constexpr double twoPi = 6.28318530717959;
    const double fHorn = fTail * 4.0;
    const double fBeep = fTail * std::pow (2.0, k.beepTune / 12.0);                                       // ship horn sits well above the sub tail
    const int combLen = std::clamp ((int) (sr / (fTail * 12.0)), 2, 4096);  // hollow pipe resonance
    std::vector<double> comb ((size_t) combLen, 0.0); int ci = 0;
    const double combG = k.hollow * 0.9;
    auto sawOf = [&] (double ph) { const double u = ph / twoPi; return 2.0 * (u - std::floor (u)) - 1.0; };

    for (int i = 0; i < N; ++i)
    {
        const double t = i / sr;
        double f, env;
        if (rev) { f = fTail + (fStart - fTail) * std::exp (-std::pow (std::max (0.0, tailLen - t) / tau, curve)); env = t < tailLen ? std::pow (t / tailLen, 2.2) : 0.0; }
        else     { f = fTail + (fStart - fTail) * std::exp (-std::pow (t / tau, curve));
                   env = std::exp (-6.9 * t / tailLen) * std::min (1.0, t / 0.0008) * (1.0 + k.punch * 1.5 * std::exp (-t / 0.012)); }
        phase += twoPi * f / sr;
        double osc = std::sin (phase);
        if (k.fm > 0.f) { mph += twoPi * f * 2.76 / sr; osc = std::sin (phase + k.fm * 4.0 * std::sin (mph) * std::exp (-3.0 * t / tailLen)); }
        if (k.saw > 0.f) osc = (1.0 - k.saw) * osc + k.saw * 0.8 * sawOf (phase);
        if (k.harm > 0.f) osc += k.harm * (0.5 * std::sin (2.0 * phase) + 0.33 * std::sin (3.0 * phase));
        double src = osc * env;
        if (k.horn > 0.f)
        {
            h1 += twoPi * fHorn / sr; h2 += twoPi * fHorn * 1.4983 / sr;   // root + fifth, like a ship's horn chord
            src += k.horn * 0.6 * 0.5 * (sawOf (h1) + sawOf (h2)) * (1.0 - std::exp (-t / 0.03)) * std::exp (-4.5 * t / tailLen);
        }
        if (k.hollow > 0.f)
        {
            const double in = src + k.hollow * 0.8 * noise (rng) * std::exp (-t / 0.0008);
            const double c = in + combG * comb[(size_t) ci]; comb[(size_t) ci] = c; ci = (ci + 1) % combLen;
            src = c * (1.0 - 0.5 * combG);
        }
        double x = std::tanh (src * pre);
        const double hard = std::clamp (x * (1.0 + dist * 7.0), -1.0, 1.0);
        x = x * (1.0 - dist) + hard * dist;
        if (! rev) x += k.click * 0.5 * noise (rng) * std::exp (-t / 0.0015);
        if (k.beep > 0.f)   // pure sine "piep", added after the distortion so it stays clean
        {
            bph += twoPi * fBeep / sr;
            x += k.beep * 0.45 * std::sin (bph) * (1.0 - std::exp (-t / 0.004)) * std::exp (-3.5 * t / tailLen);
        }
        lp1 += a * (x - lp1); lp2 += a * (lp1 - lp2);
        const double out = lp2 - hx + 0.995 * hy;   // DC blocker
        hx = lp2; hy = out;
        y[(size_t) i] = (float) out;
    }
    const int fade = std::min (N, (int) (0.005 * sr));
    for (int i = 0; i < fade; ++i) y[(size_t) (N - 1 - i)] *= (float) i / (float) fade;
    float peak = 0.f;
    for (float v : y) peak = std::max (peak, std::abs (v));
    if (peak < 1e-9f) return y;
    const float gain = std::clamp (k.volume, 0.01f, 1.f) / peak;
    for (float& v : y) v *= gain;
    return y;
}
} // namespace pf
