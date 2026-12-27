#include "Library.h"
#include "Laws.h"
#include <future>
#include <map>
#include <mutex>

namespace eps
{
namespace
{
std::mutex& cacheLock() { static std::mutex m; return m; }
std::map<std::string, InstPtr>& cache() { static std::map<std::string, InstPtr> c; return c; }
constexpr int kMaxFrames = 48000 * 60 * 5;

std::shared_ptr<const Wave> toWave (const juce::AudioBuffer<float>& b, double rate)      // both sides, if there are two
{
    auto w = std::make_shared<Wave>(); w->rate = rate;
    for (int c = 0; c < std::min (2, b.getNumChannels()); ++c)
    {
        auto& p = c == 0 ? w->pcm : w->right; p.resize ((size_t) b.getNumSamples()); const auto* s = b.getReadPointer (c);
        for (size_t i = 0; i < p.size(); ++i) p[i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, s[i]) * 32767.0f);
    }
    if (w->right == w->pcm) w->right.clear();       // the same twice is mono
    findHits (*w); return w;
}

// One description of the file format, used for writing and for reading.
struct Writer
{
    juce::MemoryOutputStream& o; static constexpr bool reading = false;
    void operator() (std::string& s) { o.writeString (juce::String::fromUTF8 (s.c_str())); }
    void operator() (double& v) { o.writeDouble (v); }
    void operator() (bool& v) { o.writeBool (v); }
    void operator() (int& v) { o.writeInt (v); }
    void operator() (uint8_t& v) { o.writeByte ((char) v); }
};
struct Reader
{
    juce::MemoryInputStream& i; static constexpr bool reading = true;
    void operator() (std::string& s) { s = i.readString().substring (0, 200).toStdString(); }
    void operator() (double& v) { v = i.readDouble(); if (! std::isfinite (v)) v = 0; }
    void operator() (bool& v) { v = i.readBool(); }
    void operator() (int& v) { v = i.readInt(); }
    void operator() (uint8_t& v) { v = (uint8_t) i.readByte(); }
};
template <typename A> void visit (A& a, Env& e) { for (auto& x : e.soft) a (x); for (auto& x : e.hard) a (x); for (auto& x : e.time) a (x); a (e.mode); a (e.kbdTime); a (e.velAttack); }
template <typename A> void visit (A& a, WaveSample& w)
{
    a (w.name); for (int* v : { &w.layer, &w.root, &w.keyLo, &w.keyHi, &w.velLo, &w.velHi, &w.start, &w.end, &w.loopStart, &w.loopEnd, &w.loop, &w.volume, &w.pan, &w.choke,
        &w.pitchEnv, &w.pitchLfo, &w.pitchSrc, &w.pitchAmt, &w.pitchRandom, &w.filter, &w.fc1, &w.fc2, &w.fc1Env, &w.fc2Env, &w.fc1Kbd, &w.fc2Kbd, &w.fcSrc, &w.fcAmt, &w.reso, &w.drive,
        &w.ampSrc, &w.ampAmt, &w.lfoWave, &w.lfoRate, &w.lfoDepth, &w.lfoDelay, &w.lfoSrc,
        &w.fc2Src, &w.fc2Amt, &w.waveMod, &w.waveSrc, &w.waveAmt, &w.waveRange, &w.transIndex, &w.mixSrc1, &w.mixSrc2, &w.mixScale, &w.mixShape, &w.noiseRate }) a (*v);
    a (w.fine); a (w.gain); a (w.fixedPitch); a (w.parallel); a (w.lfoReset); for (auto& e : w.env) visit (a, e);
}
template <typename A> void visit (A& a, Instrument& i)
{
    a (i.name); a (i.source); a (i.kit); a (i.bend); for (auto& l : i.layers) { a (l.name); a (l.velLo); a (l.velHi); a (l.glide); a (l.legato); }
    for (auto& p : i.patch) a (p); for (auto& r : i.rowNotes) a (r); for (auto& r : i.rowNames) a (r);
}
void tidy (WaveSample& w)          // a damaged file must never reach the audio thread with wild numbers
{
    const int n = w.wave != nullptr ? (int) w.wave->pcm.size() : 0; const auto c = [] (int& v, int lo, int hi) { v = std::clamp (v, lo, hi); };
    c (w.layer, 0, kLayers - 1); c (w.root, 0, 127); c (w.keyLo, 0, 127); c (w.keyHi, 0, 127); c (w.velLo, 0, 127); c (w.velHi, 0, 127);
    c (w.start, 0, std::max (0, n - 2)); c (w.end, w.start, n); c (w.loopEnd, w.start, w.end); c (w.loopStart, w.start, w.loopEnd); c (w.loop, 0, loopModes - 1); if (w.loopEnd - w.loopStart < 2 && w.loop >= loopFwd) w.loop = loopOff;
    c (w.volume, 0, 127); c (w.pan, -64, 64); c (w.choke, 0, 16); c (w.filter, 0, 3); c (w.fc1, 0, 127); c (w.fc2, 0, 127); c (w.reso, 0, 100); c (w.drive, 0, 100); c (w.lfoWave, 0, 6); c (w.lfoRate, 0, 99); c (w.lfoDepth, 0, 127); c (w.lfoDelay, 0, 99); c (w.pitchRandom, 0, 127);
    c (w.waveMod, 0, waveMods - 1); c (w.waveRange, 0, 1 << 24); c (w.transIndex, 0, 4096); c (w.mixShape, 0, 6); c (w.noiseRate, 0, 99);
    for (int* m : { &w.pitchSrc, &w.fcSrc, &w.ampSrc, &w.lfoSrc, &w.fc2Src, &w.waveSrc, &w.mixSrc1, &w.mixSrc2 }) c (*m, 0, mSources - 1);
    for (int* m : { &w.pitchEnv, &w.pitchLfo, &w.pitchAmt, &w.fc1Env, &w.fc2Env, &w.fc1Kbd, &w.fc2Kbd, &w.fcAmt, &w.ampAmt, &w.fc2Amt, &w.waveAmt, &w.mixScale }) c (*m, -127, 127);
    w.fine = std::clamp (w.fine, -48.0, 48.0); w.gain = std::clamp (w.gain, 0.0, 10.0);
    for (auto& e : w.env) { c (e.mode, 0, 2); c (e.kbdTime, -99, 99); c (e.velAttack, 0, 99); for (auto& t : e.time) t = std::min<uint8_t> (t, 99); for (auto& t : e.soft) t = std::min<uint8_t> (t, 127); for (auto& t : e.hard) t = std::min<uint8_t> (t, 127); }
}
juce::String cleanName (const juce::String& s) { return s.trim().toUpperCase().substring (0, 24); }
bool readFile (const juce::File& f, juce::AudioBuffer<float>& b, double& rate, int& root, int& ls, int& le, juce::String& error)
{
    juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f));
    if (r == nullptr) { error = f.getFileName() + " is not an audio file I can read."; return false; }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, kMaxFrames); if (n < 4) { error = f.getFileName() + " is empty."; return false; }
    b.setSize (std::min (2, (int) r->numChannels), n); r->read (&b, 0, n, 0, true, b.getNumChannels() > 1); rate = r->sampleRate;
    const auto& md = r->metadataValues; root = md.getValue ("MidiUnityNote", "-1").getIntValue(); ls = le = -1;
    if (md.getValue ("NumSampleLoops", "0").getIntValue() > 0) { ls = md.getValue ("Loop0Start", "-1").getIntValue(); le = md.getValue ("Loop0End", "-1").getIntValue() + 1; }
    return true;
}
void addWave (Instrument& i, WaveSample w, const juce::AudioBuffer<float>& b, double rate) { w.wave = toWave (b, rate); tidy (w); i.ws.push_back (w); }
}

