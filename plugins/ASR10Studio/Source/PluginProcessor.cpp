#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <thread>

using namespace eps;
using juce::String; using juce::File;
namespace
{
enum { gVol, gTune, gHd, gFxOn, gFx, gTempo, gSwing, gPlay, gRec, gSong, gClick, gSync, gSeq, gTrack, gPatch, gQuant, gMulti, gMon, gSrc, gThr, gSlow, gKeep, gCount_, gBars, gCount };
const char* const kGlobal[gCount] { "volume", "tune", "hd", "fxon", "fx", "tempo", "swing", "play", "record", "song", "click", "sync", "sequence", "track", "patch", "quantize", "multi", "monitor", "samplesource", "threshold", "slow", "slowkeep", "countin", "samplebars" };
const char* const kTrack[15] { "vol", "pan", "mute", "cutoff", "reso", "attack", "decay", "sustain", "release", "lfo", "bus", "tune", "drive", "slow", "solo" };
const int kQuant[] { 1, 96 / 8, 96 / 6, 96 / 4, 96 / 3, 96 / 2, 96 };
const char* const kStart[8] { "DRUMS 01", "UPRIGHT BASS", "ELECTRIC PIANO", "STRINGS", "BRASS SECTION", "FLUTE", "SYNTH BASS", "ORCH HIT" };

juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using F = juce::AudioParameterFloat; using B = juce::AudioParameterBool; using C = juce::AudioParameterChoice; using I = juce::AudioParameterInt; using P = juce::ParameterID; using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l; const auto pc = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100)) + " %"; });
    l.add (std::make_unique<F> (P ("volume", 1), "Volume", R (-60, 6, 0.1f, 2.5f), 0.0f), std::make_unique<F> (P ("tune", 1), "Master Tune", R (-12, 12, 0.01f), 0.0f), std::make_unique<B> (P ("hd", 1), "HD Engine", true), std::make_unique<B> (P ("fxon", 1), "Effects On", true),
           std::make_unique<I> (P ("fx", 1), "Effect", 1, AsrProcessor::kMaxFx, 1), std::make_unique<F> (P ("tempo", 1), "Tempo", R (30, 260, 0.1f), 92.0f), std::make_unique<F> (P ("swing", 1), "Swing", R (0, 1, 0.01f), 0.18f, pc), std::make_unique<B> (P ("play", 1), "Play", false), std::make_unique<B> (P ("record", 1), "Record", false),
           std::make_unique<B> (P ("song", 1), "Song Mode", false), std::make_unique<B> (P ("click", 1), "Click", false), std::make_unique<B> (P ("sync", 1), "Follow Host", true), std::make_unique<I> (P ("sequence", 1), "Sequence", 1, kSequences, 1), std::make_unique<I> (P ("track", 1), "Selected Track", 1, 8, 1),
           std::make_unique<C> (P ("patch", 1), "Patch Select", juce::StringArray { "00", "*0", "0*", "**" }, 0));
    l.add (std::make_unique<C> (P ("quantize", 1), "Quantize", juce::StringArray { "OFF", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4" }, 3), std::make_unique<B> (P ("multi", 1), "MIDI Multi", false), std::make_unique<F> (P ("monitor", 1), "Input Monitor", R (0, 1, 0.01f), 0.0f, pc),
           std::make_unique<C> (P ("samplesource", 1), "Sample Source", juce::StringArray { "INPUT", "RESAMPLE" }, 0), std::make_unique<F> (P ("threshold", 1), "Sample Threshold", R (-60, 0, 0.5f), -36.0f),
           std::make_unique<F> (P ("slow", 1), "Slow Down", R (0, 0.9f, 0.01f), 0.0f, pc), std::make_unique<C> (P ("slowkeep", 1), "Slow Down Style", juce::StringArray { "TAPE", "KEEP PITCH" }, 0),
           std::make_unique<B> (P ("countin", 1), "Count In", true), std::make_unique<C> (P ("samplebars", 1), "Sample Length", juce::StringArray { "FREE", "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, 0));
    for (int i = 0; i < AsrProcessor::kFxKnobs; ++i) l.add (std::make_unique<F> (P ("fx" + String (i + 1), 1), "FX Parameter " + String (i + 1), R (0, 1), 0.5f));
    for (int t = 0; t < kTracks; ++t)
    {
        const auto id = [t] (const char* p) { return P (AsrProcessor::tid (p, t), 1); }; const auto nm = [t] (const char* p) { return "Track " + String (t + 1) + " " + p; };
        l.add (std::make_unique<F> (id ("vol"), nm ("Volume"), R (-60, 6, 0.1f, 2.5f), 0.0f), std::make_unique<F> (id ("pan"), nm ("Pan"), R (-1, 1, 0.01f), 0.0f), std::make_unique<B> (id ("mute"), nm ("Mute"), false), std::make_unique<F> (id ("cutoff"), nm ("Cutoff"), R (-127, 127, 0.5f), 0.0f), std::make_unique<F> (id ("reso"), nm ("Resonance"), R (0, 1, 0.01f), 0.0f, pc),
               std::make_unique<F> (id ("attack"), nm ("Attack"), R (-60, 60, 0.5f), 0.0f), std::make_unique<F> (id ("decay"), nm ("Decay"), R (-60, 60, 0.5f), 0.0f), std::make_unique<F> (id ("sustain"), nm ("Sustain"), R (-127, 127, 1), 0.0f), std::make_unique<F> (id ("release"), nm ("Release"), R (-60, 60, 0.5f), 0.0f), std::make_unique<F> (id ("lfo"), nm ("LFO Depth"), R (0, 1, 0.01f), 0.0f, pc),
               std::make_unique<C> (id ("bus"), nm ("Effect Bus"), juce::StringArray { "DRY", "BUS1", "BUS2", "BUS3" }, 1), std::make_unique<F> (id ("tune"), nm ("Tune"), R (-24, 24, 0.01f), 0.0f), std::make_unique<F> (id ("drive"), nm ("Drive"), R (0, 1, 0.01f), 0.0f, pc),
               std::make_unique<F> (id ("slow"), nm ("Slow Down"), R (0, 0.9f, 0.01f), 0.0f, pc), std::make_unique<B> (id ("solo"), nm ("Solo"), false));
    }
    return l;
}
float gainOf (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
}

juce::AudioProcessor::BusesProperties AsrProcessor::buses()
{
    auto b = BusesProperties().withInput ("Sample In", juce::AudioChannelSet::stereo(), true).withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (int t = 0; t < kTracks; ++t) b = b.withOutput ("Track " + String (t + 1), juce::AudioChannelSet::stereo(), false);
    return b;
}
AsrProcessor::AsrProcessor() : AudioProcessor (buses()), apvts (*this, nullptr, "ASR10STUDIO", layout())
{
    for (auto* id : kGlobal) pv.push_back (apvts.getRawParameterValue (id));
    for (int t = 0; t < kTracks; ++t) for (size_t k = 0; k < 15; ++k) tv[(size_t) t][k] = apvts.getRawParameterValue (tid (kTrack[k], t));
    for (int i = 0; i < kFxKnobs; ++i) fv[(size_t) i] = apvts.getRawParameterValue ("fx" + String (i + 1));
    midi.reserve (4096); seqs = std::make_shared<SeqBank> (factorySequences()); dirtyBank = true;
    for (auto& r : ranges) for (auto& x : r) x = { 0, 127 };
    findRom(); selectEffect (0, 0); apvts.addParameterListener ("fx", this);
    starter = std::thread ([this] { warmFactory ({ std::begin (kStart), std::end (kStart) }); started = true; });
    startTimerHz (40);
}
AsrProcessor::~AsrProcessor() { stopTimer(); if (starter.joinable()) starter.join(); }

void AsrProcessor::finishLoading()
{
    if (starter.joinable()) starter.join();
    if (! installed) { installed = true; for (int t = 0; t < kTracks; ++t) if (inst[(size_t) t] == nullptr) load (t, factoryInstrument (kStart[t]), false); }
}
void AsrProcessor::set (const String& id, float v) { if (auto* p = apvts.getParameter (id)) { const float n = p->convertTo0to1 (v); if (std::abs (n - p->getValue()) > 1e-7f) { p->beginChangeGesture(); p->setValueNotifyingHost (n); p->endChangeGesture(); } } }

bool AsrProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    for (auto& b : l.inputBuses) if (! b.isDisabled() && b.size() > 2) return false;
    return true;
}
void AsrProcessor::prepareToPlay (double r, int n) { const juce::ScopedLock l (stateLock); engine.prepare (r, n); }

void AsrProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& mb)
{
    juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); if (n == 0) return;
    midi.clear(); for (const auto m : mb) if (m.numBytes >= 2 && m.numBytes <= 3 && midi.size() < 4000) midi.push_back ({ juce::jlimit (0, n - 1, m.samplePosition), m.data[0], m.data[1], (uint8_t) (m.numBytes > 2 ? m.data[2] : 0) });
    for (auto& m : midi) if ((m.a & 0xf0) == 0x90 && m.c == 0) m.a = (uint8_t) (0x80 | (m.a & 15));
    const auto g = [&] (int i) { return pv[(size_t) i]->load (std::memory_order_relaxed); };
    Params p; p.volume = gainOf (g (gVol)); p.tune = g (gTune); p.hd = g (gHd) > 0.5f; p.fxOn = g (gFxOn) > 0.5f; p.fx = (int) g (gFx) - 1;
    const auto& rg = ranges[(size_t) juce::jlimit (0, kMaxFx - 1, p.fx)]; for (size_t i = 0; i < kFxKnobs; ++i) p.fxValue[i] = juce::roundToInt (rg[i][0] + fv[i]->load (std::memory_order_relaxed) * (float) (rg[i][1] - rg[i][0]));
    p.tempo = g (gTempo); p.swing = g (gSwing); p.play = g (gPlay) > 0.5f; p.record = g (gRec) > 0.5f; p.songMode = g (gSong) > 0.5f; p.click = g (gClick) > 0.5f; p.hostSync = false;
    if (g (gSync) > 0.5f) if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) if (const auto bpm = pos->getBpm()) { p.hostSync = wrapperType != wrapperType_Standalone; p.hostBpm = juce::jlimit (20.0, 999.0, *bpm); p.hostPlaying = pos->getIsPlaying() && pos->getPpqPosition().hasValue(); p.hostPpq = pos->getPpqPosition().orFallback (0.0); }
    p.sequence = (int) g (gSeq) - 1; p.selected = (int) g (gTrack) - 1; p.patch = (int) g (gPatch); p.quantise = kQuant[juce::jlimit (0, 6, (int) g (gQuant))]; p.multi = g (gMulti) > 0.5f; p.monitor = g (gMon); p.sampleSource = (int) g (gSrc); p.threshold = juce::Decibels::decibelsToGain (g (gThr));
    p.slow = g (gSlow); p.slowKeep = g (gKeep) > 0.5f; p.countIn = g (gCount_) > 0.5f; { static const int bars[] { 0, 1, 2, 4, 8 }; p.sampleBars = bars[juce::jlimit (0, 4, (int) g (gBars))]; } p.stepRecord = stepping;
    for (size_t t = 0; t < kTracks; ++t)
    {
        const auto v = [&] (size_t k) { return tv[t][k]->load (std::memory_order_relaxed); }; auto& q = p.track[t];
        q.gain = gainOf (v (0)); q.pan = v (1); q.mute = v (2) > 0.5f; q.cutoff = v (3); q.reso = v (4); q.attack = v (5); q.decay = v (6); q.sustain = v (7); q.release = v (8); q.lfo = v (9); q.bus = (int) v (10); q.tune = v (11); q.drive = v (12); q.slow = v (13); q.solo = v (14) > 0.5f;
    }
    // the engine reads the input while it writes the output, and the two share the host's buffer
    const float* in[2] { nullptr, nullptr }; const bool hasIn = getBusCount (true) > 0 && getBus (true, 0)->isEnabled() && getBus (true, 0)->getNumberOfChannels() > 0;
    float* o[2] { nullptr, nullptr }; float* aux[16] {}; { auto m = getBusBuffer (b, false, 0); o[0] = m.getWritePointer (0); o[1] = m.getWritePointer (1); }
    for (int t = 0; t < kTracks; ++t) if (auto* bus = getBus (false, t + 1); bus != nullptr && bus->isEnabled()) { auto a = getBusBuffer (b, false, t + 1); if (a.getNumChannels() > 1) { aux[t * 2] = a.getWritePointer (0); aux[t * 2 + 1] = a.getWritePointer (1); } }
    if (hasIn) { auto i = getBusBuffer (b, true, 0); in[0] = i.getReadPointer (0); in[1] = i.getReadPointer (i.getNumChannels() > 1 ? 1 : 0); }
    engine.process (hasIn ? in : nullptr, o[0], o[1], aux, n, midi.data(), (int) midi.size(), p);
    mb.clear();
}

