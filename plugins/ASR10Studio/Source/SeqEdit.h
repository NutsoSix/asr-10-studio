// Editing a sequence. Every function works on one track: on its marked notes if there are any,
// otherwise on all of them. No framework, no state; the caller sorts nothing.
#pragma once
#include "Model.h"

namespace eps::seqedit
{
struct Dice { uint32_t s; double operator()() { s = s * 1664525u + 1013904223u; return (double) (s >> 8) / 16777216.0; } };      // 0..1

inline bool anyMarked (const Sequence& q, int track) { for (auto& e : q.events) if (e.track == track && e.sel) return true; return false; }
template <typename F> bool each (Sequence& q, int track, F&& f)
{
    const bool some = anyMarked (q, track); bool hit = false;
    for (auto& e : q.events) if (e.track == track && (e.sel || ! some)) { const int was = e.tick; f (e); if (e.tick != was) e.fine = 0; hit = true; }
    const int len = q.length(); for (auto& e : q.events) { e.tick = ((e.tick % len) + len) % len; e.length = std::clamp (e.length, 1, len); }
    q.sort(); return hit;
}
// drops the shorter of two notes that ended up on the same key at the same time
inline void tidy (Sequence& q)
{
    q.sort();
    for (size_t i = 0; i < q.events.size(); ++i) for (size_t j = i + 1; j < q.events.size() && q.events[j].tick == q.events[i].tick;)
        if (q.events[j].track == q.events[i].track && q.events[j].note == q.events[i].note) { q.events[i].length = std::max (q.events[i].length, q.events[j].length); q.events[i].sel |= q.events[j].sel; q.events.erase (q.events.begin() + (std::ptrdiff_t) j); } else ++j;
}
inline bool erase (Sequence& q, int track) { const bool some = anyMarked (q, track); return std::erase_if (q.events, [&] (auto& e) { return e.track == track && (e.sel || ! some); }) > 0; }
inline bool quantize (Sequence& q, int track, int grid, double strength = 1.0, bool ends = false)
{
    grid = std::max (1, grid);
    const bool r = each (q, track, [&] (SeqEvent& e) { const auto to = [&] (int t) { return t + (int) std::lround ((std::round ((double) t / grid) * grid - t) * strength); }; const int end = e.tick + e.length; e.tick = to (e.tick); e.fine = 0; if (ends) e.length = std::max (grid / 2, to (end) - e.tick); });
    tidy (q); return r;
}
inline bool transpose (Sequence& q, int track, int semis) { bool ok = true; each (q, track, [&] (SeqEvent& e) { ok &= e.note + semis >= 0 && e.note + semis <= 127; }); return ok && each (q, track, [&] (SeqEvent& e) { e.note = (uint8_t) (e.note + semis); }); }
inline bool nudge (Sequence& q, int track, int ticks) { const bool r = each (q, track, [&] (SeqEvent& e) { e.tick += ticks; }); tidy (q); return r; }
inline bool velocity (Sequence& q, int track, double scale, int add) { return each (q, track, [&] (SeqEvent& e) { e.vel = (uint8_t) std::clamp ((int) std::lround (e.vel * scale) + add, 1, 127); }); }
inline bool velocityRamp (Sequence& q, int track, int from, int to)
{
    int a = 1 << 30, b = -1; each (q, track, [&] (SeqEvent& e) { a = std::min (a, e.tick); b = std::max (b, e.tick); });
    return each (q, track, [&] (SeqEvent& e) { e.vel = (uint8_t) std::clamp (b > a ? from + (to - from) * (e.tick - a) / (b - a) : to, 1, 127); });
}
inline bool humanize (Sequence& q, int track, int ticks, int vel, uint32_t seed) { Dice d { seed }; const bool r = each (q, track, [&] (SeqEvent& e) { e.tick += (int) std::lround ((d() * 2 - 1) * ticks); e.vel = (uint8_t) std::clamp (e.vel + (int) std::lround ((d() * 2 - 1) * vel), 1, 127); }); tidy (q); return r; }
inline bool lengths (Sequence& q, int track, double scale) { return each (q, track, [&] (SeqEvent& e) { e.length = std::max (3, (int) std::lround (e.length * scale)); }); }
inline bool legato (Sequence& q, int track)       // every note reaches to the next one that starts later
{
    std::vector<int> at; each (q, track, [&] (SeqEvent& e) { at.push_back (e.tick); }); std::sort (at.begin(), at.end()); const int len = q.length();
    return each (q, track, [&] (SeqEvent& e) { const auto n = std::upper_bound (at.begin(), at.end(), e.tick); e.length = (n != at.end() ? *n : len) - e.tick; });
}
inline bool reverse (Sequence& q, int track)      // within the span of the notes, or the whole sequence when none are marked
{
    int a = 0, b = q.length(); if (anyMarked (q, track)) { a = b; b = 0; each (q, track, [&] (SeqEvent& e) { a = std::min (a, e.tick); b = std::max (b, std::min (q.length(), e.tick + e.length)); }); }
    const bool r = each (q, track, [&] (SeqEvent& e) { e.tick = std::max (a, a + b - e.tick - e.length); }); tidy (q); return r;
}
inline bool stretch (Sequence& q, int track, int num, int den)      // half time 2/1, double time 1/2; what runs past the end is dropped
{
    int a = 0; if (anyMarked (q, track)) { a = 1 << 30; each (q, track, [&] (SeqEvent& e) { a = std::min (a, e.tick); }); }
    const bool some = anyMarked (q, track); const int len = q.length(); bool hit = false;
    for (auto& e : q.events) if (e.track == track && (e.sel || ! some)) { e.tick = a + (e.tick - a) * num / den; e.fine = 0; e.length = std::max (3, e.length * num / den); hit = true; }
    std::erase_if (q.events, [&] (auto& e) { return e.tick >= len; }); tidy (q); return hit;
}
inline bool split (Sequence& q, int track, int parts)      // cuts notes into equal pieces
{
    if (parts < 2) return false; std::vector<SeqEvent> more; const bool some = anyMarked (q, track); bool hit = false;
    for (auto& e : q.events) if (e.track == track && (e.sel || ! some) && e.length / parts >= 3) { const int len = e.length / parts; for (int k = 1; k < parts; ++k) { auto n = e; n.tick = e.tick + k * e.length / parts; n.length = len; if (n.tick < q.length()) more.push_back (n); } e.length = len; hit = true; }
    q.events.insert (q.events.end(), more.begin(), more.end()); tidy (q); return hit;
}
inline bool twiceAsLong (Sequence& q)             // the sequence, repeated behind itself (all tracks)
{
    if (q.bars > 32) return false; const int len = q.length(); const auto n = q.events.size(); q.bars *= 2;
    for (size_t i = 0; i < n; ++i) { auto e = q.events[i]; e.tick += len; e.sel = false; q.events.push_back (e); } q.sort(); return true;
}
inline bool setBars (Sequence& q, int bars) { bars = std::clamp (bars, 1, 64); if (bars == q.bars) return false; q.bars = bars; std::erase_if (q.events, [&] (auto& e) { return e.tick >= q.length(); }); return true; }
inline bool setBeats (Sequence& q, int beats) { beats = std::clamp (beats, 2, 7); if (beats == q.beats) return false; q.beats = beats; std::erase_if (q.events, [&] (auto& e) { return e.tick >= q.length(); }); return true; }
inline std::vector<SeqEvent> copy (const Sequence& q, int track)       // ticks from the first note's bar
{
    std::vector<SeqEvent> c; const bool some = anyMarked (q, track); for (auto& e : q.events) if (e.track == track && (e.sel || ! some)) c.push_back (e);
    if (! c.empty()) { const int bar = q.beats * kPpq, a = c[0].tick / bar * bar; for (auto& e : c) e.tick -= a; } return c;
}
inline bool paste (Sequence& q, int track, int at, const std::vector<SeqEvent>& c)
{
    if (c.empty()) return false; for (auto& e : q.events) e.sel = false; bool hit = false;
    for (auto e : c) { e.tick += at; e.track = (uint8_t) track; e.sel = true; e.bornPass = -1; if (e.tick >= 0 && e.tick < q.length()) { q.events.push_back (e); hit = true; } } tidy (q); return hit;
}
inline bool euclid (Sequence& q, int track, int note, int hits, int steps, int rotate, int grid)      // hits spread as evenly as possible, over the whole sequence
{
    if (hits < 1 || steps < 1 || hits > steps) return false;
    std::erase_if (q.events, [&] (auto& e) { return e.track == track && e.note == note; });
    for (int i = 0; i * grid < q.length(); ++i) { const int k = ((i + rotate) % steps + steps) % steps; if (k * hits % steps < hits) { SeqEvent e; e.tick = i * grid; e.length = std::max (3, grid - 2); e.track = (uint8_t) track; e.note = (uint8_t) note; e.vel = k == 0 ? 118 : 96; q.events.push_back (e); } }
    q.sort(); return true;
}
}