InstPtr factoryInstrument (const std::string& name)
{
    { const std::lock_guard l (cacheLock()); if (auto it = cache().find (name); it != cache().end()) return it->second; }
    auto i = makeFactory (name); if (i == nullptr) return nullptr;
    const std::lock_guard l (cacheLock()); return cache().emplace (name, i).first->second;
}
void warmFactory (const std::vector<std::string>& names)
{
    std::vector<std::future<void>> jobs; std::atomic<size_t> next { 0 };
    const auto work = [&] { for (size_t k; (k = next++) < names.size();) factoryInstrument (names[k]); };
    for (int t = 0; t < std::clamp (juce::SystemStats::getNumCpus() - 1, 1, 5); ++t) jobs.push_back (std::async (std::launch::async, work));
}

juce::MemoryBlock saveInstrument (const Instrument& src)
{
    Instrument i = src; juce::MemoryBlock mb;
    {
        juce::MemoryOutputStream o (mb, false); o.write ("A10I", 4); o.writeInt (1); Writer a { o }; visit (a, i);
        std::map<const Wave*, int> ids; std::vector<const Wave*> list;
        for (auto& w : i.ws) if (w.wave != nullptr && ids.emplace (w.wave.get(), (int) list.size()).second) list.push_back (w.wave.get());
        o.writeInt ((int) list.size());
        for (auto* w : list)
        {
            o.writeString (juce::String (w->origin)); o.writeDouble (w->rate); if (! w->origin.empty()) continue;
            juce::MemoryBlock flac;                                    // lossless, about half the size
            { juce::FlacAudioFormat f; std::unique_ptr<juce::OutputStream> s = std::make_unique<juce::MemoryOutputStream> (flac, false); auto wr = f.createWriterFor (s, juce::AudioFormatWriterOptions{}.withSampleRate (44100.0).withNumChannels (w->right.size() == w->pcm.size() ? 2 : 1).withBitsPerSample (16).withQualityOptionIndex (5));
              if (wr != nullptr) { std::vector<int> t (w->pcm.size()), u (w->right.size() == w->pcm.size() ? w->right.size() : 0); for (size_t k = 0; k < t.size(); ++k) t[k] = w->pcm[k] << 16; for (size_t k = 0; k < u.size(); ++k) u[k] = w->right[k] << 16; const int* ch[] { t.data(), u.empty() ? nullptr : u.data(), nullptr }; wr->write (ch, (int) t.size()); } }
            o.writeInt ((int) w->pcm.size()); o.writeInt ((int) flac.getSize()); o.write (flac.getData(), flac.getSize());
        }
        o.writeInt ((int) i.ws.size()); for (auto& w : i.ws) { o.writeInt (w.wave != nullptr ? ids[w.wave.get()] : -1); visit (a, w); }
    }
    return mb;
}
std::shared_ptr<Instrument> loadInstrument (const void* d, size_t n)
{
    juce::MemoryInputStream s (d, n, false); char m[4] {}; if (s.read (m, 4) != 4 || std::memcmp (m, "A10I", 4) != 0 || s.readInt() != 1) return nullptr;
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); Reader a { s }; visit (a, *i); i->bend = std::clamp (i->bend, 0, 24); for (auto& r : i->rowNotes) r = std::clamp (r, 0, 127);
    std::vector<std::shared_ptr<const Wave>> waves; const int nw = s.readInt(); if (nw < 0 || nw > 4096) return nullptr;
    for (int k = 0; k < nw; ++k)
    {
        const auto origin = s.readString().toStdString(); const double rate = s.readDouble();
        if (! origin.empty())
        {
            const auto c = origin.rfind (':'); std::shared_ptr<const Wave> w;
            if (c != std::string::npos && c > 2) if (auto f = factoryInstrument (origin.substr (2, c - 2))) { const auto idx = (size_t) juce::String (origin.substr (c + 1)).getIntValue(); if (idx < f->ws.size()) w = f->ws[idx].wave; }
            waves.push_back (w); continue;
        }
        const int frames = s.readInt(), bytes = s.readInt(); if (frames < 0 || frames > 48000 * 600 || bytes < 0 || bytes > s.getNumBytesRemaining()) return nullptr;
        juce::MemoryBlock fl; s.readIntoMemoryBlock (fl, bytes); auto w = std::make_shared<Wave>(); w->rate = rate >= 1000 && rate <= 400000 ? rate : 44100.0;
        juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> r (f.createReaderFor (new juce::MemoryInputStream (fl, false), true));
        if (r != nullptr)
        {
            const int c = (int) std::min<juce::int64> (frames, r->lengthInSamples), sides = std::min (2, (int) r->numChannels); std::vector<int> t[2]; int* ch[] { nullptr, nullptr, nullptr };
            for (int q = 0; q < sides; ++q) { t[q].resize ((size_t) c); ch[q] = t[q].data(); } r->read (ch, sides, 0, c, false);
            for (int q = 0; q < sides; ++q) { auto& p = q == 0 ? w->pcm : w->right; p.resize ((size_t) c); for (size_t k2 = 0; k2 < p.size(); ++k2) p[k2] = (int16_t) (t[q][k2] >> 16); }
        }
        findHits (*w);
        waves.push_back (w);
    }
    const int nz = s.readInt(); if (nz < 0 || nz > 4096) return nullptr;
    for (int k = 0; k < nz; ++k) { WaveSample w; const int id = s.readInt(); visit (a, w); if (id >= 0 && id < (int) waves.size()) w.wave = waves[(size_t) id]; if (w.wave == nullptr || w.wave->pcm.size() < 4) continue; tidy (w); i->ws.push_back (w); }
    return i;
}