void AsrProcessor::timerCallback()
{
    if (started && ! installed) finishLoading();
    for (int t = 0; t < kTracks; ++t) if (dirty[(size_t) t]) send (t);
    if (dirtyBank) sendBank();
    if (const int f = fxWanted.exchange (-1); f >= 0 && ! restoring) selectEffect (f, 0);
    Engine::Recorded r; std::vector<Engine::Recorded> got; bool steps = false;
    while (engine.popRecorded (r))
    {
        if (r.seq >= 0) got.push_back (r);
        else if (r.seq == -1 && stepping)       // a key at the step; the chord moves on when it is let go
        {
            const int si = (int) raw ("sequence") - 1, at = stepAt, len = stepSize; const auto e0 = r.e;
            editBank ([&] (SeqBank& b) { auto& q = b.seq[(size_t) si]; std::erase_if (q.events, [&] (auto& e) { return e.track == e0.track && e.note == e0.note && e.tick == at; }); SeqEvent e = e0; e.tick = at % q.length(); e.length = std::max (3, len - 2); q.events.push_back (e); q.sort(); return true; }, "step"); steps = true;
        }
        else if (r.seq == -2 && stepping) { stepAt = (stepAt + stepSize) % seqs->seq[(size_t) raw ("sequence") - 1].length(); steps = true; }
    }
    if (steps) ++revision;
    if (! got.empty()) editBank ([&] (SeqBank& b) { for (auto& x : got) { auto& q = b.seq[(size_t) x.seq]; std::erase_if (q.events, [&] (auto& e) { return e.track == x.e.track && e.note == x.e.note && e.tick == x.e.tick; }); q.events.push_back (x.e); q.sort(); } return true; }, "record");
    if (engine.sampleState == Engine::sDone) takeSample();
}
void AsrProcessor::parameterChanged (const String& id, float v) { if (id == "fx" && ! restoring) fxWanted = (int) v - 1; }
void AsrProcessor::send (int t) { dirty[(size_t) t] = ! engine.setInstrument (t, inst[(size_t) t]); }
void AsrProcessor::sendBank() { dirtyBank = ! engine.setBank (seqs); }

