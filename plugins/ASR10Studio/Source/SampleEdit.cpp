#include "SampleEdit.h"
#include "Otto.h"

namespace eps
{
namespace
{
int16_t to16 (double x) { return (int16_t) std::clamp (std::lround (x), -32768l, 32767l); }
void checkMarks (WaveSample& w)
{
    const int n = (int) w.wave->pcm.size(); w.end = std::clamp (w.end, 2, n); w.start = std::clamp (w.start, 0, w.end - 2); w.loopEnd = std::clamp (w.loopEnd, w.start, w.end); w.loopStart = std::clamp (w.loopStart, w.start, w.loopEnd);
    if (w.loopEnd - w.loopStart < 2 && w.loop >= loopFwd) w.loop = loopOff;
}
// start..end played by the machine's own voice, clean and wide open: TIME COMPRESS and PITCH SHIFT
std::shared_ptr<Wave> replay (const WaveSample& w, double ratio, double semis)
{
    WaveSample t; t.wave = w.wave; t.start = w.start; t.end = w.end; t.fixedPitch = true; t.fine = semis; for (auto& e : t.env) e = {}; t.env[0] = kEnvShapes[1].env;
    const double step = std::pow (2.0, semis / 12.0), rate = w.wave->rate; const bool stereo = ! w.wave->right.empty(); const size_t want = (size_t) std::max (16l, std::lround ((w.end - w.start) * ratio));
    Voice v; TrackParams tp; v.start (t, 0, 60, 1.0f, 60, 0, tp, 1); auto o = std::make_shared<Wave>(); o->rate = rate; o->pcm.assign (want, 0); if (stereo) o->right.assign (want, 0);
    for (size_t at = 0; at < want && v.active; at += 32)
    {
        float l[32] {}, r[32] {}; v.render (l, r, 32, rate, true, {}, tp, 0, 0, 1.0 / (ratio * step), true);
        for (size_t i = 0; i < 32 && at + i < want; ++i) { o->pcm[at + i] = to16 (l[i] / 0.8485 * 32768.0); if (stereo) o->right[at + i] = to16 (r[i] / 0.8485 * 32768.0); }
    }
    return o;
}
std::vector<int16_t> resample (const std::vector<int16_t>& x, double from, double to)      // windowed sinc, 24 zero crossings a side
{
    const double ratio = to / from, cut = std::min (1.0, ratio) * 0.95; const int half = (int) std::ceil (24 / std::min (1.0, ratio)), n = (int) x.size(); constexpr int kPhases = 512;
    std::vector<float> h ((size_t) (kPhases + 1) * (size_t) (2 * half));
    for (int p = 0; p <= kPhases; ++p)
    {
        double sum = 0; float* q = &h[(size_t) p * (size_t) (2 * half)];
        for (int i = 0; i < 2 * half; ++i) { const double d = i - half + 1 - p / (double) kPhases, a = 3.14159265358979 * d * cut, win = 0.42 + 0.5 * std::cos (3.14159265358979 * d / half) + 0.08 * std::cos (6.28318530717959 * d / half); const double v = std::abs (d) >= half ? 0 : (std::abs (a) < 1e-9 ? 1.0 : std::sin (a) / a) * win; q[i] = (float) v; sum += v; }
        for (int i = 0; i < 2 * half; ++i) q[i] = (float) (q[i] / sum);
    }
    std::vector<int16_t> o ((size_t) std::max (2l, std::lround (n * ratio)));
    for (size_t k = 0; k < o.size(); ++k)
    {
        const double p = (double) k / ratio; const int ip = (int) p; const float* q = &h[(size_t) std::lround ((p - ip) * kPhases) * (size_t) (2 * half)]; double y = 0;
        for (int i = std::max (0, half - 1 - ip), z = std::min (2 * half, n - ip + half - 1); i < z; ++i) y += q[i] * x[(size_t) (ip - half + 1 + i)];
        o[k] = to16 (y);
    }
    return o;
}
}

int zeroNear (const Wave& w, int at, int range)
{
    const int n = (int) w.pcm.size(); if (n < 2) return 0; at = std::clamp (at, 0, n - 1);
    const auto cost = [&] (int i) { return std::abs ((int) w.pcm[(size_t) i]) + (w.right.empty() ? 0 : std::abs ((int) w.right[(size_t) i])); };
    for (int d = 0; d <= range; ++d) for (const int i : { at - d, at + d }) if (i > 0 && i < n && ((w.pcm[(size_t) i - 1] < 0) != (w.pcm[(size_t) i] < 0) || w.pcm[(size_t) i] == 0) && (w.right.empty() || cost (i) < 600)) return i;
    int best = at; for (int i = std::max (0, at - range); i <= std::min (n - 1, at + range); ++i) if (cost (i) < cost (best)) best = i; return best;
}

bool applyEdit (WaveSample& w, Edit e, double amount)
{
    if (w.wave == nullptr || w.end - w.start < 4 || w.end > (int) w.wave->pcm.size()) return false;
    const auto done = [&] (std::shared_ptr<Wave> n) { n->origin.clear(); findHits (*n); w.wave = std::move (n); checkMarks (w); return true; };
    const int s = w.start, z = w.end, len = z - s; const bool stereo = ! w.wave->right.empty();

    if (e == Edit::timeStretch || e == Edit::pitchShift)
    {
        const double ratio = e == Edit::timeStretch ? std::clamp (amount, 0.25, 4.0) : 1.0, semis = e == Edit::pitchShift ? std::clamp (amount, -24.0, 24.0) : 0.0; if (std::abs (ratio - 1) < 1e-4 && std::abs (semis) < 1e-4) return false;
        const auto to = [&] (int i) { return (int) std::lround ((i - s) * ratio); }; auto n = replay (w, ratio, semis); w.loopStart = to (w.loopStart); w.loopEnd = to (w.loopEnd); w.start = 0; w.end = (int) n->pcm.size(); return done (n);
    }
    if (e == Edit::autoLoop)             // the end stays; find the start whose surroundings match it best
    {
        const int end = w.loopEnd > s + 4000 ? w.loopEnd : z, win = 512, lo = s + (end - s) / 4, hi = end - 1200; if (hi - lo < 100 || lo < win || end - win < s) return false;
        double best = 1e99; int at = -1; const auto& q = w.wave->pcm;
        for (int step = 7, a = lo, b = hi; step > 0; step = step > 1 ? 1 : 0) { for (int k = a; k < b; k += step) { double d = 0; for (int j = 1; j <= win && d < best; j += 3) { const double x = q[(size_t) (k - j)] - q[(size_t) (end - j)]; d += x * x; } if (d < best) { best = d; at = k; } } a = std::max (lo, at - 7); b = std::min (hi, at + 8); }
        if (at < 0) return false; w.loopStart = at; w.loopEnd = end; w.loop = loopFwd; return true;
    }

    auto n = std::make_shared<Wave> (*w.wave); std::vector<int16_t>* side[2] { &n->pcm, stereo ? &n->right : nullptr };
    const auto both = [&] (auto&& f) { for (auto* p : side) if (p != nullptr) f (*p); };
    switch (e)
    {
        case Edit::normalize:
        {
            int m = 0; both ([&] (auto& p) { for (int i = s; i < z; ++i) m = std::max (m, std::abs ((int) p[(size_t) i])); }); if (m == 0 || m >= 32500) return false;
            both ([&] (auto& p) { for (int i = s; i < z; ++i) p[(size_t) i] = to16 (p[(size_t) i] * 32700.0 / m); }); break;
        }
        case Edit::gain: { if (std::abs (amount) < 0.01) return false; const double g = std::pow (10.0, amount / 20.0); both ([&] (auto& p) { for (int i = s; i < z; ++i) p[(size_t) i] = to16 (p[(size_t) i] * g); }); break; }
        case Edit::removeDc: { bool any = false; both ([&] (auto& p) { double m = 0; for (int i = s; i < z; ++i) m += p[(size_t) i]; m /= len; if (std::abs (m) < 1) return; any = true; for (int i = s; i < z; ++i) p[(size_t) i] = to16 (p[(size_t) i] - m); }); if (! any) return false; break; }
        case Edit::reverse: { both ([&] (auto& p) { std::reverse (p.begin() + s, p.begin() + z); }); const int a = s + z - w.loopEnd; w.loopEnd = s + z - w.loopStart; w.loopStart = a; break; }
        case Edit::trimSilence:
        {
            const int gate = 130; int a = z, b = s; both ([&] (auto& p) { int i = s; while (i < z && std::abs ((int) p[(size_t) i]) < gate) ++i; a = std::min (a, i); i = z; while (i > s && std::abs ((int) p[(size_t) i - 1]) < gate) --i; b = std::max (b, i); });
            if (b - a < 16) return false; a = std::max (s, a - (int) (n->rate * 0.001)); b = std::min (z, b + (int) (n->rate * 0.005)); if (a == s && b == z) return false; w.start = a; w.end = b; w.loopStart = std::clamp (w.loopStart, a, b); w.loopEnd = std::clamp (w.loopEnd, a, b); return applyEdit (w, Edit::truncate) || true;
        }
        case Edit::truncate: { if (s == 0 && z == (int) n->pcm.size()) return false; both ([&] (auto& p) { p = std::vector<int16_t> (p.begin() + s, p.begin() + z); }); w.loopStart -= s; w.loopEnd -= s; w.end -= s; w.start = 0; break; }
        case Edit::cut: { if ((int) n->pcm.size() - len < 16) return false; both ([&] (auto& p) { p.erase (p.begin() + s, p.begin() + z); }); w.start = w.loopStart = 0; w.end = w.loopEnd = (int) n->pcm.size(); if (w.loop >= loopFwd) w.loop = loopOff; break; }
        case Edit::silence: both ([&] (auto& p) { std::fill (p.begin() + s, p.begin() + z, (int16_t) 0); }); break;
        case Edit::fadeIn: case Edit::fadeOut:
        {
            const int f = std::max (2, len / 4); both ([&] (auto& p) { for (int i = 0; i < f; ++i) { auto& x = p[(size_t) (e == Edit::fadeIn ? s + i : z - 1 - i)]; x = to16 (x * std::pow ((double) i / f, 1.5)); } }); break;
        }
        case Edit::crossfade:
        {
            const int f = std::min ({ (w.loopEnd - w.loopStart) / 2, w.loopStart - s, 12000 }); if (f < 16) return false;
            both ([&] (auto& p) { for (int i = 0; i < f; ++i) { const double x = (i + 0.5) / f * 1.5707963267949; auto& t = p[(size_t) (w.loopEnd - f + i)]; t = to16 (t * std::cos (x) + p[(size_t) (w.loopStart - f + i)] * std::sin (x)); } }); break;
        }
        case Edit::toMono: { if (! stereo) return false; for (size_t i = 0; i < std::min (n->pcm.size(), n->right.size()); ++i) n->pcm[i] = (int16_t) ((n->pcm[i] + n->right[i]) / 2); n->right.clear(); break; }
        case Edit::bits12: both ([&] (auto& p) { for (int i = s; i < z; ++i) p[(size_t) i] = (int16_t) (p[(size_t) i] & ~15); }); break;
        case Edit::rateConvert:
        {
            const double to = std::clamp (amount, 4000.0, 96000.0), k = to / n->rate; if (std::abs (k - 1) < 1e-5) return false; both ([&] (auto& p) { p = resample (p, n->rate, to); }); n->rate = to;
            for (int* m : { &w.start, &w.end, &w.loopStart, &w.loopEnd }) *m = (int) std::lround (*m * k); break;
        }
        default: return false;
    }
    return done (n);
}

// ---- chopping ----
std::vector<int> findSlices (const Wave& w, int start, int end, double sensitivity)
{
    // Two bands (everything, and what is left after a difference filter) in 3 ms steps: a slice begins
    // where either jumps, measured in dB, against the 25 ms before it. Works through a sustained bed.
    const int hop = std::max (8, (int) (w.rate * 0.003)), n = (end - start) / hop; std::vector<int> at { start }; if (n < 8) return at;
    std::vector<float> lo ((size_t) n), hi ((size_t) n), rise ((size_t) n); double top = 0, topHi = 0; const bool st = ! w.right.empty();
    for (int k = 0; k < n; ++k)
    {
        double a = 1, b = 1; int last = 0;
        for (int i = start + k * hop, q = 0; q < hop; ++q, ++i) { const int x = st ? (w.pcm[(size_t) i] + w.right[(size_t) i]) / 2 : w.pcm[(size_t) i]; a += (double) x * x; if (q > 0) b += (double) (x - last) * (x - last); last = x; }
        lo[(size_t) k] = (float) (10 * std::log10 (a / hop + 1)); hi[(size_t) k] = (float) (10 * std::log10 (b / hop + 1)); top = std::max (top, (double) lo[(size_t) k]); topHi = std::max (topHi, (double) hi[(size_t) k]);
    }
    for (int k = 1; k < n; ++k)
    {
        float a = -1, b = -1; for (int j = std::max (0, k - 8); j < k; ++j) { a = std::max (a, lo[(size_t) j]); b = std::max (b, hi[(size_t) j]); }
        rise[(size_t) k] = std::max (lo[(size_t) k] - a, hi[(size_t) k] > topHi - 36 ? hi[(size_t) k] - b : 0.0f);       // a wobble in a bass tail is no hit if (lo[(size_t) k] < top - 45) rise[(size_t) k] = 0;
    }
    sensitivity = std::clamp (sensitivity, 0.0, 1.0); const float need = (float) std::max (1.2, 14.0 - 13.4 * sensitivity); const int gap = std::max (1, (int) ((0.12 - 0.08 * sensitivity) * w.rate / hop));
    int last = -gap;
    for (int k = 1; k < n; ++k)
    {
        if (rise[(size_t) k] < need || k - last < gap) continue;
        bool swell = false; for (int j = k + 3; j < std::min (n, k + gap); ++j) swell |= rise[(size_t) j] > rise[(size_t) k] * 1.4f; if (swell) continue;       // only leading up to the real one
        // to the sample: walk from the step before up to where the level leaves what was there
        int before = 1, peak = 1; const int a = start + std::max (0, k - 1) * hop, z = std::min (end, start + (k + 1) * hop);
        for (int i = std::max (start, a - hop); i < a; ++i) before = std::max (before, std::abs ((int) w.pcm[(size_t) i])); for (int i = a; i < z; ++i) peak = std::max (peak, std::abs ((int) w.pcm[(size_t) i]));
        const int edge = before + (peak - before) / 8; int i = a; while (i < z - 1 && std::abs ((int) w.pcm[(size_t) i]) <= edge) ++i;
        const int cut = zeroNear (w, std::max (start, i - (int) (w.rate * 0.0007)), (int) (w.rate * 0.0007));
        last = k; if (cut - start > (int) (w.rate * 0.02) && end - cut > (int) (w.rate * 0.01)) at.push_back (cut);
    }
    return at;
}
std::vector<int> gridSlices (const Wave& w, int start, int end, int parts)
{
    std::vector<int> at { start }; parts = std::clamp (parts, 1, 88); const int near = (int) (w.rate * 0.001);
    for (int k = 1; k < parts; ++k) { const int c = zeroNear (w, start + (int) std::lround ((double) (end - start) * k / parts), near); if (c > at.back() + 16 && c < end - 16) at.push_back (c); }
    return at;
}
static void rows (Instrument& i) { for (size_t r = 0; r < 8; ++r) { i.rowNotes[r] = r < i.ws.size() ? i.ws[r].root : 36 + (int) r; i.rowNames[r] = r < i.ws.size() ? i.ws[r].name : std::string(); } }
std::shared_ptr<Instrument> chop (const WaveSample& src, const std::string& name, const std::vector<int>& at, int firstKey)
{
    if (src.wave == nullptr || at.empty()) return nullptr; auto in = std::make_shared<Instrument>(); in->name = name; in->kit = true;
    for (size_t k = 0; k < at.size() && firstKey + (int) k < 128; ++k)
    {
        WaveSample w = src; w.layer = 0; w.start = at[k]; w.end = k + 1 < at.size() ? at[k + 1] : src.end; if (w.end - w.start < 16) continue;
        w.name = "SLICE " + std::string (k + 1 < 10 ? "0" : "") + std::to_string (k + 1); w.root = w.keyLo = w.keyHi = firstKey + (int) k; w.velLo = 0; w.velHi = 127;
        w.loop = loopOff; w.loopStart = w.start; w.loopEnd = w.end; w.waveMod = wmOff; w.choke = 1;       // one slice cuts the other, as the loop did
        w.env[2].soft = { 90, 90, 90, 90, 90 }; w.env[2].hard = { 127, 127, 127, 127, 127 }; w.env[2].time = { 0, 0, 0, 0, 10 }; in->ws.push_back (w);
    }
    if (in->ws.empty()) return nullptr; rows (*in); return in;
}
int sliceBefore (const Instrument& i, int k)
{
    if (k < 0 || k >= (int) i.ws.size()) return -1; const auto& w = i.ws[(size_t) k]; int best = -1;
    for (int j = 0; j < (int) i.ws.size(); ++j) { const auto& o = i.ws[(size_t) j]; if (j != k && o.wave == w.wave && o.layer == w.layer && o.start < w.start && (best < 0 || o.start > i.ws[(size_t) best].start)) best = j; }
    return best;
}
bool sliceMove (Instrument& i, int k, int to)
{
    if (k < 0 || k >= (int) i.ws.size() || i.ws[(size_t) k].wave == nullptr) return false; auto& w = i.ws[(size_t) k]; const int b = sliceBefore (i, k); const bool joined = b >= 0 && i.ws[(size_t) b].end == w.start;
    to = std::clamp (to, joined ? i.ws[(size_t) b].start + 32 : 0, w.end - 32); if (to == w.start || to < 0) return false; w.start = to; w.loopStart = std::max (w.loopStart, to); if (joined) { auto& o = i.ws[(size_t) b]; o.end = to; o.loopEnd = std::min (o.loopEnd, to); o.loopStart = std::min (o.loopStart, o.loopEnd); } return true;
}
bool sliceSplit (Instrument& i, int k, int at)
{
    if (k < 0 || k >= (int) i.ws.size()) return false; auto n = i.ws[(size_t) k]; if (n.wave == nullptr || at < n.start + 32 || at > n.end - 32) return false;
    int key = 0; for (auto& w : i.ws) key = std::max (key, w.keyHi + 1); if (key > 127) return false;
    auto& w = i.ws[(size_t) k]; w.end = w.loopEnd = at; w.loopStart = std::min (w.loopStart, at); n.start = n.loopStart = at; n.loopEnd = n.end; n.root = n.keyLo = n.keyHi = key; n.name = "SLICE " + std::string (i.ws.size() < 9 ? "0" : "") + std::to_string (i.ws.size() + 1);
    i.ws.push_back (n); rows (i); return true;          // at the end, so the numbers of the others stay
}
bool sliceMerge (Instrument& i, int k)
{
    const int b = sliceBefore (i, k); if (b < 0 || i.ws[(size_t) b].end != i.ws[(size_t) k].start) return false; auto& o = i.ws[(size_t) b]; o.end = o.loopEnd = i.ws[(size_t) k].end; i.ws.erase (i.ws.begin() + k); rows (i); return true;
}
void sliceRenumber (Instrument& i)
{
    std::stable_sort (i.ws.begin(), i.ws.end(), [] (auto& a, auto& b) { return a.wave != b.wave ? a.keyLo < b.keyLo : a.start < b.start; }); int key = 127; for (auto& w : i.ws) key = std::min (key, w.keyLo);
    for (size_t k = 0; k < i.ws.size(); ++k) { auto& w = i.ws[k]; w.root = w.keyLo = w.keyHi = std::min (127, key + (int) k); w.name = "SLICE " + std::string (k < 9 ? "0" : "") + std::to_string (k + 1); } rows (i);
}

double loopBars (double seconds, double nearBpm, int beats)
{
    double best = 1, off = 1e9; for (double b : { 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 }) { const double d = std::abs (std::log2 (b * beats * 60.0 / std::max (0.05, seconds) / nearBpm)); if (d < off) { off = d; best = b; } } return best;
}
bool slicesToSequence (const Instrument& i, Sequence& q, int track, int bars, SliceOrder order, int grid, uint32_t seed)
{
    if (i.ws.empty()) return false; std::vector<const WaveSample*> s; for (auto& w : i.ws) if (w.wave == i.ws[0].wave) s.push_back (&w); std::stable_sort (s.begin(), s.end(), [] (auto* a, auto* b) { return a->start < b->start; });
    q.bars = std::clamp (bars, 1, 64); std::erase_if (q.events, [&] (auto& e) { return e.track == track || e.tick >= q.length(); });
    const double a = s.front()->start, span = std::max (1.0, (double) s.back()->end - a); const int len = q.length(), n = (int) s.size(); std::vector<int> at; std::vector<float> fine;
    for (auto* w : s) { const double x = (w->start - a) / span * len; int t = (int) std::lround (x); fine.push_back (order == SliceOrder::original ? (float) (x - t) : 0.0f); if (order != SliceOrder::original && grid > 1) t = (int) std::lround ((double) t / grid) * grid; at.push_back (std::min (t, len - 1)); }
    std::vector<int> pick; for (int k = 0; k < n; ++k) pick.push_back (order == SliceOrder::reversed ? n - 1 - k : k);
    if (order == SliceOrder::shuffled) for (int k = n - 1; k > 0; --k) { seed = seed * 1664525u + 1013904223u; std::swap (pick[(size_t) k], pick[(size_t) ((seed >> 8) % (uint32_t) (k + 1))]); }
    for (int k = 0; k < n; ++k)
    {
        if (k > 0 && at[(size_t) k] == at[(size_t) k - 1]) continue; int next = len; for (int j = k + 1; j < n; ++j) if (at[(size_t) j] > at[(size_t) k]) { next = at[(size_t) j]; break; }
        SeqEvent e; e.tick = at[(size_t) k]; e.fine = fine[(size_t) k]; e.length = std::max (3, next - e.tick); e.track = (uint8_t) track; e.note = (uint8_t) s[(size_t) pick[(size_t) k]]->root; e.vel = 127; q.events.push_back (e);
    }
    q.sort(); return true;
}
}