juce::MemoryBlock saveBank (const SeqBank& b)
{
    juce::MemoryBlock mb; { juce::MemoryOutputStream o (mb, false); o.write ("A10S", 4); o.writeInt (1);
        for (auto& q : b.seq) { o.writeString (juce::String (q.name)); o.writeInt (q.bars); o.writeInt (q.beats); o.writeInt ((int) q.events.size()); for (auto& e : q.events) { o.writeInt (e.tick); o.writeInt (e.length); o.writeByte ((char) e.track); o.writeByte ((char) e.note); o.writeByte ((char) e.vel); o.writeByte ((char) e.chance); o.writeByte ((char) e.ratchet); o.writeBool (e.mute); o.writeFloat (e.fine); } }
        o.writeInt ((int) b.song.size()); for (auto& s : b.song) { o.writeInt (s.seq); o.writeInt (s.repeats); o.writeByte ((char) s.mutes); } }
    return mb;
}
std::shared_ptr<SeqBank> loadBank (const void* d, size_t n)
{
    juce::MemoryInputStream s (d, n, false); char m[4] {}; if (s.read (m, 4) != 4 || std::memcmp (m, "A10S", 4) != 0 || s.readInt() != 1) return nullptr;
    auto b = std::make_shared<SeqBank>();
    for (auto& q : b->seq)
    {
        q.name = s.readString().substring (0, 40).toStdString(); q.bars = std::clamp (s.readInt(), 1, 64); q.beats = std::clamp (s.readInt(), 2, 7); const int c = s.readInt(); if (c < 0 || c > 200000) return nullptr;
        for (int k = 0; k < c && ! s.isExhausted(); ++k) { SeqEvent e; e.tick = std::clamp (s.readInt(), 0, q.length() - 1); e.length = std::clamp (s.readInt(), 1, q.length()); e.track = (uint8_t) std::min (7, (int) (uint8_t) s.readByte()); e.note = (uint8_t) (s.readByte() & 127); e.vel = (uint8_t) std::max (1, s.readByte() & 127); e.chance = (uint8_t) std::clamp ((int) s.readByte(), 0, 100); e.ratchet = (uint8_t) std::clamp ((int) s.readByte(), 1, 16); e.mute = s.readBool(); if (const float x = s.readFloat(); std::abs (x) <= 0.5f) e.fine = x; q.events.push_back (e); }
        q.sort();
    }
    const int c = s.readInt(); for (int k = 0; k < std::clamp (c, 0, 256); ++k) { const int sq = std::clamp (s.readInt(), 0, kSequences - 1); const int rp = std::clamp (s.readInt(), 1, 99); b->song.push_back ({ sq, rp, (uint8_t) s.readByte() }); }
    return b;
}