void AsrProcessor::remember (const char* key)
{
    if (hold == 2) return; if (hold == 1) { hold = 2; key = nullptr; }
    const auto now = juce::Time::getMillisecondCounter(); const bool merge = key != nullptr && ! undos.empty() && undos.back().key == key && now - undoTime < 900; undoTime = now; if (merge) return;
    redos.clear(); undos.push_back ({ inst, seqs, key != nullptr ? key : "" }); if (undos.size() > 60) undos.erase (undos.begin());
}
void AsrProcessor::goTo (std::vector<Undo>& from, std::vector<Undo>& to, const char* what)
{
    if (from.empty()) { say (String ("NOTHING TO ") + what); return; }
    const auto u = from.back(); from.pop_back(); to.push_back ({ inst, seqs, {} });
    for (int t = 0; t < kTracks; ++t) if (inst[(size_t) t] != u.inst[(size_t) t]) { inst[(size_t) t] = u.inst[(size_t) t]; selectWave (t, wsSel[(size_t) t]); send (t); }
    if (seqs != u.seqs) { seqs = u.seqs; sendBank(); } undoTime = 0; ++revision; say (what);
}
void AsrProcessor::undo() { goTo (undos, redos, "UNDO"); }
void AsrProcessor::redo() { goTo (redos, undos, "REDO"); }
void AsrProcessor::quietBank (const std::function<void (SeqBank&)>& f) { auto c = std::make_shared<SeqBank> (*seqs); f (*c); seqs = c; sendBank(); ++revision; }

