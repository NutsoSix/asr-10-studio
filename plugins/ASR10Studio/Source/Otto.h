// One voice of the ASR-10's sample player (ES5506 "OTTO") and what its software does around it.
//
// Chip: 11 fraction bits with linear interpolation, then four one-pole stages. Two always low-pass
// on K1; the other two set by the filter mode (after MAME's es5506.cpp, BSD-3-Clause, copyright
// Aaron Giles). WAVE MOD: the machine has nine types; START works as its OS code does, the others
// follow the documented behaviour. The curves live in Laws.h and are estimates.
// Additions, all neutral when off: resonance, drive, parallel filters, HD morphing, SLOW DOWN.
#pragma once
#include "Model.h"
#include "Laws.h"

namespace eps
{
struct Controls
{
    float pitchWheel = 0, modWheel = 0, pressure = 0, pedal = 0, xctrl = 0;     // -1..1, then 0..1
};
struct TrackParams          // the panel's live offsets for one track
{
    float gain = 1, pan = 0, cutoff = 0, reso = 0, attack = 0, decay = 0, sustain = 0, release = 0, lfo = 0, tune = 0, drive = 0, slow = 0;      // slow: 0 = normal speed, 0.5 = half, 0.9 = a tenth
    bool solo = false;
    int bus = 1; bool mute = false;
};

class EnvRunner
{
public:
    void start (const Env& e, float vel, int key, float atkOff)
    {
        const float curve = vel * vel * 0.4f + vel * 0.6f;
        for (size_t i = 0; i < 5; ++i) lev[i] = (float) e.soft[i] + ((float) e.hard[i] - (float) e.soft[i]) * curve;
        for (size_t i = 0; i < 5; ++i) tim[i] = e.time[i];
        tim[0] = std::clamp (tim[0] - (float) e.velAttack * vel, 0.0f, 99.0f);
        kbd = (float) e.kbdTime * (float) (key - 60) / 60.0f;
        mode = e.mode; stage = 0; pos = 0;
        value = atkOff > 0.0f ? 0.0f : lev[0]; from = value;
        released = false;
    }
    void release() { if (! released && mode != 1) { released = true; stage = 5; from = value; pos = 0; } }
    // advance by dt seconds; offsets come from the panel sliders
    float run (double dt, float atk, float dec, float sus, float rel)
    {
        if (stage < 4)
        {
            for (int guard = 0; guard < 6 && dt > 0 && stage < 4; ++guard)
            {
                const float off = stage == 0 ? atk : dec;
                const double len = secs (tim[(size_t) stage] + off);
                const float to = target (stage + 1, sus);
                if (pos + dt >= len) { dt -= std::max (0.0, len - pos); pos = 0; value = from = to; ++stage; if (stage == 4 && mode == 2) { stage = 0; value = from = lev[0]; } if (stage == 4 && mode == 1) { stage = 5; } }
                else { pos += dt; value = from + (to - from) * (float) (pos / len); dt = 0; }
            }
        }
        else if (stage == 4) value = target (4, sus);
        else if (stage == 5)
        {
            const double len = std::max (0.004, secs (tim[4] + rel));
            pos += dt; value = std::max (0.0f, from * (float) (1.0 - pos / len));
            if (pos >= len) { value = 0; stage = 6; }
        }
        return value;
    }
    bool done() const { return stage == 6 || (stage == 4 && lev[4] <= 0.0f && value <= 0.0f); }
    float value = 0;
private:
    std::array<float, 5> lev {}, tim {};
    float kbd = 0, from = 0; int mode = 0, stage = 6; double pos = 0; bool released = false;
    double secs (float t) const { return envTicks ((int) std::lround (std::clamp (t - kbd, 0.0f, 99.0f))) * kTick; }
    float target (int s, float sus) const { return s == 4 ? std::clamp (lev[4] + sus, 0.0f, 127.0f) : lev[(size_t) s]; }
};

struct SincTable                          // 8-point windowed sinc for the HD mode
{
    float c[513][8];
    SincTable()
    {
        for (int p = 0; p <= 512; ++p)
        {
            double sum = 0;
            for (int i = 0; i < 8; ++i)
            {
                const double x = i - 3 - p / 512.0, w = 0.5 + 0.5 * std::cos (3.14159265358979 * std::clamp (x / 4.0, -1.0, 1.0));
                const double v = (std::abs (x) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * x) / (3.14159265358979 * x)) * w;
                c[p][i] = (float) v; sum += v;
            }
            for (int i = 0; i < 8; ++i) c[p][i] /= (float) sum;
        }
    }
    static const SincTable& get() { static const SincTable t; return t; }
};

