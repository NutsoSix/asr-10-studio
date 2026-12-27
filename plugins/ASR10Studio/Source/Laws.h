// ESTIMATED LAWS - the one place for numbers the ASR-10 keeps in its boot ROM.
//
// The OS disk does not contain them (it calls into the ROM at $FFFC6xxx for the sound chip and the
// envelopes), so these come from the closest relative we can read, the EPS-16 PLUS ROM. The two
// machines share the envelope layout (five levels, five times), the 0..99 times and the 0..127
// cutoffs. If real ASR-10 ROM values turn up, this is the only file that has to change.
#pragma once
#include <algorithm>
#include <cmath>

namespace eps
{
constexpr double kTick = 0.012;          // the ROM's LFO table is exact 0.05..20 Hz at a 12 ms tick

inline double envTicks (int t)           // 1..6 ticks, then doubling every ten steps
{
    t = std::clamp (t, 0, 99);
    if (t <= 6) return t;
    if (t <= 9) return 6.0 + (t - 6) * 0.6667;
    return 8.0 * std::pow (2.0, (t - 9) / 10.0);
}
inline float volumeDb (float v)          // 0..127 through the ROM's volume curve (4-bit exponent, 4-bit mantissa)
{
    float c;
    if (v <= 1) c = 0; else if (v <= 17) c = 8 * (v - 1); else if (v <= 33) c = 128 + 4 * (v - 17);
    else if (v <= 65) c = 192 + 1.5f * (v - 33); else c = 240 + 0.2419f * (v - 65);
    return (c - 255.0f) * 0.37629f;
}
inline float volumeGain (float v) { return v <= 0.0f ? 0.0f : std::pow (10.0f, volumeDb (v) * 0.05f) * std::min (1.0f, v); }

inline float cutoffK (float fc)          // 0..127 -> filter coefficient 0..1, every 32nd entry of the ROM's curve
{
    static const float t[33] = { 0,7,17,28,42,59,81,107,139,179,229,289,362,452,559,689,844,1026,1237,1479,1750,2045,2356,2671,2976,3255,3497,3694,3846,3956,4031,4076,4095 };
    const float x = std::clamp (fc, 0.0f, 127.0f) * (32.0f / 127.0f);
    const int i = std::min (31, (int) x); const float f = x - (float) i;
    return (t[i] + (t[i + 1] - t[i]) * f) / 4096.0f;
}

inline double lfoHz (int r) { return r < 20 ? 1.0 / (20 - r) : 1.0 + 0.25 * (r - 19); }   // LFO and NOISE RATE, 0..99

// Feedback of a high-pass pole. The ES5506 halves the coefficient and adds one half (after MAME).
inline float highpassK (float fc) { return 1.0f - 0.5f * cutoffK (fc); }

constexpr int kVoices44 = 23, kVoices30 = 31;       // the machine's own limits at 44.1 and 29.76 kHz
}