std::shared_ptr<Instrument> importAudio (const juce::File& f, juce::String& error)
{
    juce::AudioBuffer<float> b; double rate; int root, ls, le; if (! readFile (f, b, rate, root, ls, le, error)) return nullptr;
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->name = cleanName (f.getFileNameWithoutExtension()).toStdString(); i->rowNotes = { 60, 62, 63, 65, 67, 69, 70, 72 };
    WaveSample w; w.name = i->name; w.root = root > 0 && root < 128 ? root : 60; w.end = b.getNumSamples(); w.loopEnd = w.end; if (ls >= 0 && le > ls + 2 && le <= w.end) { w.loop = loopFwd; w.loopStart = ls; w.loopEnd = le; } w.env[2].time = { 0, 0, 0, 0, 12 };
    addWave (*i, w, b, rate); return i;
}
std::shared_ptr<Instrument> importKit (const juce::Array<juce::File>& files, juce::String& error)
{
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->kit = true; i->name = files.isEmpty() ? "KIT" : cleanName (files[0].getParentDirectory().getFileName()).toStdString(); int note = 36, row = 0;
    for (auto& f : files)
    {
        juce::AudioBuffer<float> b; double rate; int root, ls, le; if (note > 100 || ! readFile (f, b, rate, root, ls, le, error)) continue;
        WaveSample w; w.name = cleanName (f.getFileNameWithoutExtension()).toStdString(); w.root = w.keyLo = w.keyHi = note; w.end = w.loopEnd = b.getNumSamples(); w.env[2].time = { 0, 0, 0, 0, 40 };
        if (row < 8) { i->rowNotes[(size_t) row] = note; i->rowNames[(size_t) row] = w.name; ++row; } ++note; addWave (*i, w, b, rate);
    }
    if (i->ws.empty()) return nullptr; error.clear(); return i;
}