class Voice
{
public:
    bool active = false, held = false, sustained = false, fromSeq = false;
    int track = 0, note = 60, wsIndex = 0; uint64_t age = 0;
    const WaveSample* ws = nullptr;
    float level = 0;
    int cost() const { return ws != nullptr && ws->wave != nullptr && ! ws->wave->right.empty() ? 2 : 1; }     // stereo takes two voices, as on the machine

    void start (const WaveSample& w, int trk, int n, float velocity, double glideFrom, int glideTime, const TrackParams& tp, uint32_t rnd)
    {
        ws = &w; track = trk; note = n; vel = velocity; active = held = true; sustained = false;
        dir = w.loop == loopBack ? -1 : 1;
        pos = dir > 0 ? w.start : std::max (w.start, w.end - 1);
        for (int i = 0; i < 3; ++i) env[i].start (w.env[(size_t) i], velocity, n, i == 2 ? tp.attack : 0.0f);
        rng = rnd * 2654435761u + 1; random = (float) (rnd & 0xffff) / 32768.0f - 1.0f;
        lfoPhase = w.lfoReset ? 0.0 : (rnd >> 8 & 0xffff) / 65536.0; age = 0; time = 0; level = 0;
        noisePhase = 0; noiseA = 0; noiseB = nextNoise();
        for (auto& c : s) for (auto& x : c) x = 0;
        glide = glideTime > 0 ? glideFrom - n : 0.0; glideRate = glideTime > 0 ? 1.0 / (envTicks (glideTime) * kTick) : 0.0;
        first = true; relLoop = false; entered = false; tw = 0; grainOn = false; fadeLeft = 0; speedNow = -1; choking = false; wait = 0;
    }
    void noteOff() { held = false; for (auto& e : env) e.release(); if (ws != nullptr && ws->loop == loopRelease) relLoop = true; }
    void kill() { active = false; }
    void choke() { choking = true; }          // out within one short block, without a click
    int wait = 0;                             // samples until it begins: a sequencer note starts where it belongs, not at a block's edge

