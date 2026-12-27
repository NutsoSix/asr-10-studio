// VoiceTests [effect files...]: the ASR-10 voice, checked by numbers. Exit code 0 = all fine.
#include "../Source/Engine.h"
#include "../Source/Factory.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <mutex>
#include <thread>
using namespace eps;
static int good = 0, bad = 0;
static void check (bool ok, const std::string& w) { ++(ok ? good : bad); printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); }
static std::string num (double v, int p = 3) { char b[40]; snprintf (b, sizeof b, "%.*f", p, v); return b; }
using Vec = std::vector<float>;
static constexpr double kFs = 48000;

static double freq (const Vec& x, double a, double b)       // zero crossings upward, interpolated
{
    double firstAt = -1, last = -1; int n = 0;
    for (int i = (int) (a * kFs) + 1; i < (int) (b * kFs); ++i) if (x[(size_t) i - 1] < 0 && x[(size_t) i] >= 0) { const double t = i - 1 + x[(size_t) i - 1] / (x[(size_t) i - 1] - x[(size_t) i]); if (firstAt < 0) firstAt = t; else ++n; last = t; }
    return n > 0 ? n * kFs / (last - firstAt) : 0;
}
static double rms (const Vec& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * kFs); i < (int) (b * kFs); ++i, ++n) s += x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }
static double tone (const Vec& x, double a, double b, double f) { double c = 0, s = 0; int n = 0; for (int i = (int) (a * kFs); i < (int) (b * kFs); ++i, ++n) { c += x[(size_t) i] * std::cos (6.283185307 * f * i / kFs); s += x[(size_t) i] * std::sin (6.283185307 * f * i / kFs); } return 2 * std::sqrt (c * c + s * s) / n; }
static double jump (const Vec& x, double a, double b) { double m = 0; for (int i = (int) (a * kFs) + 1; i < (int) (b * kFs); ++i) m = std::max (m, (double) std::abs (x[(size_t) i] - x[(size_t) i - 1])); return m; }

static WaveSample sine (double secs, double f, bool loop, double rate = 48000)
{
    auto w = std::make_shared<Wave>(); w->rate = rate; const int n = (int) (secs * rate); w->pcm.resize ((size_t) n);
    for (int i = 0; i < n; ++i) w->pcm[(size_t) i] = (int16_t) std::lround (16000 * std::sin (6.283185307179586 * f * i / rate));
    findHits (*w); WaveSample s; s.wave = w; s.end = n; s.root = 60; if (loop) { s.loop = loopFwd; s.loopStart = 0; s.loopEnd = n; }
    s.env[2].soft = s.env[2].hard = { 127, 127, 127, 127, 127 }; s.env[2].time = { 0, 0, 0, 0, 0 }; return s;
}
struct Out { Vec l, r; double heard = 0; };
static Out play (const WaveSample& w, double secs, bool hd, double speed = 1, bool keep = false, int note = 60, double rate = kFs, Controls c = {}, float vel = 1, double off = -1)
{
    Voice v; TrackParams tp; Out o; const int n = (int) (secs * rate); o.l.assign ((size_t) n + 32, 0); o.r = o.l;
    v.start (w, 0, note, vel, note, 0, tp, 1234567);
    for (int i = 0; i < n; i += 32) { if (off >= 0 && i >= off * rate) { v.noteOff(); off = -1; } if (v.active) o.heard = (i + 32) / rate; v.render (o.l.data() + i, o.r.data() + i, 32, rate, hd, c, tp, 2, 0, speed, keep); }
    return o;
}