// ---- commands ----
const WaveSample* AsrProcessor::wave() const { const int t = track() - 1, w = waveIndex (t); const auto& i = inst[(size_t) t]; return i != nullptr && w < (int) i->ws.size() ? &i->ws[(size_t) w] : nullptr; }
bool AsrProcessor::command (Edit e, double amount, const String& name)
{
    const int t = track() - 1, w = waveIndex (t); bool ok = false;
    edit (t, [&] (Instrument& i)
    {
        if (w >= (int) i.ws.size()) return false; auto& z = i.ws[(size_t) w]; const auto old = z.wave; if (! applyEdit (z, e, amount)) return false;
        // slices share one wave: what changes the sound but not the length changes it for all of them, as in the machine's memory
        if (z.wave != old && z.wave->pcm.size() == old->pcm.size() && z.wave->rate == old->rate && e != Edit::timeStretch && e != Edit::pitchShift) for (auto& o : i.ws) if (o.wave == old) o.wave = z.wave;
        return ok = true;
    });
    say (ok ? name + " DONE" : name + ": NOTHING TO DO"); return ok;
}
bool AsrProcessor::chopTo (int target, const std::vector<int>& at)
{
    const auto* w = wave(); if (w == nullptr) return false; const auto now = instrument (track() - 1); auto k = chop (*w, now->kit && now->ws.size() > 1 ? now->name : now->name + " CHOP", at); if (k == nullptr) { say ("NOTHING TO CHOP"); return false; }
    k->uid = nextUid(); const int n = (int) k->ws.size(); load (target, k); set ("track", (float) target + 1); say (String (n) + " SLICES ON TRACK " + String (target + 1)); return true;
}
bool AsrProcessor::chopToSequence (int bars, SliceOrder o, int grid)
{
    const int t = track() - 1, si = (int) raw ("sequence") - 1; const auto i = instrument (t); if (i == nullptr) return false; static uint32_t seed = 77; seed = seed * 69069u + (uint32_t) juce::Time::getMillisecondCounter();
    editBank ([&] (SeqBank& b) { return slicesToSequence (*i, b.seq[(size_t) si], t, bars, o, grid, seed); }); say ("SLICES IN SEQUENCE " + String (si + 1)); return true;
}
void AsrProcessor::selectWave (int t, int i) { const auto n = inst[(size_t) t] != nullptr ? (int) inst[(size_t) t]->ws.size() : 0; wsSel[(size_t) t] = juce::jlimit (0, std::max (0, n - 1), i); ++revision; }
void AsrProcessor::load (int t, InstPtr i, bool undoable) { if (i == nullptr) return; if (undoable) remember (nullptr); inst[(size_t) t] = std::move (i); wsSel[(size_t) t] = 0; send (t); ++revision; }
void AsrProcessor::loadFactory (int t, const String& n) { if (auto i = factoryInstrument (n.toStdString())) { load (t, i); say ("LOADED " + n); } }
void AsrProcessor::step (int d)
{
    const auto& n = factoryNames(); const auto cur = instrument (track() - 1); int at = -1; for (int i = 0; i < (int) n.size(); ++i) if (cur != nullptr && (cur->source == n[(size_t) i])) at = i;
    loadFactory (track() - 1, n[(size_t) ((at + d + (int) n.size() + (at < 0 && d < 0 ? 1 : 0)) % (int) n.size())]);
}
void AsrProcessor::edit (int t, const std::function<bool (Instrument&)>& f, const char* key)
{
    if (inst[(size_t) t] == nullptr) return; auto c = std::make_shared<Instrument> (*inst[(size_t) t]); if (! f (*c)) return;
    remember (key); inst[(size_t) t] = c; send (t); ++revision;
}
void AsrProcessor::editBank (const std::function<bool (SeqBank&)>& f, const char* key) { auto c = std::make_shared<SeqBank> (*seqs); if (! f (*c)) return; remember (key); seqs = c; sendBank(); ++revision; }