    // Adds n samples (up to 32) to L/R. speed: 1 = normal, less = SLOW DOWN; keep: at the same pitch.
    void render (float* L, float* R, int n, double rate, bool hd, const Controls& c, const TrackParams& tp, int bend, double masterTune, double speed = 1.0, bool keep = false)
    {
        if (! active) return;
        if (wait > 0) { if (choking) { active = false; return; } if (wait >= n) { wait -= n; return; } L += wait; R += wait; n -= wait; wait = 0; }
        const auto& w = *ws; const auto& wave = *w.wave;
        // SLOW DOWN: the envelopes, the LFO and the glide run on the slowed clock, like the sample itself
        speed = std::clamp (speed, 0.1, 4.0);       // above 1 only for TIME COMPRESS
        if (speedNow < 0) speedNow = speed; else speedNow += (speed - speedNow) * std::min (1.0, n / rate / 0.05);
        if (std::abs (speedNow - speed) < 1e-4) speedNow = speed;
        const double dt = n / rate * speedNow; time += dt;
        const float e1 = env[0].run (dt, 0, 0, 0, 0) / 127.0f, e2 = env[1].run (dt, 0, tp.decay, 0, tp.release) / 127.0f;
        const float e3 = env[2].run (dt, tp.attack, tp.decay, tp.sustain, tp.release);
        const float lfo = runLfo (dt, c, tp), noise = runNoise (dt);
        const auto plain = [&] (int src) -> float
        {
            switch (src)
            {
                case mLfo: return lfo; case mEnv1: return e1; case mEnv2: return e2; case mVel: return vel;
                case mKbd: return (float) (note - 60) / 60.0f; case mPitchWheel: return c.pitchWheel; case mModWheel: return c.modWheel;
                case mPressure: return c.pressure; case mPedal: return c.pedal; case mRandom: return random;
                case mNoise: return noise; case mXctrl: return c.xctrl; default: return 0.0f;
            }
        };
        const float mixed = mixShape (std::clamp (plain (w.mixSrc1) + plain (w.mixSrc2) * (float) w.mixScale / 127.0f, -1.0f, 1.0f), w.mixShape);
        const auto mod = [&] (int src) { return src == mMixer ? mixed : plain (src); };

        if (glide != 0.0) { const double g = glideRate * dt * 12.0; glide = glide > 0 ? std::max (0.0, glide - g) : std::min (0.0, glide + g); }
        const double semis = (w.fixedPitch ? 0.0 : note - w.root) + glide + w.fine + c.pitchWheel * bend + tp.tune + masterTune
                           + e1 * w.pitchEnv * 12.0 / 127.0 * 2.0 + lfo * (w.pitchLfo * 2.0 / 127.0) + mod (w.pitchSrc) * w.pitchAmt * 12.0 / 127.0 + random * w.pitchRandom / 127.0;
        const bool stretch = keep && std::abs (speedNow - 1.0) > 0.001;
        double step = std::pow (2.0, semis / 12.0) * wave.rate / rate * (stretch ? 1.0 : speedNow);
        if (! hd) step = std::floor (step * 2048.0 + 0.5) / 2048.0;              // the ES5506's 11 fraction bits
        step = std::clamp (step, 1.0 / 2048.0, 64.0);

        const float key = (float) (note - 60);
        const float fm = mod (w.fcSrc) * (float) w.fcAmt, fm2 = mod (w.fc2Src) * (float) w.fc2Amt;
        const bool hp = w.filter < 2;
        const float f1 = (float) w.fc1 + e2 * (float) w.fc1Env + key * (float) w.fc1Kbd / 64.0f + fm + tp.cutoff;
        const float f2 = (float) w.fc2 + e2 * (float) w.fc2Env + key * (float) w.fc2Kbd / 64.0f + fm2 + (hp ? 0.0f : fm + tp.cutoff);
        // the coefficient is per sample at the chip's own rate: keep the same corner at any other
        const float fix = (float) (29761.9 / rate);
        const auto coef = [&] (float fc) { const float k = cutoffK (fc); return ! hd ? k : (k >= 0.9995f ? 1.0f : 1.0f - std::pow (1.0f - k, fix)); };
        const float nk1 = coef (f1), nk2 = ! hp ? coef (f2) : f2 <= 0 ? 1.0f : std::pow (highpassK (f2), hd ? fix : 1.0f);
        const float r = std::clamp ((float) w.reso / 100.0f + tp.reso, 0.0f, 1.0f) * 3.6f;
        const float drv = (float) w.drive / 100.0f + tp.drive;

        const float amt = std::clamp (e3 * (1.0f + mod (w.ampSrc) * (float) w.ampAmt / 127.0f), 0.0f, 127.0f);
        const float g = volumeGain (amt) * volumeGain ((float) w.volume) * (float) w.gain;
        level = g;
        const bool stereo = ! wave.right.empty();
        const float pan = std::clamp ((float) w.pan / 64.0f + tp.pan, -1.0f, 1.0f);
        const float nl = stereo ? g * 0.8485f * std::min (1.0f, 1.0f - pan) : g * std::sqrt (0.5f * (1.0f - pan)) * 1.2f;
        const float nr = stereo ? g * 0.8485f * std::min (1.0f, 1.0f + pan) : g * std::sqrt (0.5f * (1.0f + pan)) * 1.2f;

        const float open = choking ? 0.0f : 1.0f;

        // ---- where in memory: the wavesample, its loop, and what WAVE MOD does to them ----
        const int size = (int) (stereo ? std::min (wave.pcm.size(), wave.right.size()) : wave.pcm.size());
        const int16_t* data[2] { wave.pcm.data(), stereo ? wave.right.data() : nullptr };
        const int start = std::clamp (w.start, 0, size), end = std::clamp (w.end, start, size);
        const int baseEnd = std::clamp (w.loopEnd, start, end), baseStart = std::clamp (w.loopStart, start, baseEnd), baseLen = baseEnd - baseStart;
        const bool looping = (w.loop == loopFwd || w.loop == loopBidi || (w.loop == loopRelease && ! relLoop)) && baseLen >= 2;
        const bool trans = looping && w.waveMod == wmTranswave, bidi = w.loop == loopBidi && ! trans;
        const int frames = trans ? std::max (1, (end - baseStart) / baseLen) : 1;
        const float wm = mod (w.waveSrc) * (float) w.waveAmt / 127.0f;
        const float wantTw = trans ? std::clamp ((float) w.transIndex + wm * (float) (frames - 1), 0.0f, (float) (frames - 1)) : 0.0f;
        const auto latch = [&]           // the loop only moves when it comes round, so it never clicks
        {
            ls = baseStart; le = baseEnd; const int d = (int) std::lround (wm * (float) w.waveRange);
            switch (looping ? w.waveMod : wmOff)
            {
                case wmLoopStart: ls = std::clamp (ls + d, start, le - 2); break;
                case wmLoopEnd: le = std::clamp (le + d, ls + 2, end); break;
                case wmLoopPos: { const int x = std::clamp (d, start - ls, end - le); ls += x; le += x; break; }
                case wmSynth: { const int x = std::clamp ((int) (std::abs (nextNoise()) * (float) std::abs (w.waveAmt) / 127.0f * (float) w.waveRange), 0, end - le); ls += x; le += x; break; }
                case wmTranswave: if (! hd) { const int x = std::clamp ((int) std::lround (wantTw), 0, frames - 1) * baseLen; ls += x; le += x; } break;
                default: break;
            }
        };
        if (first)
        {
            gl = nl; gr = nr; k1 = nk1; k2 = nk2; tw = wantTw;
            // as the OS does it: source x amount moves the start, never past the loop's end, once per key
            if (w.waveMod == wmStart) { const double d = std::lround (wm * (float) w.waveRange); pos = dir > 0 ? std::clamp (pos + d, (double) start, (double) std::max (start, (looping ? baseEnd : end) - 2)) : std::clamp (pos - d, (double) start, (double) std::max (start, end - 1)); }
            latch(); first = false;
        }
        if (le > end || ls < start || le - ls < 2) latch();      // edited under a sounding note
        const float in = 1.0f / (float) n, dgl = (nl * open - gl) * in, dgr = (nr * open - gr) * in, dk1 = (nk1 - k1) * in, dk2 = (nk2 - k2) * in, dtw = (wantTw - tw) * in;

        const auto& sinc = SincTable::get(); const int chans = stereo ? 2 : 1;
        const auto at = [&] (const int16_t* d, int i, int way, int off) -> float
        {
            if (looping && way > 0 && i >= le) i = bidi ? std::max (ls, 2 * le - 1 - i) : ls + (i - ls) % (le - ls);
            if (off > 0 && i >= ls) i += off;
            return i >= start && i < end ? (float) d[i] : 0.0f;
        };
        const auto fetch = [&] (const int16_t* d, double p, int way, int off) -> float
        {
            const int ip = (int) std::floor (p);
            if (hd)
            {
                const float* q = sinc.c[(int) ((p - ip) * 512.0 + 0.5)]; float x = 0;
                if (off == 0 && ip > start + 3 && ip + 4 < (looping ? le : end)) { for (int j = 0; j < 8; ++j) x += q[j] * (float) d[ip - 3 + j]; }
                else for (int j = 0; j < 8; ++j) x += q[j] * at (d, ip - 3 + j, way, off);
                return x;
            }
            const float f = (float) ((int) ((p - ip) * 2048.0)) / 2048.0f, a = at (d, ip, way, off);
            return a + (at (d, ip + 1, way, off) - a) * f;
        };
        const bool morph = trans && hd && frames > 1;            // HD: glide between neighbouring waves instead of stepping
        const auto read = [&] (const int16_t* d, double p, int way) -> float
        {
            if (! morph) return fetch (d, p, way, 0);
            const int f = std::clamp ((int) tw, 0, frames - 2); const float x = tw - (float) f, a = fetch (d, p, way, f * baseLen);
            return x <= 0.0f ? a : a + (fetch (d, p, way, (f + 1) * baseLen) - a) * x;
        };
        const auto wrapped = [&] (double p, int way) { return looping && ! bidi && way > 0 && p >= le ? ls + std::fmod (p - ls, (double) (le - ls)) : p; };

        // KEEP PITCH: `pos` is where the slowed sample has got to, `grain` is what is heard. The grain
        // runs at the true speed, so it keeps getting ahead and is taken back to a matching place.
        const bool forward = dir > 0 && ! bidi; const int loopLen = looping && forward ? le - ls : 0;
        if (stretch && ! grainOn)
        {
            grain = pos; grainDir = dir; grainOn = true; hopLeft = (int) (rate * kHop); fadeLeft = 0; loopHit = false;
            if (loopLen > 0)              // is the loop's own beginning struck, or does it run on from its end?
            {
                int head = 0, tail = 0; const int a = (int) (wave.rate * 0.006), b = std::min (loopLen, (int) (wave.rate * 0.02));
                for (int k = 0; k < std::min (a, loopLen); ++k) head = std::max (head, std::abs ((int) data[0][ls + k]));
                for (int k = 1; k <= b; ++k) tail = std::max (tail, std::abs ((int) data[0][le - k]));
                loopHit = head > 400 && head > tail * 2;
            }
        }
        if (! stretch && grainOn) { pos = grain; dir = grainDir; grainOn = false; fadeLeft = 0; }     // carry on from what is being heard
        const auto get = [&] (double p, int way) { return at (data[0], (int) p, way, 0); };
        const int fadeLen = std::max (8, (int) (rate * kFade)), shortFade = std::max (8, (int) (rate * 0.0015));
        const auto jump = [&] (double to, int fade) { oldGrain = grain; oldDir = grainDir; grainDir = dir; grain = wrapped (to, dir); fadeLeft = fadeTotal = fade; hopLeft = (int) (rate * kHop); };
        const auto hitAfter = [&] (double u) { return nextHit (wave.hits, u, loopLen, wave.rate); };
        double due = -1; int dueAt = -1;
        if (grainOn && forward)
        {
            const double h = hitAfter (pos), adv = step * speedNow;
            if (h < pos + adv * n) { due = h; dueAt = std::clamp ((int) std::ceil ((h - pos) / adv), 0, n - 1); }
            else if (fadeLeft == 0)
            {
                double ear = grain; if (loopLen > 0 && ear < pos - loopLen * 0.5) ear += loopLen;
                if (ear < h && ear + (fadeLen + 2 * n) * step >= h) hopLeft = 0;                 // about to play the next hit too early
            }
        }

        for (int i = 0; i < n; ++i)
        {
            float x[2] { 0, 0 };
            if (grainOn)
            {
                if (i == dueAt) jump (due, shortFade);                   // a hit: exactly now, from its beginning
                else if (--hopLeft <= 0 && fadeLeft == 0)
                {
                    double lo = pos - wave.rate * 0.011, hi = pos + wave.rate * 0.011;
                    if (forward)
                    {
                        const double room = (fadeLen + 3 * n + (int) (rate * 0.008)) * step;
const double floor_ = prevHit (wave.hits, pos, loopLen, wave.rate) + wave.rate * 0.012, near = wave.rate * 0.006;
                        lo = std::max (lo, floor_); hi = std::max (hi, lo + near);
                        if (const double top = hitAfter (pos) - room; hi > top) { hi = top; lo = std::min (lo, hi - near); }        // stay clear of the next hit
                        lo = std::max (lo, floor_); hi = std::max (hi, lo);
                    }
                    jump (splice (pos, lo, hi, grain, dir, grainDir, wave.rate, get), fadeLen);
                }
                for (int c2 = 0; c2 < chans; ++c2)
                {
                    x[c2] = read (data[c2], grain, grainDir);
                    if (fadeLeft > 0) { const float m = (float) fadeLeft / (float) fadeTotal; x[c2] += (read (data[c2], oldGrain, oldDir) - x[c2]) * m; }
                }
                grain = wrapped (grain + step * grainDir, grainDir);
                if (fadeLeft > 0) { --fadeLeft; oldGrain = wrapped (oldGrain + step * oldDir, oldDir); }
            }
            else for (int c2 = 0; c2 < chans; ++c2) x[c2] = read (data[c2], pos, dir);

            const float o0 = filter (0, x[0], r, drv, w.filter, w.parallel), o1 = stereo ? filter (1, x[1], r, drv, w.filter, w.parallel) : o0;
            out = o0;
            k1 += dk1; k2 += dk2; gl += dgl; gr += dgr; tw += dtw;
            L[i] += o0 * gl; R[i] += o1 * gr;

            const double was = pos; pos += (stretch ? step * speedNow : step) * dir;
            if (dir > 0)
            {
                if (trans && ! entered && pos >= baseStart) { entered = true; if (was <= baseStart) pos += ls - baseStart; }     // from the attack straight into the chosen wave
                if (looping && pos >= le)
                {
                    if (bidi) { dir = -1; pos = std::max ((double) ls, 2.0 * le - 1 - pos); }
                    else { const double over = std::fmod (pos - le, (double) (le - ls)); latch(); pos = ls + std::min (over, (double) (le - ls - 1)); }
                }
                else if (pos >= end) { active = false; break; }
            }
            else
            {
                if (bidi && looping) { if (pos <= ls) { dir = 1; pos = 2.0 * ls - pos; latch(); pos = std::clamp (pos, (double) start, (double) le - 1); } }
                else if (bidi) { if (pos <= start) dir = 1; }
                else if (pos <= start) { active = false; break; }
            }
        }
        ++age;
        if (env[2].done() || choking) active = false;
        for (auto& c2 : s) for (auto& x : c2) if (! (std::abs (x) < 32.0f)) x = 0;
    }
    float lastOut() const { return out; }
    double position() const { return pos; }
    float transwave() const { return tw; }
private:
    static constexpr double kHop = 0.045, kFade = 0.012;         // KEEP PITCH: a new splice every 45 ms
    EnvRunner env[3];
    float vel = 1, random = 0, gl = 0, gr = 0, k1 = 1, k2 = 1, out = 0, s[2][6] {}, tw = 0, noiseA = 0, noiseB = 0;
    double pos = 0, time = 0, lfoPhase = 0, noisePhase = 0, glide = 0, glideRate = 0, speedNow = -1, grain = 0, oldGrain = 0;
    int dir = 1, ls = 0, le = 0, grainDir = 1, oldDir = 1, hopLeft = 0, fadeLeft = 0; int fadeTotal = 1; bool first = true, relLoop = false, entered = false, grainOn = false, loopHit = false, choking = false;
    uint32_t rng = 1;