int main (int argc, char** argv)
{
    // ---- pitch and length, both engines, and SLOW DOWN in both styles ----
    for (int hd = 0; hd < 2; ++hd)
    {
        const std::string m = hd ? "HD " : "ASR ";
        const auto w = sine (1.0, 440, false);
        auto a = play (w, 5, hd); check (std::abs (freq (a.l, 0.1, 0.9) - 440) < 0.5 && std::abs (a.heard - 1) < 0.01, m + "plays at pitch " + num (freq (a.l, 0.1, 0.9), 2) + " Hz for " + num (a.heard) + " s");
        a = play (w, 5, hd, 0.5, false); check (std::abs (freq (a.l, 0.1, 1.9) - 220) < 0.5 && std::abs (a.heard - 2) < 0.01, m + "SLOW 50 % TAPE: " + num (freq (a.l, 0.1, 1.9), 2) + " Hz for " + num (a.heard) + " s");
        for (double sp : { 0.8, 0.5, 0.25 })
        {
            a = play (w, 5, hd, sp, true); const double e = 0.9 / sp, f = freq (a.l, 0.1, e), t = tone (a.l, 0.1, e, 440) / std::max (1e-9, rms (a.l, 0.1, e) * std::sqrt (2.0));
            check (std::abs (f - 440) < 2 && std::abs (a.heard - 1 / sp) < 0.02 && t > 0.97, m + "SLOW to " + num (sp * 100, 0) + " % KEEP PITCH: " + num (f, 2) + " Hz for " + num (a.heard) + " s, purity " + num (t));
        }
        const auto lp = sine (0.1, 440, true); a = play (lp, 3, hd, 0.5, true); check (std::abs (freq (a.l, 0.1, 2.9) - 440) < 1, m + "KEEP PITCH inside a loop " + num (freq (a.l, 0.1, 2.9), 2));
        auto slowRel = sine (0.1, 440, true); slowRel.env[2].time[4] = 50; const double n1 = play (slowRel, 9, hd, 1, false, 60, kFs, {}, 1, 0.1).heard - 0.1, n2 = play (slowRel, 9, hd, 0.5, false, 60, kFs, {}, 1, 0.1).heard - 0.1;
        check (std::abs (n2 / n1 - 2) < 0.03, m + "SLOW stretches the envelope: release " + num (n1) + " -> " + num (n2) + " s");

        // ---- a drum loop, slowed at pitch: every hit once, on time ----
        auto dr = std::make_shared<Wave>(); dr->rate = 48000; dr->pcm.resize (48000); uint32_t sd = 5; const int hits[] { 0, 6000, 12000, 16500, 24000, 30000, 36000, 42000 };
        for (int h : hits) for (int i = 0; i < 5500 && h + i < 48000; ++i) { sd = sd * 1664525u + 1013904223u; dr->pcm[(size_t) (h + i)] = (int16_t) ((h % 12000 == 0 ? std::sin (6.283185 * 70 * i / 48000.0) : (double) (int32_t) sd / 2147483648.0) * 24000 * std::exp (-i / 900.0)); }
        findHits (*dr); int far = 0; for (size_t q = 0; q < std::min<size_t> (8, dr->hits.size()); ++q) far = std::max (far, std::abs (dr->hits[q] - hits[q])); check (dr->hits.size() == 8 && far <= 24, m + "hit points within " + std::to_string (far) + " samples"); check (dr->hits.size() == 8, m + "finds the 8 hits of a drum take: " + std::to_string (dr->hits.size()));
        for (int loop = 0; loop < 2; ++loop) for (double sp : { 0.75, 0.5, 0.3, 0.12 })
        {
            WaveSample d = sine (0.1, 440, false); d.wave = dr; d.end = 48000; if (loop) { d.loop = loopFwd; d.loopStart = 0; d.loopEnd = 48000; }
            const double len = (loop ? 2 : 1) / sp; a = play (d, len, hd, sp, true); std::vector<double> on; double past[12] {}; int k = 0;
            for (int i = 0; i + 96 < (int) (len * kFs); i += 96, ++k) { double top = 0, bf = 0; for (int q = 0; q < 96; ++q) top = std::max (top, (double) std::abs (a.l[(size_t) (i + q)])); for (double q : past) bf = std::max (bf, q); if (top > 0.14 /* a quarter of a hit: below that it is a tail */ && top > bf * 1.5 && (on.empty() || i / kFs - on.back() > 0.008)) on.push_back (i / kFs); past[k % 12] = top; }
            double worst = 0; const size_t want = loop ? 16 : 8; for (size_t q = 0; q < std::min (want, on.size()); ++q) worst = std::max (worst, std::abs (on[q] - ((double) hits[q % 8] / 48000 + (double) (q / 8)) / sp));
            check (on.size() == want && worst < 0.008, m + (loop ? "drum loop x2" : "drum take") + " slowed to " + num (sp * 100, 0) + " %: " + std::to_string (on.size()) + " hits of " + std::to_string (want) + ", furthest off " + num (worst * 1000, 0) + " ms");
        }

        // ---- transwave: frame k is harmonic k+1 ----
        auto tw = std::make_shared<Wave>(); tw->rate = 256 * 200; tw->pcm.resize (256 * 8); for (int k = 0; k < 8; ++k) for (int i = 0; i < 256; ++i) tw->pcm[(size_t) (k * 256 + i)] = (int16_t) std::lround (16000 * std::sin (6.283185307179586 * (k + 1) * i / 256));
        WaveSample t = sine (0.1, 440, true); t.wave = tw; t.end = 2048; t.loopStart = 0; t.loopEnd = 256; t.waveMod = wmTranswave;
        for (int k : { 0, 3, 7 }) { t.transIndex = k; a = play (t, 1, hd); const double want = tone (a.l, 0.2, 0.4, 200 * (k + 1)); check (want > 0.95 * rms (a.l, 0.2, 0.4) * std::sqrt (2.0), m + "transwave " + std::to_string (k) + " plays its own wave"); }
        t.transIndex = 0; t.waveSrc = mModWheel; t.waveAmt = 127; Controls c; c.modWheel = 1; a = play (t, 1, hd, 1, false, 60, kFs, c); check (tone (a.l, 0.2, 0.9, 1600) > 0.9 * rms (a.l, 0.2, 0.9) * 1.414, m + "wheel sweeps to the last wave");
        t.waveSrc = mLfo; t.waveAmt = 127; t.transIndex = 3; t.lfoDepth = 127; t.lfoRate = 25; a = play (t, 2, hd); check (jump (a.l, 0.05, 1.9) < 0.35, m + "sweeping makes no clicks: largest step " + num (jump (a.l, 0.05, 1.9)));

        // ---- the other wave modulations ----
        auto two = std::make_shared<Wave>(); two->rate = 48000; two->pcm.resize (48000); for (int i = 0; i < 48000; ++i) two->pcm[(size_t) i] = (int16_t) std::lround (16000 * std::sin (6.283185307179586 * (i < 24000 ? 300 : 900) * i / 48000));
        WaveSample z = sine (0.1, 440, false); z.wave = two; z.end = 48000; z.waveMod = wmStart; z.waveSrc = mVel; z.waveAmt = 127; z.waveRange = 24000;
        a = play (z, 1.2, hd); check (std::abs (freq (a.l, 0.05, 0.45) - 900) < 3 && std::abs (a.heard - 0.5) < 0.01, m + "velocity moves the start");
        a = play (z, 1.2, hd, 1, false, 60, kFs, {}, 0); check (std::abs (freq (a.l, 0.05, 0.45) - 300) < 3, m + "and leaves it at velocity 0");
        z.loop = loopFwd; z.loopStart = 0; z.loopEnd = 4800; z.waveMod = wmLoopPos; z.waveSrc = mModWheel; a = play (z, 2, hd, 1, false, 60, kFs, c); check (std::abs (freq (a.l, 1.0, 1.9) - 900) < 4, m + "wheel moves the loop " + num (freq (a.l, 1.0, 1.9), 1));
        z.waveMod = wmSynth; a = play (z, 2, hd); check (rms (a.l, 1, 1.9) > 0.05, m + "synthesized loop runs"); z.waveMod = wmLoopEnd; z.waveRange = -100000; play (z, 1, hd, 1, false, 60, kFs, c); z.waveMod = wmLoopStart; z.waveRange = 100000; a = play (z, 1, hd, 1, false, 60, kFs, c); check (a.heard > 0.99, m + "wild amounts stay inside the sample");

        // ---- filters: all four modes, serial and parallel, stay finite and do their job ----
        for (int f = 0; f < 4; ++f) for (int par = 0; par < 2; ++par)
        {
            auto lo = sine (0.5, 100, true), hi = sine (0.5, 6000, true); double g[2][2]; const auto open = [&] (WaveSample& s) { s.filter = f; s.parallel = par != 0; s.fc1 = 127; s.fc2 = f < 2 ? 0 : 127; };
            open (lo); open (hi); g[0][0] = rms (play (lo, 0.6, hd).l, 0.2, 0.5); g[0][1] = rms (play (hi, 0.6, hd).l, 0.2, 0.5); lo.fc1 = hi.fc1 = 40; lo.fc2 = hi.fc2 = f < 2 ? 100 : 40; g[1][0] = rms (play (lo, 0.6, hd).l, 0.2, 0.5); g[1][1] = rms (play (hi, 0.6, hd).l, 0.2, 0.5);
            const bool ok = par == 0 ? g[1][1] < g[0][1] * 0.25 && (f >= 2 || g[1][0] < g[0][0] * 0.5) : f < 2 ? g[1][0] > g[0][0] * 0.2 && g[1][1] > g[0][1] * 0.1 : g[1][1] < g[0][1] * 0.3;
            check (ok, m + kFilterNames[f] + (par ? " parallel" : " serial") + ": 100 Hz " + num (20 * std::log10 (g[1][0] / g[0][0]), 1) + " dB, 6 kHz " + num (20 * std::log10 (g[1][1] / g[0][1]), 1) + " dB");
        }
        // ---- stereo and the modulation mixer ----
        auto st = sine (0.5, 300, true); { auto x = std::make_shared<Wave> (*st.wave); x->right = sine (0.5, 500, true).wave->pcm; st.wave = x; } a = play (st, 0.6, hd); check (std::abs (freq (a.l, 0.1, 0.5) - 300) < 2 && std::abs (freq (a.r, 0.1, 0.5) - 500) < 2, m + "stereo sides stay apart");
        auto mx = sine (0.1, 440, true); mx.mixSrc1 = mModWheel; mx.mixSrc2 = mXctrl; mx.mixScale = 127; mx.pitchSrc = mMixer; mx.pitchAmt = 127; c.modWheel = 0.5f; c.xctrl = 0.5f; a = play (mx, 1, hd, 1, false, 60, kFs, c); check (std::abs (freq (a.l, 0.1, 0.9) - 880) < 3, m + "mod mixer adds two sources " + num (freq (a.l, 0.1, 0.9), 1));
    }

    // ---- whole machine ----
    auto rom = std::make_shared<EffectRom>(); for (int i = 1; i < argc; ++i) { std::ifstream f (argv[i], std::ios::binary); rom->addFile ({ std::istreambuf_iterator<char> (f), {} }); }
    const auto rig = [&] (Engine& e, Params& p, const char* snd) { if (argc > 1) e.setEffects (rom); e.prepare (kFs, 256); p.hostSync = false; p.hd = false; e.setInstrument (0, makeFactory (snd)); };
    const auto run = [&] (Engine& e, const Params& p, double secs, const std::vector<Midi>& m) { Out o; const int n = (int) (secs * kFs) / 256 * 256; o.l.assign ((size_t) n, 0); o.r = o.l; for (int i = 0; i < n; i += 256) e.process (nullptr, o.l.data() + i, o.r.data() + i, nullptr, 256, m.data(), i == 0 ? (int) m.size() : 0, p); return o; };
    std::vector<Midi> many; for (int i = 0; i < 60; ++i) many.push_back ({ 0, 0x90, (uint8_t) (30 + i), 90 });
    { Engine e; Params p; e.prepare (kFs, 256); p.hostSync = false; p.hd = false; e.setInstrument (0, makeFactory ("TRANSWAVE SWEEP")); run (e, p, 0.3, many); check (e.voicesNow == 31, "31 voices at 29.76 kHz: " + std::to_string (e.voicesNow)); e.setInstrument (0, makeFactory ("STEREO STRINGS")); run (e, p, 0.1, {}); run (e, p, 0.3, many); check (e.voicesNow == 15, "stereo takes two each: " + std::to_string (e.voicesNow)); }
    if (argc > 1)
    {
        std::atomic<int> k { 0 }; std::mutex lock; std::vector<std::thread> th;
        for (int t = 0; t < 4; ++t) th.emplace_back ([&] { for (int f; (f = k++) < (int) rom->programs.size();)
        {
            Engine e; Params p; rig (e, p, "STEREO STRINGS"); p.fx = f; const auto& g = rom->programs[(size_t) f]; for (size_t i = 0; i < std::min<size_t> (64, g.params.size()); ++i) p.fxValue[i] = g.variations[0][i];
            run (e, p, 0.1, {}); auto o = run (e, p, 1.5, { { 0, 0x90, 48, 100 }, { 0, 0x90, 55, 100 }, { 0, 0x90, 60, 100 }, { 0, 0x90, 64, 100 } }); double pk = 0; for (float x : o.l) pk = std::max (pk, (double) std::abs (x));
            e.setInstrument (0, makeFactory ("SQUARE ONE INIT")); run (e, p, 0.1, {}); run (e, p, 0.2, many); const int want = g.rate > 40000 ? 23 : 31;
            const std::lock_guard l (lock); check (rms (o.l, 0.5, 1.4) > 0.01 && pk < 0.99 && e.voicesNow == want, g.name + ": " + num (e.rateNow, 0) + " Hz, " + std::to_string (e.voicesNow) + " voices, level " + num (rms (o.l, 0.5, 1.4)) + ", peak " + num (pk));
        } });
        for (auto& t : th) t.join();
    }
    { Engine e; Params p; rig (e, p, "SAW LEAD"); p.hd = true; p.fxOn = false; p.slow = 0.5f; p.slowKeep = true; const auto t = std::chrono::steady_clock::now(); run (e, p, 3, many); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); check (s / 3 < 0.8, "cost: 60 HD voices, slowed at pitch, " + num (s / 3 * 100, 1) + " % of one core"); }
    printf ("%d passed, %d failed\n", good, bad); return bad != 0;
}