void AsrProcessor::playButton()          // the one button
{
    if (engine.running || raw ("play") > 0.5f)
    {
        const bool byHost = raw ("play") < 0.5f; set ("play", 0); set ("record", 0); if (byHost) { set ("sync", 0); say ("STOPPED - HOST SYNC OFF"); } else if (raw ("sync") > 0.5f && engine.running) say ("STOPPED"); else say ("STOPPED");
    }
    else { set ("play", 1); say ("PLAYING " + String (seqs->seq[(size_t) raw ("sequence") - 1].name)); }
}
void AsrProcessor::recordButton()
{
    if (raw ("record") > 0.5f) { set ("record", 0); say ("RECORDING OFF - STILL PLAYING"); return; }
    set ("record", 1); if (! engine.running) set ("play", 1); say ("RECORDING - PLAY THE KEYS");
}
void AsrProcessor::sampleButton()
{
    if (sampling()) { const bool armed = engine.sampleState == Engine::sArmed; engine.stopSample(); if (armed) say ("SAMPLING CANCELLED"); return; }
    engine.armSample(); say (raw ("samplesource") < 0.5f ? "WAITING FOR INPUT..." : "RESAMPLING - PLAY SOMETHING");
}
void AsrProcessor::takeSample()
{
    const int n = engine.recLen; auto w = std::make_shared<Wave>(); w->rate = engine.hostRate(); w->pcm.resize ((size_t) n); w->right.resize ((size_t) n);
    for (int c = 0; c < 2; ++c) { const auto& b = engine.sampleBuffer (c); auto& p = c == 0 ? w->pcm : w->right; for (size_t i = 0; i < p.size(); ++i) p[i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, b[i]) * 32767.0f); }
    engine.sampleState = Engine::sIdle; if (n < 64) { say ("NOTHING SAMPLED"); return; }
    if (w->right == w->pcm || *std::max_element (w->right.begin(), w->right.end()) == 0) w->right.clear(); findHits (*w);
    static int count = 0; const auto name = "SAMPLE " + String (++count).paddedLeft ('0', 2); const auto length = String (n / engine.hostRate(), 2) + " SEC"; const int t = track() - 1;
    if (addSampleToKit && instrument (t) != nullptr && instrument (t)->kit)
    {
        int key = -1; edit (t, [&] (Instrument& i) { int k = 35; for (auto& z : i.ws) k = std::max (k, z.keyHi); if (k >= 127) return false; key = k + 1; WaveSample z; z.name = name.toStdString(); z.wave = w; z.end = z.loopEnd = n; z.root = z.keyLo = z.keyHi = key; z.env[2].time = { 0, 0, 0, 0, 20 }; i.ws.push_back (z); for (size_t r = 0; r < 8; ++r) if (i.rowNames[r].empty()) { i.rowNotes[r] = key; i.rowNames[r] = z.name; break; } return true; });
        if (key >= 0) { selectWave (t, (int) instrument (t)->ws.size() - 1); say (name + "  " + length + " ON KEY " + juce::MidiMessage::getMidiNoteName (key, true, true, 4)); return; }
    }
    auto i = instrumentFromWave (name.toStdString(), w); if (addSampleToKit) { i->kit = true; i->ws[0].root = i->ws[0].keyLo = i->ws[0].keyHi = 36; i->rowNotes[0] = 36; i->rowNames[0] = name.toStdString(); } load (t, i); say (name + "  " + length + " ON TRACK " + String (t + 1));
}