    float nextNoise() { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng / 2147483648.0f; }

    // Four one-pole stages. Serial is the chip; parallel (an addition) feeds filter 2 from the input.
    float filter (int c, float x, float r, float drv, int mode, bool parallel)
    {
        auto* q = s[c]; x *= 1.0f / 32768.0f;
        if (drv > 0.0f) { const float a = 1.0f + drv * 9.0f, y = x * a; x = y / (1.0f + std::abs (y)) * (1.0f + 0.35f * drv); }
        if (r > 0.0f) { const float y = x - r * q[4]; x = y / (1.0f + 0.35f * std::abs (y)); x *= 1.0f + 0.25f * r; }
        const float px = q[5]; q[5] = x;
        q[0] += k1 * (x - q[0]);
        const float p2 = q[1]; q[1] += k1 * (q[0] - q[1]);
        float o;
        if (mode == 0)                   // two low-pass on K1, two high-pass on K2
        {
            const float a = parallel ? x : q[1], b = parallel ? px : p2, p3 = q[2];
            q[2] = a - b + k2 * q[2]; q[3] = q[2] - p3 + k2 * q[3];
            o = parallel ? 0.5f * (q[1] + q[3]) : q[3];
        }
        else if (mode == 1)              // three and one
        {
            const float p3 = q[2]; q[2] += k1 * (q[1] - q[2]);
            q[3] = (parallel ? x - px : q[2] - p3) + k2 * q[3]; o = parallel ? 0.5f * (q[2] + q[3]) : q[3];
        }
        else if (mode == 2) { q[2] += k2 * ((parallel ? x : q[1]) - q[2]); q[3] += k2 * (q[2] - q[3]); o = parallel ? 0.5f * (q[1] + q[3]) : q[3]; }
        else { q[2] += k1 * (q[1] - q[2]); q[3] += k2 * ((parallel ? x : q[2]) - q[3]); o = parallel ? 0.5f * (q[2] + q[3]) : q[3]; }
        q[4] = o; return o;
    }