std::vector<DiskItem> diskItems (const disk::Image& im)
{
    std::vector<DiskItem> v; for (auto& p : im.programs) v.push_back ({ true, p.id, p.name.trim() }); for (auto& s : im.samples) v.push_back ({ false, s.id, s.name.trim() }); return v;
}
std::shared_ptr<Instrument> importDisk (const disk::Image& im, const DiskItem& it, juce::String& error)
{
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->name = cleanName (it.name).toStdString(); i->rowNotes = { 60, 62, 63, 65, 67, 69, 70, 72 };
    std::map<juce::String, std::shared_ptr<const Wave>> waves; juce::String first;
    const auto add = [&] (const disk::Zone& z)
    {
        const auto* s = im.find (z.sampleId); if (s == nullptr) return; auto& wv = waves[z.sampleId];
        if (wv == nullptr) { juce::AudioBuffer<float> b; juce::String e; if (! im.load (*s, b, e) || b.getNumSamples() < 4) { if (first.isEmpty()) first = e; return; } if (s->reverse) b.reverse (0, b.getNumSamples()); wv = toWave (b, s->rate); }
        WaveSample w; w.name = cleanName (s->name).toStdString(); w.root = z.root >= 0 ? z.root : s->root; w.keyLo = z.loKey; w.keyHi = z.hiKey; w.velLo = z.loVel; w.velHi = z.hiVel; w.fine = z.tune; w.pan = juce::roundToInt (z.pan * 64); w.gain = z.level; w.fixedPitch = z.fixedPitch || z.keyTrack == 0; w.end = w.loopEnd = (int) wv->pcm.size();
        if (s->loopStart >= 0 && s->loopEnd > s->loopStart + 2 && z.playMode != 3 && z.playMode != 4) { w.loopStart = s->loopStart; w.loopEnd = std::min (w.end, s->loopEnd + 1); w.loop = s->loopType == 1 ? loopBidi : s->loopType == 2 || z.playMode == 2 ? loopRelease : loopFwd; }
        w.env[2].time = { 0, 0, 0, 0, 18 };
        if (z.envAttack >= 0) { const auto t = [] (double sec) { int k = 0; while (k < 99 && envTicks (k) * 0.012 < sec) ++k; return (uint8_t) k; }; const auto sus = (uint8_t) std::clamp (127 + 20.0 * std::log10 (std::max (0.0005f, z.envSustain)) * 127 / 96.0, 0.0, 127.0); w.env[2].hard = { (uint8_t) (z.envAttack > 0.01f ? 0 : 127), 127, 127, sus, sus }; w.env[2].soft = w.env[2].hard; for (auto& x : w.env[2].soft) x = (uint8_t) (x * 0.5); w.env[2].time = { t (z.envAttack), t (z.envHold), t (z.envDecay), 0, t (z.envRelease) }; }
        // zones that overlap go on layers of their own
        w.wave = wv;
        for (w.layer = 0; w.layer < kLayers; ++w.layer) { bool clash = false; for (auto& o : i->ws) clash |= o.layer == w.layer && o.keyLo <= w.keyHi && o.keyHi >= w.keyLo && o.velLo <= w.velHi && o.velHi >= w.velLo; if (! clash) break; }
        if (w.layer < kLayers) { tidy (w); i->ws.push_back (w); }
    };
    if (it.program) { if (auto* p = im.findProgram (it.id)) for (auto& z : p->zones) if (! z.onRelease) add (z); }
    else { disk::Zone z; z.sampleId = it.id; add (z); }
    if (i->ws.empty()) { error = first.isNotEmpty() ? first : it.name + " holds no playable samples."; return nullptr; }
    return i;
}

