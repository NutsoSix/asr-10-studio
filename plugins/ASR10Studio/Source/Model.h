// ASR-10 STUDIO data model: wavesamples, layers, instruments, sequences.
// Everything here is immutable once handed to the engine: an edit makes a new copy.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace eps
{
constexpr int kTracks = 8, kLayers = 8, kPpq = 96, kSequences = 80;

struct Wave { std::vector<int16_t> pcm, right; double rate = 44100.0; std::vector<int> hits; std::string origin; };      // origin: "F:<sound>:<n>" when the plugin can make it again

// Where something is struck: the level doubles against the last 20 ms. Found once when a wave is
// made; SLOW DOWN keeps these on time and chopping cuts at them.
inline void findHits (Wave& w)
{
    w.hits.clear(); const int block = std::max (4, (int) (w.rate * 0.001)), n = (int) w.pcm.size(); constexpr int kBack = 20; int peak[kBack] {}, last = -1000000;
    for (int k = 0; k * block < n; ++k)
    {
        const int at = k * block, to = std::min (n, at + block); int top = 0, before = 0;
        for (int i = at; i < to; ++i) { top = std::max (top, std::abs ((int) w.pcm[(size_t) i])); if (i < (int) w.right.size()) top = std::max (top, std::abs ((int) w.right[(size_t) i])); }
        for (int x : peak) before = std::max (before, x);
        if (top > 400 && top > before * 2 && at - last > (int) (w.rate * 0.04))         {
            const auto level = [&] (int i) { return std::max (std::abs ((int) w.pcm[(size_t) i]), i < (int) w.right.size() ? std::abs ((int) w.right[(size_t) i]) : 0); };
            const int edge = before + (top - before) / 10; int i = std::max (0, at - block); while (i < to - 1 && level (i) <= edge) ++i;       // to the sample
            last = at; w.hits.push_back (std::max (0, i - block / 5));
        }
        peak[k % kBack] = top;
    }
}

enum ModSource { mOff, mLfo, mEnv1, mEnv2, mVel, mKbd, mPitchWheel, mModWheel, mPressure, mPedal, mRandom, mNoise, mXctrl, mMixer, mSources };
inline const char* const kModNames[] = { "OFF", "LFO", "ENV1", "ENV2", "VEL", "KBD", "PITCHWHL", "MODWHEEL", "PRESSURE", "PEDAL", "RANDOM", "NOISE", "XCTRL", "MIXER" };
enum WaveMod { wmOff, wmStart, wmLoopStart, wmLoopEnd, wmLoopPos, wmTranswave, wmSynth, waveMods };
inline const char* const kWaveModNames[] = { "OFF", "START", "LOOP-START", "LOOP-END", "LOOP-POSITION", "TRANSWAVE", "SYNTHESIZED" };
inline const char* const kMixShapes[] = { "LINEAR", "CONVEX", "CONCAVE", "STEEP", "QUANTIZE 4", "QUANTIZE 12", "SWITCH" };
enum LoopMode { loopOff, loopBack, loopFwd, loopBidi, loopRelease, loopModes };
inline const char* const kLoopNames[] = { "FORWARD-NOLOOP", "BACKWARD-NOLOOP", "LOOP-FORWARD", "LOOP-BIDIRECT", "LOOP AND RELEASE" };
inline const char* const kFilterNames[] = { "F1=2LP F2=2HP", "F1=3LP F2=1HP", "F1=2LP F2=2LP", "F1=3LP F2=1LP" };
inline const char* const kLfoNames[] = { "TRIANGLE", "SINE", "SINE-TRI", "POS-SINE", "POS-TRI", "SAWTOOTH", "SQUARE" };
inline const char* const kEnvModes[] = { "NORMAL", "FINISH", "REPEAT" };

// Five levels, four times between them, then the release. Soft and hard: at velocity 1 and 127.
struct Env
{
    std::array<uint8_t, 5> soft { 127, 127, 127, 127, 127 }, hard { 127, 127, 127, 127, 127 };
    std::array<uint8_t, 5> time { 0, 0, 0, 0, 10 };
    int mode = 0, kbdTime = 0, velAttack = 0;
};
struct EnvShape { const char* name; Env env; };
// The shapes the machine offers under ENV TYPE.
inline const EnvShape kEnvShapes[] = {
    { "FULL ON",       { {127,127,127,127,127}, {127,127,127,127,127}, {20,20,20,20,10}, 0 } },
    { "ALL ZEROS",     { {0,0,0,0,0}, {0,0,0,0,0}, {0,0,0,0,0}, 0 } },
    { "FULL VELRANGE", { {0,0,0,0,0}, {127,127,127,127,127}, {20,20,20,20,10}, 0 } },
    { "SLOW STRING",   { {40,90,90,90,90}, {40,127,127,127,127}, {30,40,40,40,30}, 0 } },
    { "PIANO DECAY",   { {70,60,58,55,0}, {127,127,100,64,0}, {26,26,40,49,10}, 0 } },
    { "PERCUSSION",    { {90,90,30,25,0}, {127,127,112,90,0}, {20,40,40,50,0}, 1 } },
    { "RAMP UP",       { {0,64,60,54,50}, {0,127,98,82,78}, {58,40,40,40,16}, 0 } },
    { "RAMP DOWN",     { {96,0,0,0,0}, {127,0,0,0,0}, {67,40,40,40,16}, 0 } },
    { "SHORT BLIP",    { {0,127,0,0,0}, {2,127,0,0,0}, {2,20,40,40,16}, 0 } },
    { "BRASS FILTER",  { {0,64,58,53,40}, {34,127,98,82,48}, {30,40,40,40,16}, 0 } },
    { "REPEAT TRIANG", { {0,64,0,0,0}, {0,127,0,0,0}, {6,6,0,0,16}, 2 } },
    { "REPEAT RAMP",   { {64,64,0,0,0}, {127,127,0,0,0}, {0,5,0,0,16}, 2 } },
};

struct WaveSample
{
    std::string name = "WAVESAMPLE";
    std::shared_ptr<const Wave> wave;
    int layer = 0, root = 60, keyLo = 0, keyHi = 127, velLo = 0, velHi = 127;
    double fine = 0.0;                                  // semitones
    int start = 0, end = 0, loopStart = 0, loopEnd = 0, loop = loopOff;    // end and loopEnd exclusive
    int volume = 127, pan = 0, choke = 0; double gain = 1.0; bool fixedPitch = false;
    std::array<Env, 3> env;                              // pitch, filter, amplitude
    int pitchEnv = 0, pitchLfo = 0, pitchSrc = mOff, pitchAmt = 0, pitchRandom = 0;
    int filter = 3, fc1 = 127, fc2 = 127, fc1Env = 0, fc2Env = 0, fc1Kbd = 0, fc2Kbd = 0;
    int fcSrc = mOff, fcAmt = 0, reso = 0, drive = 0;
    int fc2Src = mOff, fc2Amt = 0; bool parallel = false;       // filter 2's own modulator; parallel routing is an addition
    int ampSrc = mOff, ampAmt = 0;
    int waveMod = wmOff, waveSrc = mOff, waveAmt = 0, waveRange = 1024, transIndex = 0;     // amount -127..127 of the range in samples; a transwave is loop-sized steps from loopStart to end
    int mixSrc1 = mOff, mixSrc2 = mOff, mixScale = 127, mixShape = 0, noiseRate = 40; bool lfoReset = true;
    int lfoWave = 0, lfoRate = 60, lfoDepth = 0, lfoDelay = 0, lfoSrc = mModWheel;

    WaveSample()
    {
        env[0] = kEnvShapes[1].env; env[1] = kEnvShapes[0].env;
        env[2].soft = { 40, 40, 40, 40, 40 };
    }
};
struct Layer { std::string name = "LAYER"; int velLo = 0, velHi = 127, glide = 0; bool legato = false; };

struct Instrument
{
    std::string name = "EMPTY", source;                  // source: how to find it again (factory name)
    uint32_t uid = 0;
    bool kit = false;
    std::array<Layer, kLayers> layers;
    std::array<uint8_t, 4> patch { 0xff, 0xff, 0xff, 0xff };   // layers under patch select 00, *0, 0*, **
    std::vector<WaveSample> ws;
    std::array<int, 8> rowNotes { 36, 38, 42, 46, 39, 41, 45, 49 };
    std::array<std::string, 8> rowNames;
    int bend = 2;
};

struct SeqEvent
{
    int tick = 0, length = 12; uint8_t track = 0, note = 60, vel = 100, chance = 100, ratchet = 1;      // chance in percent; ratchet = strikes inside the note's length
    float fine = 0;                                    // a part of a tick, for chopped loops: gone as soon as the note is moved
    bool mute = false, sel = false; int64_t bornPass = -1;                                               // sel: marked in the editor, not saved
};
struct Sequence
{
    std::string name; int bars = 1, beats = 4;            // beats: quarter notes in a bar
    std::vector<SeqEvent> events;                        // sorted by tick
    int length() const { return bars * beats * kPpq; }
    void sort() { std::stable_sort (events.begin(), events.end(), [] (auto& a, auto& b) { return a.tick < b.tick; }); }
};
struct SongStep { int seq = 0, repeats = 1; uint8_t mutes = 0; };     // mutes: one bit per track
struct SeqBank { std::array<Sequence, kSequences> seq; std::vector<SongStep> song; };
}