    // Hits on both sides of u, which may lie past the loop's end (the next time round).
    double nextHit (const std::vector<int>& h, double u, int loopLen, double waveRate) const
    {
        constexpr double kNone = 1e15; if (h.empty()) return kNone;
        const auto from = [&] (double x, double end) -> double
        {
            for (auto it = std::lower_bound (h.begin(), h.end(), x, [] (int a, double b) { return a < b; }); it != h.end() && *it < end; ++it)
                if (loopLen == 0 || loopHit || *it < ls || *it > ls + waveRate * 0.003) return *it;
            return kNone;
        };
        if (loopLen == 0) return from (u, kNone);
        double turn = 0; while (u >= le) { u -= loopLen; turn += loopLen; }
        const double a = from (u, le); return a < kNone ? a + turn : from (ls, le) + loopLen + turn;
    }
    double prevHit (const std::vector<int>& h, double u, int loopLen, double waveRate) const
    {
        (void) waveRate; auto it = std::upper_bound (h.begin(), h.end(), u, [] (double a, int b) { return a < b; });
        if (loopLen > 0 && u >= ls && (it == h.begin() || *(it - 1) < ls)) return -1e15;
        return it == h.begin() ? -1e15 : *(it - 1);
    }
    // Where KEEP PITCH carries on: the place between lo and hi whose next few milliseconds look most
    // like what `old` is about to play.
    template <typename Read> static double splice (double want, double lo, double hi, double old, int dir, int oldDir, double waveRate, Read&& get)
    {
        constexpr int kPoints = 40; float ref[kPoints]; const double gap = std::max (1.0, std::floor (waveRate * 0.0002));       // 8 ms compared
        for (int i = 0; i < kPoints; ++i) ref[i] = get (old + i * gap * oldDir, oldDir);
        const auto score = [&] (double p)
        {
            float a = 0, b = 1; for (int i = 0; i < kPoints; ++i) { const float x = get (p + i * gap * dir, dir); a += x * ref[i]; b += x * x; }
            return a / std::sqrt (b);
        };
        lo = std::max (0.0, std::floor (lo)); hi = std::max (lo, std::floor (hi));
        const int coarse = std::max (1, (int) (waveRate * 0.0001)); double best = std::clamp (std::floor (want), lo, hi); float top = score (best);
        for (double p = lo; p <= hi; p += coarse) if (const float x = score (p); x > top) { top = x; best = p; }
        const double mid = best; for (int d = 1 - coarse; d < coarse; ++d) if (mid + d >= lo && mid + d <= hi) if (const float x = score (mid + d); x > top) { top = x; best = mid + d; }
        return best + (old - std::floor (old));
    }