bool saveMidi (const Sequence& q, double bpm, const juce::File& f)
{
    juce::MidiFile m; m.setTicksPerQuarterNote (kPpq); juce::MidiMessageSequence head; head.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm))); head.addEvent (juce::MidiMessage::timeSignatureMetaEvent (q.beats, 4)); head.addEvent (juce::MidiMessage::textMetaEvent (3, juce::String (q.name))); m.addTrack (head);
    for (int t = 0; t < kTracks; ++t)
    {
        juce::MidiMessageSequence s; for (auto& e : q.events) if (e.track == t && ! e.mute) { s.addEvent (juce::MidiMessage::noteOn (t + 1, e.note, e.vel), e.tick); s.addEvent (juce::MidiMessage::noteOff (t + 1, e.note), std::min (q.length(), e.tick + e.length)); }
        if (s.getNumEvents() > 0) { s.sort(); s.addEvent (juce::MidiMessage::endOfTrack(), q.length()); m.addTrack (s); }
    }
    f.deleteFile(); juce::FileOutputStream o (f); return o.openedOk() && m.writeTo (o);
}
bool loadMidi (const juce::File& f, Sequence& q, int only, juce::String& error)
{
    juce::MidiFile m; juce::FileInputStream i (f); if (! i.openedOk() || ! m.readFrom (i) || m.getTimeFormat() <= 0) { error = f.getFileName() + " is not a MIDI file I can read."; return false; }
    const double k = (double) kPpq / m.getTimeFormat(); std::vector<SeqEvent> got; double last = 0;
    for (int t = 0; t < m.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence s (*m.getTrack (t)); s.updateMatchedPairs();
        for (auto* h : s) if (h->message.isNoteOn()) { SeqEvent e; e.tick = juce::roundToInt (h->message.getTimeStamp() * k); e.length = std::max (3, h->noteOffObject != nullptr ? juce::roundToInt (h->noteOffObject->message.getTimeStamp() * k) - e.tick : 24); e.note = (uint8_t) h->message.getNoteNumber(); e.vel = h->message.getVelocity(); const int ch = h->message.getChannel() - 1; if (only < 0 && ch >= kTracks) continue; e.track = (uint8_t) (only >= 0 ? only : ch); last = std::max (last, (double) e.tick + e.length); got.push_back (e); }
    }
    if (got.empty()) { error = f.getFileName() + " holds no notes."; return false; }
    if (only >= 0) std::erase_if (q.events, [&] (auto& e) { return e.track == only; }); else q.events.clear();
    q.bars = std::clamp ((int) std::ceil ((last - kPpq / 4.0) / (q.beats * kPpq)), only >= 0 ? q.bars : 1, 64); for (auto& e : got) if (e.tick < q.length()) q.events.push_back (e); q.sort(); return true;
}

std::vector<std::vector<uint8_t>> diskFiles (const juce::File& f)
{
    juce::MemoryBlock mb; std::vector<std::vector<uint8_t>> out;
    if (f.hasFileExtension ("zip")) { juce::ZipFile z (f); for (int i = 0; i < z.getNumEntries(); ++i) { const auto sz = z.getEntry (i)->uncompressedSize; if (sz == 1638400 || sz == 819200) if (std::unique_ptr<juce::InputStream> s { z.createStreamForEntry (i) }) { s->readIntoMemoryBlock (mb); break; } } }
    else if (f.getSize() >= 819200 && f.getSize() <= 4000000) f.loadFileAsData (mb);
    const auto* d = (const uint8_t*) mb.getData(); const size_t n = mb.getSize(); constexpr size_t B = 512; if (n < 20 * B) return out;
    const auto be = [&] (size_t a, int c) { uint32_t v = 0; for (int i = 0; i < c; ++i) v = v << 8 | (a + (size_t) i < n ? d[a + (size_t) i] : 0u); return v; };
    for (size_t e = 0x600; e + 26 <= 0xa00 && e + 26 <= n; e += 26)
    {
        if (d[e + 1] == 0) continue; const uint32_t size = be (e + 14, 2); uint32_t b = be (e + 18, 4); std::vector<uint8_t> v;
        for (uint32_t k = 0; k < size && k < 512 && b > 2 && (size_t) (b + 1) * B <= n; ++k) { v.insert (v.end(), d + b * B, d + (b + 1) * B); const uint32_t next = be ((5 + b / 170) * B + b % 170 * 3, 3); if (next < 3) break; b = next; }
        if (v.size() >= 0x200) out.push_back (std::move (v));
    }
    return out;
}
}