// ---- effects ----
String AsrProcessor::effectName (int f) const { return rom != nullptr ? (f >= 0 && f < (int) rom->programs.size() ? String (rom->programs[(size_t) f].name) : String()) : f < PlainFx::kCount ? String (PlainFx::name (f)) : String(); }
juce::StringArray AsrProcessor::variationNames (int f) const { juce::StringArray a; if (rom != nullptr && f >= 0 && f < (int) rom->programs.size()) for (auto& v : rom->programs[(size_t) f].variationNames) a.add (String (v)); return a; }
std::vector<AsrProcessor::FxInfo> AsrProcessor::effectParams (int f) const
{
    std::vector<FxInfo> v; if (rom != nullptr) { if (f >= 0 && f < (int) rom->programs.size()) for (auto& p : rom->programs[(size_t) f].params) v.push_back ({ String (p.name), p.lo, p.hi }); }
    else for (int i = 0; i < PlainFx::kParams; ++i) v.push_back ({ PlainFx::param (i), 0, 127 });
    if (v.size() > kFxKnobs) v.resize (kFxKnobs); return v;
}
void AsrProcessor::selectEffect (int f, int var)
{
    f = juce::jlimit (0, engine.effectCount() - 1, f); variation = var; const auto info = effectParams (f);
    { const juce::ScopedValueSetter<bool> s (restoring, true); set ("fx", (float) f + 1); }
    for (size_t i = 0; i < info.size(); ++i)
    {
        int v = 64; if (rom != nullptr) { const auto& vs = rom->programs[(size_t) f].variations; v = vs[(size_t) juce::jlimit (0, (int) vs.size() - 1, var)][i]; } else { static const int d[] { 40, 70, 0, 62, 50, 40 }; v = d[i % 6]; }
        set ("fx" + String ((int) i + 1), info[i].hi > info[i].lo ? (float) (v - info[i].lo) / (float) (info[i].hi - info[i].lo) : 0.0f);
    }
    fxWanted = -1; ++revision;
}
File AsrProcessor::romFolder() { return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("NutsoSix/ASR10Studio/effects"); }
File AsrProcessor::userFolder() { return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("ASR-10 STUDIO"); }
void AsrProcessor::applyRom (std::shared_ptr<const EffectRom> r)
{
    suspendProcessing (true); { const juce::ScopedLock l (getCallbackLock()); rom = r; engine.setEffects (r); for (size_t f = 0; f < r->programs.size() && f < kMaxFx; ++f) for (size_t i = 0; i < r->programs[f].params.size() && i < kFxKnobs; ++i) ranges[f][i] = { r->programs[f].params[i].lo, r->programs[f].params[i].hi }; } suspendProcessing (false);
}
bool AsrProcessor::loadRom (const File& f, String& error)       // the effects on an ASR-10 disk: added to the ones already here
{
    auto r = std::make_shared<EffectRom>(); if (rom != nullptr) *r = *rom; int found = 0; const bool own = f == romFolder();
    const auto add = [&] (const std::vector<uint8_t>& v)
    {
        EffectRom one; if (! one.addFile (v) || (int) r->programs.size() >= kMaxFx) return; const auto name = one.programs[0].name; ++found;
        for (auto& p : r->programs) if (p.name == name) return;
        r->programs.push_back (one.programs[0]); if (! own) { romFolder().createDirectory(); romFolder().getChildFile (File::createLegalFileName (String (name)) + ".asrfx").replaceWithData (v.data(), v.size()); }
    };
    if (own) { auto a = f.findChildFiles (File::findFiles, false, "*.asrfx"); a.sort(); for (auto& e : a) if (e.getSize() < 65536) { juce::MemoryBlock m; e.loadFileAsData (m); add ({ (const uint8_t*) m.getData(), (const uint8_t*) m.getData() + m.getSize() }); } }
    else for (auto& v : diskFiles (f)) add (v);
    if (found == 0) { error = "No ASR-10 effects on " + f.getFileName() + "."; return false; }
    romWhere = f.getFullPathName(); applyRom (r); ++revision; return true;
}
void AsrProcessor::findRom()
{
    static std::mutex m; static std::weak_ptr<const EffectRom> shared; static String where; const std::lock_guard l (m);
    if (auto s = shared.lock()) { romWhere = where; applyRom (s); return; }
    String e; bool ok = romFolder().isDirectory() && loadRom (romFolder(), e);
    if (! ok) for (auto& z : File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads").findChildFiles (File::findFiles, false, "asr*.zip;asr*.img")) if (loadRom (z, e)) { ok = true; break; }
    if (ok) { shared = rom; where = romWhere; }
}

// ---- files ----
bool AsrProcessor::openDisk (const File& f, String& error) { auto i = disk::open (f, error); if (i == nullptr) return false; image = std::move (i); diskName = image->label.trim().isNotEmpty() ? image->label.trim() : f.getFileNameWithoutExtension(); diskList = diskItems (*image); ++revision; say ("DISK: " + diskName + "  " + String ((int) diskList.size()) + " FILES"); return true; }
bool AsrProcessor::loadDiskItem (int k, String& error) { if (image == nullptr || k < 0 || k >= (int) diskList.size()) return false; auto i = importDisk (*image, diskList[(size_t) k], error); if (i == nullptr) return false; load (track() - 1, i); say ("LOADED " + String (i->name)); return true; }
bool AsrProcessor::importFiles (const juce::StringArray& paths, String& error)
{
    juce::Array<File> audio; for (auto& p : paths) { const File f (p); if (f.isDirectory()) { auto k = f.findChildFiles (File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"); k.sort(); audio.addArray (k); } else audio.add (f); }
    if (audio.isEmpty()) { error = "No audio files there."; return false; }
    std::shared_ptr<Instrument> i;
    if (audio.size() > 1) i = importKit (audio, error);
    else if (audio[0].hasFileExtension ("a10")) { juce::MemoryBlock m; audio[0].loadFileAsData (m); i = loadInstrument (m.getData(), m.getSize()); if (i == nullptr) error = audio[0].getFileName() + " is damaged or not an ASR-10 STUDIO instrument."; }
    else if (audio[0].hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) i = importAudio (audio[0], error);
    else if (audio[0].hasFileExtension ("mid;midi"))
    {
        const int si = (int) raw ("sequence") - 1; bool ok = false; editBank ([&] (SeqBank& b) { return ok = loadMidi (audio[0], b.seq[(size_t) si], -1, error); }); if (ok) say ("MIDI FILE IN SEQUENCE " + String (si + 1)); return ok;
    }
    else
    {
        String none; const bool fx = loadRom (audio[0], none); if (audio[0].hasFileExtension ("zip")) { if (! fx) error = none; else say ("EFFECTS LOADED"); return fx; }
        const bool ok = openDisk (audio[0], error); if (fx) { say ("EFFECTS LOADED"); error.clear(); } return ok || fx;
    }
    if (i == nullptr) return false; load (track() - 1, i); say ("LOADED " + String (i->name)); return true;
}
bool AsrProcessor::saveUser (String& error)
{
    const auto i = instrument (track() - 1); if (i == nullptr) return false; const auto f = userFolder().getChildFile (File::createLegalFileName (String (i->name)) + ".a10").getNonexistentSibling(); const auto m = saveInstrument (*i);
    if (! userFolder().createDirectory() || ! f.replaceWithData (m.getData(), m.getSize())) { error = "Could not write " + f.getFullPathName(); return false; } ++revision; say ("SAVED " + f.getFileNameWithoutExtension()); return true;
}
void AsrProcessor::newInstrument() { load (track() - 1, factoryInstrument ("SQUARE ONE INIT")); say ("NEW INSTRUMENT"); }

// ---- session ----
void AsrProcessor::getStateInformation (juce::MemoryBlock& mb)
{
    finishLoading(); juce::MemoryOutputStream o (mb, false); o.write ("A10P", 4); o.writeInt (1);
    auto st = apvts.copyState(); st.setProperty ("editorW", editorW, nullptr); st.setProperty ("variation", variation, nullptr); st.setProperty ("page", page, nullptr); st.setProperty ("rom", rom != nullptr, nullptr); juce::MemoryBlock x; { juce::MemoryOutputStream s (x, false); st.writeToStream (s); }
    const auto blob = [&] (const juce::MemoryBlock& b) { o.writeInt ((int) b.getSize()); o.write (b.getData(), b.getSize()); }; blob (x); blob (saveBank (*seqs));
    for (auto& i : inst) { if (i == nullptr) o.writeInt (0); else if (! i->source.empty() && factoryInstrument (i->source) == i) { o.writeInt (-1); o.writeString (String (i->source)); } else blob (saveInstrument (*i)); }
}
void AsrProcessor::setStateInformation (const void* d, int size)
{
    juce::MemoryInputStream s (d, (size_t) std::max (0, size), false); char m[4] {}; if (s.read (m, 4) != 4 || std::memcmp (m, "A10P", 4) != 0 || s.readInt() != 1) return;
    if (starter.joinable()) starter.join(); installed = true;
    const auto blob = [&] (int n) { juce::MemoryBlock b; if (n > 0 && n <= s.getNumBytesRemaining()) s.readIntoMemoryBlock (b, n); return b; };
    const auto x = blob (s.readInt()), q = blob (s.readInt());
    if (auto st = juce::ValueTree::readFromData (x.getData(), x.getSize()); st.isValid() && st.hasType (apvts.state.getType()))
    {
        const juce::ScopedValueSetter<bool> r (restoring, true); variation = st.getProperty ("variation", 0); editorW = juce::jlimit (640, 2560, (int) st.getProperty ("editorW", 1280)); page = juce::jlimit (0, 7, (int) st.getProperty ("page", 1)); const bool hadRom = st.getProperty ("rom", false);
        apvts.replaceState (st); set ("play", 0); set ("record", 0); fxWanted = -1;
        if (hadRom != (rom != nullptr)) selectEffect ((int) raw ("fx") - 1, 0);       // saved with other effects than this machine has
    }
    if (auto b = loadBank (q.getData(), q.getSize())) { seqs = b; sendBank(); }
    std::array<InstPtr, kTracks> in; std::vector<std::string> names; std::array<std::string, kTracks> src;
    for (size_t t = 0; t < kTracks && ! s.isExhausted(); ++t) { const int n = s.readInt(); if (n == -1) { src[t] = s.readString().toStdString(); names.push_back (src[t]); } else if (n > 0) { const auto b = blob (n); in[t] = loadInstrument (b.getData(), b.getSize()); } }
    warmFactory (names); for (size_t t = 0; t < kTracks; ++t) { if (! src[t].empty()) in[t] = factoryInstrument (src[t]); if (in[t] == nullptr) in[t] = factoryInstrument (kStart[t]); load ((int) t, in[t], false); }
    undos.clear(); redos.clear(); ++revision;
}
juce::AudioProcessorEditor* AsrProcessor::createEditor() { return new AsrEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AsrProcessor(); }