    static float mixShape (float x, int shape)       // MOD MIXER curves
    {
        const float a = std::abs (x);
        switch (shape)
        {
            case 1: return x * a; case 2: return std::copysign (std::sqrt (a), x); case 3: return x * a * a;
            case 4: return std::round (x * 4.0f) / 4.0f; case 5: return std::round (x * 12.0f) / 12.0f; case 6: return a >= 0.5f ? std::copysign (1.0f, x) : 0.0f;
            default: return x;
        }
    }
    float runNoise (double dt)
    {
        noisePhase += dt * lfoHz (ws->noiseRate) * 2.0; if (noisePhase >= 1.0) { noisePhase -= std::floor (noisePhase); noiseA = noiseB; noiseB = nextNoise(); }
        return noiseA + (noiseB - noiseA) * (float) noisePhase;
    }
    float runLfo (double dt, const Controls& c, const TrackParams& tp)
    {
        const auto& w = *ws;
        const double hz = lfoHz (w.lfoRate);
        lfoPhase += dt * hz; lfoPhase -= std::floor (lfoPhase);
        const double p = lfoPhase; float x;
        const float tri = (float) (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4), sine = (float) std::sin (p * 6.283185307179586);
        switch (w.lfoWave)
        {
            case 1: x = sine; break; case 2: x = std::clamp (sine * 1.18f, -1.0f, 1.0f) * 0.5f + tri * 0.5f; break;
            case 3: x = 0.5f + 0.5f * sine; break; case 4: x = 0.5f + 0.5f * tri; break;
            case 5: x = (float) (1 - 2 * p); break; case 6: x = p < 0.5 ? 1.0f : 0.0f; break; default: x = tri; break;
        }
        const double delay = envTicks (w.lfoDelay) * kTick;
        const float fade = delay > 0 ? (float) std::min (1.0, time / delay) : 1.0f;
        float depth = (float) w.lfoDepth / 127.0f + tp.lfo;
        if (w.lfoSrc == mModWheel) depth += c.modWheel * 0.5f; else if (w.lfoSrc == mPressure) depth += c.pressure * 0.5f;
        return x * fade * std::min (1.0f, depth);
    }
};
}
