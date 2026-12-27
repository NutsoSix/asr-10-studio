#include "Desk.h"
using namespace juce;
namespace
{
const Colour kInk (0xff101114), kPanel (0xff1e2025), kPanel2 (0xff282b31), kEdge (0xff3a3d45), kText (0xffe8e2d2), kSoft (0xff9a978e), kBrass (0xffd9b45a), kGreen (0xff86ff3a), kDim (0xff3f8a22), kFaint (0xff1d4313), kGlass (0xff050c05), kAmber (0xffffb03a), kRed (0xffff5a48), kTeal (0xff4fd2c0);
const int kGrids[] { 96, 48, 32, 24, 16, 12, 6, 1 }; const char* const kGridNames[] { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "OFF" };
const char* const kOrders[] { "AS IT WAS", "STRAIGHT", "BACKWARDS", "SHUFFLED" };
String noteName (int n) { return edittable::noteName (n); }
}
Desk::Desk (AsrEditor& ed) : e (ed), p (ed.proc), a (*ed.fonts) { setWantsKeyboardFocus (false); }
Colour Desk::trackColour (int t) const { static const uint32 c[] { 0xff86ff3a, 0xffffb03a, 0xff4fd2c0, 0xffff7a5a, 0xffb48cff, 0xfff0e060, 0xff6ab4ff, 0xffff8ac8 }; return Colour (c[t & 7]); }

// ================================================================ pieces
void Desk::text (G& g, const S& s, R r, float size, Colour c, Justification j, int w) { g.setFont (a.f (size, w)); g.setColour (c); g.drawText (s, r, j, true); }
void Desk::box (G& g, R r, const S& title) { g.setGradientFill (ColourGradient (Colour (0xe0232529), 0, r.getY(), Colour (0xe0141518), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 5); g.setColour (Colour (0xff8a6d3a).withAlpha (0.75f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1); if (title.isNotEmpty()) text (g, title, r.withHeight (22).withTrimmedLeft (10), 13, kBrass, Justification::centredLeft, 2); }
Desk::R Desk::screen (G& g, R r) { g.setColour (kGlass); g.fillRoundedRectangle (r, 4); g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 4, 1); return r.reduced (4); }
void Desk::button (G& g, const S& s, R r, bool on, std::function<void()> f, Colour c, const S& name)
{
    // a small metal cap: light from above, a dark gap around it
    const Colour m = on ? c : Colour (0xff4a4d55); g.setColour (Colour (0xff08090a)); g.fillRoundedRectangle (r.expanded (0.8f), 4.4f); g.setGradientFill (ColourGradient (m.brighter (on ? 0.25f : 0.22f), 0, r.getY(), m.darker (on ? 0.25f : 0.55f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 3.6f);
    g.setColour (Colours::white.withAlpha (on ? 0.45f : 0.22f)); g.fillRect (r.getX() + 3, r.getY() + 0.6f, r.getWidth() - 6, 0.9f); text (g, s, r.reduced (2, 0), jmin (13.0f, r.getHeight() * 0.68f), on ? Colour (0xff17140c) : kText, Justification::centred); zones.push_back ({ r, name.isEmpty() ? s : name, std::move (f), {}, {}, {}, {} });
}
void Desk::slider (G& g, R r, const S& label, float v, const S& value, std::function<void (float)> set, float reset)
{
    v = jlimit (0.0f, 1.0f, v); const R bar = r.withTrimmedTop (r.getHeight() - 9).reduced (0, 1.5f); text (g, label, r.withTrimmedBottom (9), 12, kSoft); text (g, value, r.withTrimmedBottom (9), 12, kText, Justification::centredRight);
    g.setColour (kInk); g.fillRoundedRectangle (bar, 3); g.setColour (kBrass.withAlpha (0.85f)); g.fillRoundedRectangle (bar.withWidth (jmax (3.0f, bar.getWidth() * v)), 3);
    Zone z; z.r = r; z.down = [this, v] (const M&) { startV = v; }; z.drag = [this, w = r.getWidth(), set] (const M& m) { set (jlimit (0.0f, 1.0f, startV + (float) m.getDistanceFromDragStartX() / w * (m.mods.isShiftDown() ? 0.15f : 1.0f))); }; z.wheel = [v, set] (float d, const M&) { set (jlimit (0.0f, 1.0f, v + d * 0.08f)); }; z.twice = [set, reset] (const M&) { set (reset); }; zones.push_back (std::move (z));
}
void Desk::knobParam (G& g, R r, const S& label, const S& id) { if (auto* q = p.apvts.getParameter (id)) slider (g, r, label, q->getValue(), q->getCurrentValueAsText().substring (0, 9), [this, id] (float v) { if (auto* x = p.apvts.getParameter (id)) p.set (id, x->convertFrom0to1 (v)); }, q->getDefaultValue()); }
void Desk::number (G& g, R r, const S& label, const S& value, std::function<void (int)> move, std::function<void()> twice, float perStep)
{
    g.setColour (kInk); g.fillRoundedRectangle (r, 4); g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 4, 1); if (label.isNotEmpty()) text (g, label, r.reduced (7, 0), 12, kSoft); text (g, value, r.reduced (7, 0), 13, kGreen, label.isEmpty() ? Justification::centred : Justification::centredRight);
    Zone z; z.r = r; z.name = label; z.down = [this] (const M&) { startI = 0; }; z.drag = [this, move, perStep] (const M& m) { const int n = (int) ((float) (m.getDistanceFromDragStartX() - m.getDistanceFromDragStartY()) / perStep); if (n != startI) { move (n - startI); startI = n; } }; z.wheel = [move] (float d, const M&) { move (d > 0 ? 1 : -1); }; if (twice) z.twice = [twice] (const M&) { twice(); }; zones.push_back (std::move (z));
}
void Desk::menu (const StringArray& items, std::function<void (int)> f) { PopupMenu m; for (int i = 0; i < items.size(); ++i) m.addItem (i + 1, items[i]); m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [sp = SafePointer<Desk> (this), f] (int r) { if (sp != nullptr && r > 0) { f (r - 1); sp->repaint(); } }); }
void Desk::strike (int t, int n, int v) { letGo(); heldTrack = t; heldNote = n; p.engine.uiNote (t, n, v); }
void Desk::letGo() { if (heldNote >= 0) p.engine.uiNote (heldTrack, heldNote, 0); heldNote = -1; }

// ================================================================ mouse
Desk::M Desk::local (const M& m) const { return { m.source, m.position - origin, m.mods, m.pressure, m.orientation, m.rotation, m.tiltX, m.tiltY, m.eventComponent, m.originalComponent, m.eventTime, m.mouseDownPosition - origin, m.mouseDownTime, m.getNumberOfClicks(), m.mouseWasDraggedSinceMouseDown() }; }
void Desk::mouseDown (const M& e0) { const M m = local (e0); holding = false; for (int i = (int) zones.size(); --i >= 0;) if (zones[(size_t) i].r.contains (m.position)) { hold = zones[(size_t) i]; holding = true; p.gesture (true); if (hold.click) hold.click(); else if (hold.down) hold.down (m); break; } repaint(); }
void Desk::mouseDrag (const M& e0) { if (holding && hold.drag) { hold.drag (local (e0)); repaint(); } }
void Desk::mouseUp (const M&) { marquee = false; if (holding && hold.up) hold.up(); holding = false; p.gesture (false); grabbed = -1; letGo(); repaint(); }
void Desk::mouseDoubleClick (const M& e0) { const M m = local (e0); for (size_t i = zones.size(); i-- > 0;) if (zones[i].r.contains (m.position)) { if (zones[i].twice) { const auto f = zones[i].twice; f (m); } break; } repaint(); }
void Desk::mouseWheelMove (const M& e0, const MouseWheelDetails& w) { const M m = local (e0); const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY; for (size_t i = zones.size(); i-- > 0;) if (zones[i].r.contains (m.position) && zones[i].wheel) { const auto f = zones[i].wheel; f (w.isReversed ? -d : d, m); break; } repaint(); }
bool Desk::press (const S& n) { for (auto& z : zones) if (z.click && z.name == n) { const auto f = z.click; f(); repaint(); return true; } return false; }
void Desk::tick()
{
    ++frames; const bool changed = seenRevision != p.revision || seenMessage != p.messageAt; seenRevision = p.revision; seenMessage = p.messageAt;
    if (changed || p.sampling() || (p.engine.running && frames % 2 == 0) || (p.engine.voicesNow > 0 && frames % 2 == 0) || frames % 8 == 0) repaint();
}

// ================================================================ the fixed parts
void Desk::shifted (G& g, float dx, float dy, const std::function<void()>& f) { const size_t n = zones.size(); { Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::translation (dx, dy)); f(); } for (size_t i = n; i < zones.size(); ++i) zones[i].r.translate (dx, dy); }
void Desk::backdrop (G& g)
{
    // the picture is scaled once for the size of the window, then copied
    const float f = g.getInternalContext().getPhysicalPixelScaleFactor(); const int w = jmax (64, roundToInt (kW * f)), h = jmax (36, roundToInt (kH * f)), which = p.page == AsrEditor::home ? 0 : 1;
    if (back.getWidth() != w || back.getHeight() != h || backPage != which) { Image src = which == 0 ? a.face : a.page; while (src.getWidth() > w * 2) src = src.rescaled (src.getWidth() / 2, src.getHeight() / 2, Graphics::highResamplingQuality); back = w == src.getWidth() && h == src.getHeight() ? src : src.rescaled (w, h, Graphics::highResamplingQuality); backPage = which; } phys = (float) w / kW;
    Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::scale (1.0f / phys)); g.setImageResamplingQuality (Graphics::lowResamplingQuality); g.drawImageAt (back, 0, 0);
}
void Desk::paint (G& g)
{
    zones.clear(); backdrop (g); const bool front = p.page == AsrEditor::home; origin = front ? Point<float>() : Point<float> (32, 30);
    Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::translation (origin.x, origin.y)); shifted (g, -origin.x, -origin.y, [&] { header (g); }); if (front) { homePage (g); return; }
    shifted (g, 0, 36, [&] { top (g); }); tracks (g, { 8, 92, 172, 552 }); const R r (188, 92, 1084, 552);
    switch (p.page) { case AsrEditor::sample: samplePage (g, r); break; case AsrEditor::chop: chopPage (g, r); break; case AsrEditor::sequence: sequencePage (g, r); break; case AsrEditor::song: songPage (g, r); break; case AsrEditor::sound: soundPage (g, r); break; case AsrEditor::effects: effectsPage (g, r); break; default: diskPage (g, r); }
    keyboard (g, { 8, 652, 1264, 100 });
}
void Desk::top (G& g)
{
    const bool fresh = Time::getMillisecondCounter() - p.messageAt < 6000; { const R r = screen (g, { 8, 9, 368, 34 }); text (g, fresh ? p.message : String (p.engine.voicesNow.load()) + " VOICES     " + String (p.engine.rateNow / 1000, 1) + " kHz     " + p.effectName (jlimit (0, p.engine.effectCount() - 1, (int) p.raw ("fx") - 1)), r.reduced (6, 0), 15, fresh ? kAmber : kGreen); } toggle (g, "HD", { 384, 9, 36, 34 }, "hd"); button (g, "!", { 424, 9, 34, 34 }, false, [this] { p.engine.panic(); p.say ("ALL NOTES OFF"); }, kRed, "panic");
    const bool run = p.engine.running, rec = p.raw ("record") > 0.5f; button (g, run ? "STOP" : "PLAY", { 468, 8, 74, 36 }, run, [this] { p.playButton(); }, kGreen, "PLAY"); button (g, "REC", { 546, 8, 52, 36 }, rec, [this] { p.recordButton(); }, kRed);
    number (g, { 606, 8, 92, 17 }, "TEMPO", String (p.raw ("tempo"), 1), [this] (int d) { p.set ("tempo", p.raw ("tempo") + (float) d); }, [this] { p.set ("tempo", 92); }); toggle (g, "SYNC", { 606, 27, 44, 17 }, "sync"); toggle (g, "COUNT", { 654, 27, 44, 17 }, "countin");
    const int si = seqIndex(); const auto& q = p.bank()->seq[(size_t) si]; button (g, "<", { 706, 8, 18, 36 }, false, [this, si] { p.set ("sequence", (float) jmax (1, si)); }, kBrass, "seq-"); button (g, ">", { 826, 8, 18, 36 }, false, [this, si] { p.set ("sequence", (float) jmin (eps::kSequences, si + 2)); }, kBrass, "seq+");
    { const R r = screen (g, { 727, 8, 96, 36 }); text (g, "SEQ " + String (si + 1).paddedLeft ('0', 2), r.withHeight (14), 13, kGreen, Justification::centred, 2); const int bar = q.beats * eps::kPpq, k = (int) p.engine.tickPos; text (g, run ? String (k / bar + 1) + "." + String (k % bar / eps::kPpq + 1) : String (q.bars) + (q.bars == 1 ? " BAR" : " BARS"), r.withTrimmedTop (14), 13, run ? kAmber : kDim, Justification::centred); }
    // SLOW DOWN: the whole machine
    const float slow = p.raw ("slow"); g.setColour (slow > 0 ? kAmber.withAlpha (0.16f) : kPanel); g.fillRoundedRectangle (852, 8, 246, 36, 5); slider (g, { 860, 11, 150, 29 }, "SLOW DOWN", slow / 0.9f, slow > 0 ? String (roundToInt ((1 - slow) * 100)) + " % SPEED" : String ("OFF"), [this] (float v) { p.set ("slow", v * 0.9f); }, 0);
    button (g, p.raw ("slowkeep") > 0.5f ? "KEEP PITCH" : "TAPE", { 1018, 14, 74, 24 }, p.raw ("slowkeep") > 0.5f, [this] { p.set ("slowkeep", p.raw ("slowkeep") > 0.5f ? 0.0f : 1.0f); }, kAmber, "slowstyle");
    knobParam (g, { 1112, 11, 156, 29 }, "VOLUME", "volume");
}
void Desk::tracks (G& g, R r)
{
    box (g, r); const float h = r.getHeight() / 8;
    for (int t = 0; t < eps::kTracks; ++t)
    {
        const R k (r.getX() + 4, r.getY() + 3 + (float) t * h, r.getWidth() - 8, h - 5); const bool sel = p.track() - 1 == t; const auto in = p.instrument (t); g.setColour (sel ? kPanel2.brighter (0.12f) : kPanel2.darker (0.25f)); g.fillRoundedRectangle (k, 4); if (sel) { g.setColour (trackColour (t)); g.drawRoundedRectangle (k.reduced (0.6f), 4, 1.4f); }
        g.setColour (trackColour (t)); g.fillRoundedRectangle (k.withWidth (4), 2); text (g, String (t + 1) + "  " + (in != nullptr ? String (in->name) : String()), k.withHeight (18).withTrimmedLeft (10), 13, sel ? kText : kSoft);
        Zone z; z.r = k; z.down = [this, t] (const M& m) { p.set ("track", (float) t + 1); if (m.mods.isPopupMenu()) e.soundMenu(); }; zones.push_back (std::move (z));
        const auto id = [t] (const char* s) { return AsrProcessor::tid (s, t); }; button (g, "M", { k.getX() + 10, k.getY() + 20, 22, 17 }, p.raw (id ("mute")) > 0.5f, [this, id] { p.set (id ("mute"), p.raw (id ("mute")) > 0.5f ? 0.0f : 1.0f); }, kRed, "M" + String (t + 1)); button (g, "S", { k.getX() + 35, k.getY() + 20, 22, 17 }, p.raw (id ("solo")) > 0.5f, [this, id] { p.set (id ("solo"), p.raw (id ("solo")) > 0.5f ? 0.0f : 1.0f); }, kAmber, "S" + String (t + 1));
        knobParam (g, { k.getX() + 64, k.getY() + 16, k.getWidth() - 72, 22 }, "VOL", id ("vol")); knobParam (g, { k.getX() + 10, k.getY() + 39, k.getWidth() - 18, 21 }, "SLOW", id ("slow"));
        const float lv = jlimit (0.0f, 1.0f, p.engine.trackLevel[(size_t) t].load()); g.setColour (trackColour (t).withAlpha (0.75f)); g.fillRect (k.getRight() - 3, k.getBottom() - k.getHeight() * lv, 2.5f, k.getHeight() * lv);
    }
}
void Desk::keyboard (G& g, R r)
{
    const int t = p.track() - 1; const auto in = p.instrument (t); const int lo = keyLow, hi = lo + 60; int whites = 0; for (int n = lo; n <= hi; ++n) whites += MidiMessage::isMidiNoteBlack (n) ? 0 : 1;
    box (g, r); button (g, "-", { r.getX() + 6, r.getY() + 8, 26, 38 }, false, [this] { keyLow = jmax (0, keyLow - 12); }, kBrass, "oct-"); button (g, "+", { r.getX() + 6, r.getY() + 52, 26, 38 }, false, [this] { keyLow = jmin (60, keyLow + 12); }, kBrass, "oct+");
    const R b (r.getX() + 40, r.getY() + 8, r.getWidth() - 48, r.getHeight() - 14); const float kw = b.getWidth() / (float) whites; const auto* w = p.wave();
    const auto down = [&] (int n) { return (p.engine.keysDown[(size_t) (n >> 5)] >> (n & 31) & 1) != 0; };
    for (int pass = 0; pass < 2; ++pass)
    {
        int k = 0; for (int n = lo; n <= hi; ++n)
        {
            const bool bl = MidiMessage::isMidiNoteBlack (n); const R q = bl ? R (b.getX() + (float) k * kw - kw * 0.3f, b.getY(), kw * 0.6f, b.getHeight() * 0.6f) : R (b.getX() + (float) k * kw, b.getY(), kw - 1, b.getHeight()); if (! bl) ++k; if (bl != (pass == 1)) continue;
            bool has = false, mine = false; if (in != nullptr) for (auto& z : in->ws) if (n >= z.keyLo && n <= z.keyHi) { has = true; mine |= &z == w; }
            g.setColour (down (n) ? kAmber : bl ? (has ? Colour (0xff24262b) : Colour (0xff0e0f11)) : (has ? Colour (0xffece8dc) : Colour (0xff8d8b84))); g.fillRoundedRectangle (q, 2.5f); if (mine) { g.setColour (kGreen); g.fillRect (q.withTop (q.getBottom() - 5).reduced (2, 0)); }
            if (! bl && n % 12 == 0) text (g, noteName (n), q.withTop (q.getBottom() - 22).withTrimmedBottom (6), 10, Colour (0xff55524a), Justification::centred);
        }
    }
    const auto at = [b, kw, lo, hi] (Point<float> m) { int k = 0; int hit = -1; for (int pass = 1; pass >= 0 && hit < 0; --pass) { k = 0; for (int n = lo; n <= hi; ++n) { const bool bl = MidiMessage::isMidiNoteBlack (n); const R q = bl ? R (b.getX() + (float) k * kw - kw * 0.3f, b.getY(), kw * 0.6f, b.getHeight() * 0.6f) : R (b.getX() + (float) k * kw, b.getY(), kw, b.getHeight()); if (! bl) ++k; if (bl == (pass == 1) && q.contains (m)) { hit = n; break; } } } return hit; };
    Zone z; z.r = b; z.down = [this, at, t, b] (const M& m) { if (const int n = at (m.position); n >= 0) { strike (t, n, jlimit (30, 127, (int) (40 + 90 * (m.position.y - b.getY()) / b.getHeight()))); if (const auto i = p.instrument (t)) for (int k = 0; k < (int) i->ws.size(); ++k) if (n >= i->ws[(size_t) k].keyLo && n <= i->ws[(size_t) k].keyHi) { p.selectWave (t, k); break; } } }; z.drag = [this, at, t] (const M& m) { if (const int n = at (m.position); n >= 0 && n != heldNote) strike (t, n, 100); }; zones.push_back (std::move (z));
}

// ================================================================ waveform view
void Desk::lookAt (const eps::WaveSample* w) { if (w == nullptr || w->wave == nullptr) return; const double n = (double) w->wave->pcm.size(); if (viewOf != w->wave.get()) { viewOf = w->wave.get(); if (viewB > n || viewB <= viewA || viewA > 0 || std::abs (viewB - n) > 1) { viewA = 0; viewB = n; } } viewB = jlimit (viewA + 32, jmax (viewA + 32, n), viewB); }
void Desk::wave (G& g, R r, const eps::Wave& w, Colour c)
{
    const bool st = ! w.right.empty(); const int n = (int) w.pcm.size(), px = (int) r.getWidth();
    for (int s = 0; s < (st ? 2 : 1); ++s)
    {
        const auto& d = s == 0 ? w.pcm : w.right; const R b = st ? r.withHeight (r.getHeight() / 2).translated (0, (float) s * r.getHeight() / 2) : r; const float mid = b.getCentreY(), k = b.getHeight() * 0.48f / 32768.0f; g.setColour (kFaint); g.fillRect (b.getX(), mid, b.getWidth(), 1.0f);
        const double per = (viewB - viewA) / px; g.setColour (c);
        if (per < 2) { Path l; bool on = false; for (int i = jmax (0, (int) viewA); i < n && i <= viewB + 1; ++i) { const float x = xOf (r, i), y = mid - (float) d[(size_t) i] * k; if (on) l.lineTo (x, y); else l.startNewSubPath (x, y); on = true; } g.strokePath (l, PathStrokeType (1.2f)); continue; }
        RectangleList<float> bars; bars.ensureStorageAllocated (px); for (int x = 0; x < px; ++x) { const int i0 = (int) (viewA + x * per), i1 = jmin (n, (int) (viewA + (x + 1) * per)), step = jmax (1, (i1 - i0) / 64); int lo = 0, hi = 0; for (int i = i0; i < i1; i += step) { lo = jmin (lo, (int) d[(size_t) i]); hi = jmax (hi, (int) d[(size_t) i]); } bars.addWithoutMerging ({ r.getX() + (float) x, mid - (float) hi * k, 1, jmax (1.0f, (float) (hi - lo) * k) }); } g.fillRectList (bars);
    }
}
void Desk::waveWheel (R r, float d, const M& m, int length)
{
    const double at = sAt (r, m.position.x), span = viewB - viewA; if (m.mods.isShiftDown()) { const double by = jlimit (-viewA, length - viewB, -d * span * 0.4); viewA += by; viewB += by; return; }
    const double s = jlimit (64.0, (double) length, span * std::pow (0.5, d * 1.6)); viewA = jlimit (0.0, length - s, at - (at - viewA) * s / span); viewB = viewA + s;
}
void Desk::zoomBar (G& g, R r, const eps::Wave& w)
{
    const double n = (double) w.pcm.size(); g.setColour (kInk); g.fillRoundedRectangle (r, 4); const R k (r.getX() + (float) (viewA / n) * r.getWidth(), r.getY(), jmax (10.0f, (float) ((viewB - viewA) / n) * r.getWidth()), r.getHeight()); g.setColour (kEdge.brighter (0.3f)); g.fillRoundedRectangle (k.reduced (0, 2), 3);
    Zone z; z.r = r; z.down = [this] (const M&) { startD = viewA; }; z.drag = [this, r, n] (const M& m) { const double s = viewB - viewA; viewA = jlimit (0.0, jmax (0.0, n - s), startD + m.getDistanceFromDragStartX() / r.getWidth() * n); viewB = viewA + s; }; z.twice = [this, n] (const M&) { viewA = 0; viewB = n; }; zones.push_back (std::move (z));
}

void Desk::waveEditor (G& g, R b)      // start, end and loop by hand
{
    const auto* w = p.wave(); if (w == nullptr || w->wave == nullptr) return; const int n = (int) w->wave->pcm.size(), sel = p.waveIndex (p.track() - 1);
    {
        Graphics::ScopedSaveState s (g); g.reduceClipRegion (b.toNearestInt()); wave (g, b, *w->wave, kGreen); const float xs = xOf (b, w->start), xe = xOf (b, w->end), l0 = xOf (b, w->loopStart), l1 = xOf (b, w->loopEnd); g.setColour (kGlass.withAlpha (0.72f)); g.fillRect (R::leftTopRightBottom (b.getX(), b.getY(), jmax (b.getX(), xs), b.getBottom())); g.fillRect (R::leftTopRightBottom (jmin (b.getRight(), xe), b.getY(), b.getRight(), b.getBottom()));
        if (w->loop >= eps::loopFwd) { g.setColour (kAmber.withAlpha (0.12f)); g.fillRect (R::leftTopRightBottom (l0, b.getY(), l1, b.getBottom())); g.setColour (kAmber); g.fillRect (l0 - 0.7f, b.getY(), 1.4f, b.getHeight()); g.fillRect (l1 - 0.7f, b.getY(), 1.4f, b.getHeight()); text (g, "LOOP", { l0 + 3, b.getBottom() - 16, 40, 14 }, 11, kAmber); text (g, "END", { l1 - 43, b.getBottom() - 16, 40, 14 }, 11, kAmber, Justification::centredRight); }
        g.setColour (kTeal); g.fillRect (xs - 0.7f, b.getY(), 1.6f, b.getHeight()); g.fillRect (xe - 0.9f, b.getY(), 1.6f, b.getHeight()); text (g, "START", { xs + 3, b.getY() + 1, 50, 14 }, 11, kTeal); text (g, "END", { xe - 53, b.getY() + 1, 50, 14 }, 11, kTeal, Justification::centredRight);
        if (p.engine.playWs == sel && p.engine.playPos >= 0) { g.setColour (Colours::white); g.fillRect (xOf (b, p.engine.playPos), b.getY(), 1.2f, b.getHeight()); }
    }
    {
        Zone z; z.r = b; z.down = [this, b, w] (const M& m) { const int c[] { w->start, w->end, w->loopStart, w->loopEnd }; float best = 12; grabbed = -1; for (int i = w->loop >= eps::loopFwd ? 3 : 1; i >= 0; --i) if (const float d = std::abs (xOf (b, c[i]) - m.position.x); d < best) { best = d; grabbed = i; startI = c[i]; } if (grabbed < 0) { from = m.position; startD = sAt (b, m.position.x); } };
        z.drag = [this, b, n] (const M& m)
        {
            static const int f[] { 1, 2, 3, 4 }; if (grabbed >= 0) { edittable::apply (p, edittable::pages()[7].fields[(size_t) f[grabbed]], jlimit (0, n, startI + (int) ((m.position.x - (float) m.mouseDownPosition.x) / b.getWidth() * (viewB - viewA) * (m.mods.isShiftDown() ? 0.05 : 1.0)))); return; }
            if (std::abs (m.getDistanceFromDragStartX()) > 4) { const double now = sAt (b, m.position.x); const int x = jlimit (0, n - 4, (int) jmin (startD, now)), y = jlimit (x + 4, n, (int) jmax (startD, now)); edittable::editWave (p, "range", [&] (eps::WaveSample& q) { q.start = x; q.end = y; q.loopStart = jlimit (x, y, q.loopStart); q.loopEnd = jlimit (q.loopStart, y, q.loopEnd); if (q.loopEnd - q.loopStart < 2) { q.loopStart = x; q.loopEnd = y; } }); }
        };
        z.wheel = [this, b, n] (float d, const M& m) { waveWheel (b, d, m, n); }; z.twice = [this, n] (const M&) { edittable::editWave (p, "all", [&] (eps::WaveSample& q) { q.start = 0; q.end = n; }); }; zones.push_back (std::move (z));
    }
}

// ================================================================ SAMPLE
void Desk::samplePage (G& g, R r)
{
    const int t = p.track() - 1; const auto in = p.instrument (t); const auto* w = p.wave(); box (g, r); if (in == nullptr || w == nullptr || w->wave == nullptr) return; lookAt (w); const int n = (int) w->wave->pcm.size(), sel = p.waveIndex (t);
    text (g, String (w->name) + "   " + String (n / w->wave->rate, 2) + " s   " + String (w->wave->rate / 1000, 2) + " kHz   " + (w->wave->right.empty() ? "MONO" : "STEREO"), { r.getX() + 12, r.getY() + 4, 500, 22 }, 14);
    button (g, "<", { r.getRight() - 150, r.getY() + 5, 24, 20 }, false, [this, t, sel] { p.selectWave (t, sel - 1); }, kBrass, "wave-"); text (g, String (sel + 1) + " / " + String ((int) in->ws.size()), { r.getRight() - 124, r.getY() + 5, 72, 20 }, 13, kText, Justification::centred); button (g, ">", { r.getRight() - 50, r.getY() + 5, 24, 20 }, false, [this, t, sel] { p.selectWave (t, sel + 1); }, kBrass, "wave+");
    button (g, eps::kLoopNames[w->loop], { r.getRight() - 300, r.getY() + 5, 140, 20 }, w->loop >= eps::loopFwd, [this] { menu (StringArray (eps::kLoopNames, eps::loopModes), [this] (int k) { edittable::apply (p, edittable::pages()[7].fields[0], k); }); }, kAmber, "loopmode");
    waveEditor (g, screen (g, { r.getX() + 8, r.getY() + 30, r.getWidth() - 16, 236 }));
    zoomBar (g, { r.getX() + 8, r.getY() + 269, r.getWidth() - 16, 12 }, *w->wave); text (g, "DRAG ACROSS THE WAVE TO MARK A PART   -   WHEEL ZOOMS   -   SHIFT-WHEEL SCROLLS   -   DOUBLE CLICK MARKS ALL", { r.getX() + 12, r.getY() + 282, 800, 16 }, 11, kSoft);

    // sampling
    const R q (r.getX() + 8, r.getY() + 302, 330, 242); box (g, q, "SAMPLING"); const int st = p.engine.sampleState; const bool busy = p.sampling(); const float x = q.getX() + 10, y = q.getY() + 26;
    const S big = st == eps::Engine::sRecording ? "STOP   " + String (p.engine.recLen / p.engine.hostRate(), 1) + " s" : st == eps::Engine::sArmed ? (p.raw ("samplebars") > 0.5f ? "WAITING FOR THE BAR" : "WAITING FOR SOUND") : S ("SAMPLE"); button (g, big, { x, y, 310, 40 }, busy, [this] { p.sampleButton(); }, kRed, "SAMPLEKEY");
    text (g, "FROM", { x, y + 48, 60, 20 }, 12, kSoft); button (g, "INPUT", { x + 60, y + 48, 120, 20 }, p.raw ("samplesource") < 0.5f, [this] { p.set ("samplesource", 0); }); button (g, "THIS PLUGIN", { x + 186, y + 48, 124, 20 }, p.raw ("samplesource") > 0.5f, [this] { p.set ("samplesource", 1); }, kBrass, "RESAMPLE");
    text (g, "TO", { x, y + 74, 60, 20 }, 12, kSoft); button (g, "NEW SOUND", { x + 60, y + 74, 120, 20 }, ! p.addSampleToKit, [this] { p.addSampleToKit = false; }); button (g, "NEXT KEY OF KIT", { x + 186, y + 74, 124, 20 }, p.addSampleToKit, [this] { p.addSampleToKit = true; });
    text (g, "LENGTH", { x, y + 100, 60, 20 }, 12, kSoft); static const char* const ln[] { "FREE", "1 BAR", "2", "4", "8" }; for (int i = 0; i < 5; ++i) button (g, ln[i], { x + 60 + (float) i * 50, y + 100, 48, 20 }, (int) p.raw ("samplebars") == i, [this, i] { p.set ("samplebars", (float) i); if (i > 0) p.say ("PLAY THE SEQUENCER: STARTS ON THE NEXT BAR"); });
    knobParam (g, { x, y + 126, 310, 26 }, "START WHEN LOUDER THAN", "threshold"); knobParam (g, { x, y + 156, 310, 26 }, "HEAR THE INPUT", "monitor"); { const R m (x, y + 188, 310, 10); g.setColour (kInk); g.fillRoundedRectangle (m, 3); const float db = Decibels::gainToDecibels (p.engine.inLevel.load(), -60.0f), v = jlimit (0.0f, 1.0f, (db + 60) / 60); g.setColour (v > 0.95f ? kRed : kGreen); g.fillRoundedRectangle (m.withWidth (m.getWidth() * v), 3); g.setColour (kAmber); g.fillRect (m.getX() + m.getWidth() * (p.raw ("threshold") + 60) / 60, m.getY() - 2, 1.5f, 14.0f); }

    // commands
    const R c (q.getRight() + 8, q.getY(), r.getRight() - q.getRight() - 16, q.getHeight()); box (g, c, "COMMANDS - ON THE MARKED PART"); using E = eps::Edit; static const std::pair<const char*, E> ed[] { { "NORMALIZE", E::normalize }, { "TRUNCATE", E::truncate }, { "CUT OUT", E::cut }, { "TRIM SILENCE", E::trimSilence }, { "REVERSE", E::reverse }, { "SILENCE", E::silence }, { "FADE IN", E::fadeIn }, { "FADE OUT", E::fadeOut }, { "AUTO LOOP", E::autoLoop }, { "SPLICE LOOP", E::crossfade }, { "TO MONO", E::toMono }, { "REMOVE DC", E::removeDc }, { "12 BIT", E::bits12 } };
    const float cw = (c.getWidth() - 20) / 5; for (int i = 0; i < 13; ++i) button (g, ed[i].first, { c.getX() + 10 + (float) (i % 5) * cw, c.getY() + 26 + (float) (i / 5) * 27, cw - 5, 23 }, false, [this, i] { p.command (ed[i].second, 0, ed[i].first); });
    button (g, "CHOP IT...", { c.getX() + 10 + 3 * cw, c.getY() + 80, 2 * cw - 5, 23 }, true, [this] { again = true; cutsDirty = true; e.showPage (AsrEditor::chop); });
    const float ry = c.getY() + 116, half = (c.getWidth() - 20) / 2, vw = half * 0.62f; const auto row = [&] (int i, const S& lab, const S& val, std::function<void (int)> mv, std::function<void()> dbl, const S& go, std::function<void()> f) { const float X = c.getX() + 10 + (float) (i % 2) * half, Y = ry + (float) (i / 2) * 40; number (g, { X, Y, vw, 28 }, lab, val, std::move (mv), std::move (dbl), 3); button (g, go, { X + vw + 4, Y, half - vw - 10, 28 }, false, std::move (f), kGreen); };
    const double sec = (w->end - w->start) / w->wave->rate; if (rateTo == 0) rateTo = 29762;
    row (0, "TIME", String (timeRatio * 100, 1) + " %", [this] (int d) { timeRatio = jlimit (0.25, 4.0, timeRatio + d * 0.005); }, [this] { timeRatio = 1; }, "TIME COMPRESS", [this] { p.command (E::timeStretch, timeRatio, "TIME COMPRESS"); });
    row (1, "PITCH", (pitchBy > 0 ? "+" : "") + String (pitchBy) + " SEMI", [this] (int d) { pitchBy = jlimit (-24, 24, pitchBy + d); }, [this] { pitchBy = 0; }, "PITCH SHIFT", [this] { p.command (E::pitchShift, pitchBy, "PITCH SHIFT"); });
    static const int rates[] { 44100, 29762, 22050, 15625, 11025, 8000 }; row (2, "RATE", String (rateTo / 1000.0, 2) + " kHz", [this] (int d) { int k = 0; for (int i = 0; i < 6; ++i) if (rates[i] == rateTo) k = i; rateTo = rates[jlimit (0, 5, k - d)]; }, {}, "RATE CONVERT", [this] { p.command (E::rateConvert, rateTo, "RATE CONVERT"); });
    row (3, "GAIN", (gainBy > 0 ? "+" : "") + String (gainBy) + " dB", [this] (int d) { gainBy = jlimit (-36, 36, gainBy + d); }, [this] { gainBy = 0; }, "APPLY GAIN", [this] { p.command (E::gain, gainBy, "GAIN"); });
    const double bars = eps::loopBars (sec, p.raw ("tempo"), p.bank()->seq[(size_t) seqIndex()].beats), bpm = bars * p.bank()->seq[(size_t) seqIndex()].beats * 60 / sec; text (g, "AS A LOOP: " + String (bars, bars < 1 ? 1 : 0) + (bars == 1 ? " BAR" : " BARS") + " AT " + String (bpm, 1) + " BPM", { c.getX() + 12, c.getBottom() - 38, half, 26 }, 13, kSoft);
    button (g, "FIT TO " + String (p.raw ("tempo"), 1) + " BPM", { c.getX() + 10 + half, c.getBottom() - 38, half * 0.5f - 5, 26 }, false, [this, bpm] { p.command (E::timeStretch, bpm / p.raw ("tempo"), "FIT TO TEMPO"); }, kGreen, "FIT TEMPO"); button (g, "USE ITS TEMPO", { c.getX() + 10 + half * 1.5f, c.getBottom() - 38, half * 0.5f - 6, 26 }, false, [this, bpm] { p.set ("tempo", (float) bpm); });
}

// ================================================================ CHOP
bool Desk::isChopped() const { const auto i = p.instrument (p.track() - 1); const auto* w = p.wave(); if (i == nullptr || w == nullptr || ! i->kit) return false; int n = 0; for (auto& z : i->ws) n += z.wave == w->wave; return n > 1; }
eps::WaveSample Desk::chopSource() const { auto w = *p.wave(); if (isChopped()) { const auto i = p.instrument (p.track() - 1); for (auto& z : i->ws) if (z.wave == w.wave) { w.start = jmin (w.start, z.start); w.end = jmax (w.end, z.end); } w.root = 60; } return w; }
void Desk::findCuts()
{
    if (p.wave() == nullptr || p.wave()->wave == nullptr) return; const auto w = chopSource(); if (! cutsDirty && cutsOf == w.wave.get() && cutsA == w.start && cutsB == w.end) return;
    cutsOf = w.wave.get(); cutsA = w.start; cutsB = w.end; cutsDirty = false; cuts = bySound ? eps::findSlices (*w.wave, w.start, w.end, sensitivity) : eps::gridSlices (*w.wave, w.start, w.end, parts); if (cuts.size() > 92) cuts.resize (92);
}
void Desk::chopPage (G& g, R r)
{
    box (g, r); const int t = p.track() - 1; const auto in = p.instrument (t); if (in == nullptr || p.wave() == nullptr || p.wave()->wave == nullptr) return; const eps::WaveSample w = chopSource(); lookAt (&w); const int n = (int) w.wave->pcm.size(), sel = p.waveIndex (t); const bool done = isChopped() && ! again; if (! done) findCuts();
    int count = 0; if (done) for (auto& z : in->ws) count += z.wave == w.wave; text (g, done ? String (count) + " SLICES - DRAG A LINE TO MOVE A CUT, DOUBLE CLICK TO ADD ONE" : String ((int) cuts.size()) + " CUTS FOUND - DRAG, DOUBLE CLICK TO ADD, RIGHT CLICK TO REMOVE, THEN CHOP", { r.getX() + 12, r.getY() + 4, 780, 22 }, 14);
    const R b = screen (g, { r.getX() + 8, r.getY() + 30, r.getWidth() - 16, 250 });
    struct Mark { int at, end, id; String name; }; std::vector<Mark> marks; if (done) { for (int k = 0; k < (int) in->ws.size(); ++k) if (auto& z = in->ws[(size_t) k]; z.wave == w.wave) marks.push_back ({ z.start, z.end, k, noteName (z.root) }); } else for (int k = 0; k < (int) cuts.size(); ++k) marks.push_back ({ cuts[(size_t) k], k + 1 < (int) cuts.size() ? cuts[(size_t) k + 1] : w.end, k, String (k + 1) });
    {
        Graphics::ScopedSaveState s (g); g.reduceClipRegion (b.toNearestInt());
        for (auto& m : marks) { const R k = R::leftTopRightBottom (xOf (b, m.at), b.getY(), xOf (b, m.end), b.getBottom()); g.setColour (done && m.id == sel ? kAmber.withAlpha (0.22f) : kGreen.withAlpha (m.id % 2 ? 0.05f : 0.10f)); g.fillRect (k); }
        wave (g, b, *w.wave, kGreen); for (auto& m : marks) { const float x = xOf (b, m.at); g.setColour (done && m.id == sel ? kAmber : kTeal); g.fillRect (x - 0.6f, b.getY(), 1.4f, b.getHeight()); if (xOf (b, m.end) - x > 16) text (g, m.name, { x + 3, b.getY() + 1, 40, 14 }, 11, done && m.id == sel ? kAmber : kTeal); }
        if (p.engine.playPos >= 0 && (! done || p.engine.playWs < (int) in->ws.size())) { g.setColour (Colours::white); g.fillRect (xOf (b, p.engine.playPos), b.getY(), 1.2f, b.getHeight()); }
    }
    {
        Zone z; z.r = b;
        z.down = [this, b, marks, done, t] (const M& m)
        {
            grabbed = -1; float best = 6; for (auto& k : marks) if (const float d = std::abs (xOf (b, k.at) - m.position.x); d < best) { best = d; grabbed = k.id; }
            if (! done && m.mods.isPopupMenu()) { if (grabbed > 0) cuts.erase (cuts.begin() + grabbed); grabbed = -1; return; } if (grabbed >= 0) return;
            const double s = sAt (b, m.position.x); for (auto& k : marks) if (s >= k.at && s < k.end) { const int id = k.id; if (done) { p.selectWave (t, id); strike (t, p.instrument (t)->ws[(size_t) id].root); if (m.mods.isPopupMenu()) p.edit (t, [id] (eps::Instrument& i) { return eps::sliceMerge (i, id); }); } else { p.gesture (false); startI = k.id; } }
        };
        z.drag = [this, b, done, t] (const M& m)
        {
            if (grabbed < 0) return; const auto* x = p.wave(); if (x == nullptr) return; int to = (int) sAt (b, m.position.x); if (! m.mods.isAltDown()) to = eps::zeroNear (*x->wave, to, jmax (8, (int) ((viewB - viewA) / b.getWidth() * 3)));
            if (done) p.edit (t, [&] (eps::Instrument& i) { return eps::sliceMove (i, grabbed, to); }); else if (grabbed > 0 && grabbed < (int) cuts.size()) cuts[(size_t) grabbed] = jlimit (cuts[(size_t) grabbed - 1] + 32, (grabbed + 1 < (int) cuts.size() ? cuts[(size_t) grabbed + 1] : cutsB) - 32, to);
        };
        z.twice = [this, b, marks, done, t] (const M& m) { const auto* x = p.wave(); if (x == nullptr) return; const int at = eps::zeroNear (*x->wave, (int) sAt (b, m.position.x), 64); for (auto& k : marks) if (at > k.at + 32 && at < k.end - 32) { const int id = k.id; if (done) p.edit (t, [id, at] (eps::Instrument& i) { return eps::sliceSplit (i, id, at); }); else if (cuts.size() < 92) cuts.insert (cuts.begin() + k.id + 1, at); break; } };
        z.wheel = [this, b, n] (float d, const M& m) { waveWheel (b, d, m, n); }; zones.push_back (std::move (z));
    }
    zoomBar (g, { r.getX() + 8, r.getY() + 283, r.getWidth() - 16, 12 }, *w.wave);

    const R c (r.getX() + 8, r.getY() + 302, 330, 242); box (g, c, "WHERE TO CUT"); const float x = c.getX() + 10, y = c.getY() + 28; const auto look = [this] { again = true; cutsDirty = true; };
    button (g, "AT THE HITS", { x, y, 152, 26 }, bySound, [this, look] { bySound = true; look(); }); button (g, "IN EQUAL PARTS", { x + 158, y, 152, 26 }, ! bySound, [this, look] { bySound = false; look(); });
    slider (g, { x, y + 34, 310, 28 }, "SENSITIVITY", (float) sensitivity, String (roundToInt (sensitivity * 100)) + " %", [this, look] (float v) { sensitivity = v; bySound = true; look(); }, 0.5f); static const int eq[] { 4, 8, 16, 32, 64 }; for (int i = 0; i < 5; ++i) button (g, String (eq[i]), { x + (float) i * 63, y + 70, 58, 24 }, ! bySound && parts == eq[i], [this, i, look] { parts = eq[i]; bySound = false; look(); }, kBrass, "PARTS" + String (eq[i]));
    button (g, "CHOP ON THIS TRACK", { x, y + 104, 310, 34 }, ! done, [this, t] { findCuts(); const auto src = chopSource(); if (isChopped()) { auto k = eps::chop (src, p.instrument (t)->name, cuts); if (k != nullptr) { k->uid = eps::nextUid(); p.load (t, k); p.say (String ((int) k->ws.size()) + " SLICES"); } } else p.chopTo (t, cuts); again = false; }, kGreen);
    int spare = -1; for (int k = 7; k >= 0; --k) { bool used = false; for (auto& ev : p.bank()->seq[(size_t) seqIndex()].events) used |= ev.track == k; if (! used && k != t) spare = k; } button (g, spare >= 0 ? "CHOP ON FREE TRACK " + String (spare + 1) : String ("NO FREE TRACK"), { x, y + 144, 310, 26 }, false, [this, spare] { if (spare < 0) return; findCuts(); const auto src = chopSource(); if (auto k = eps::chop (src, p.instrument (p.track() - 1)->name + " CHOP", cuts)) { k->uid = eps::nextUid(); p.load (spare, k); p.set ("track", (float) spare + 1); p.say ("SLICES ON TRACK " + String (spare + 1)); } again = false; }, kGreen, "CHOPFREE");
    if (again && isChopped()) button (g, "KEEP THE SLICES I HAVE", { x, y + 178, 310, 24 }, false, [this] { again = false; });

    const R s (c.getRight() + 8, c.getY(), 370, c.getHeight()); box (g, s, done && sel < (int) in->ws.size() ? "SLICE " + noteName (in->ws[(size_t) sel].root) + "  -  " + String (in->ws[(size_t) sel].name) : String ("SLICE"));
    if (done && sel < (int) in->ws.size())
    {
        const auto& z = in->ws[(size_t) sel]; const float sx = s.getX() + 10, sy = s.getY() + 28; const auto ch = [this, t, sel] (const char* key, std::function<void (eps::WaveSample&)> f) { p.edit (t, [&] (eps::Instrument& i) { if (sel >= (int) i.ws.size()) return false; f (i.ws[(size_t) sel]); return true; }, key); };
        number (g, { sx, sy, 172, 26 }, "PITCH", String (z.fine, 2), [ch] (int d) { ch ("sp", [&] (auto& q) { q.fine = jlimit (-24.0, 24.0, q.fine + d); }); }, [ch] { ch ("sp", [] (auto& q) { q.fine = 0; }); }); number (g, { sx + 178, sy, 172, 26 }, "VOLUME", String (z.volume), [ch] (int d) { ch ("sv", [&] (auto& q) { q.volume = jlimit (0, 127, q.volume + d); }); }, [ch] { ch ("sv", [] (auto& q) { q.volume = 127; }); }, 2);
        number (g, { sx, sy + 32, 172, 26 }, "PAN", String (z.pan), [ch] (int d) { ch ("sn", [&] (auto& q) { q.pan = jlimit (-64, 64, q.pan + d); }); }, [ch] { ch ("sn", [] (auto& q) { q.pan = 0; }); }, 2); number (g, { sx + 178, sy + 32, 172, 26 }, "FILTER", String (z.fc1), [ch] (int d) { ch ("sf", [&] (auto& q) { q.fc1 = jlimit (0, 127, q.fc1 + d); q.fc2 = jlimit (0, 127, q.fc2 + d); }); }, [ch] { ch ("sf", [] (auto& q) { q.fc1 = q.fc2 = 127; }); }, 2);
        number (g, { sx, sy + 64, 172, 26 }, "FADE IN", String (z.env[2].time[0]), [ch] (int d) { ch ("sa", [&] (auto& q) { const int v = jlimit (0, 99, q.env[2].time[0] + d); q.env[2].time[0] = (uint8_t) v; q.env[2].soft[0] = (uint8_t) (v > 0 ? 0 : 90); q.env[2].hard[0] = (uint8_t) (v > 0 ? 0 : 127); }); }); number (g, { sx + 178, sy + 64, 172, 26 }, "RELEASE", String (z.env[2].time[4]), [ch] (int d) { ch ("sr", [&] (auto& q) { q.env[2].time[4] = (uint8_t) jlimit (0, 99, q.env[2].time[4] + d); }); });
        button (g, "BACKWARDS", { sx, sy + 98, 112, 26 }, z.loop == eps::loopBack, [ch] { ch (nullptr, [] (auto& q) { q.loop = q.loop == eps::loopBack ? eps::loopOff : eps::loopBack; }); }); button (g, "CUTS OTHERS", { sx + 118, sy + 98, 114, 26 }, z.choke > 0, [ch] { ch (nullptr, [] (auto& q) { q.choke = q.choke > 0 ? 0 : 1; }); }); button (g, "LOOP", { sx + 238, sy + 98, 112, 26 }, z.loop == eps::loopFwd, [ch] { ch (nullptr, [] (auto& q) { q.loop = q.loop == eps::loopFwd ? eps::loopOff : eps::loopFwd; q.loopStart = q.start; q.loopEnd = q.end; }); }, kBrass, "SLICELOOP");
        button (g, "JOIN TO THE ONE BEFORE", { sx, sy + 132, 172, 26 }, false, [this, t, sel] { p.edit (t, [&] (eps::Instrument& i) { return eps::sliceMerge (i, sel); }); }, kBrass, "JOIN"); button (g, "CUT IN HALF", { sx + 178, sy + 132, 172, 26 }, false, [this, t, sel] { p.edit (t, [&] (eps::Instrument& i) { auto& q = i.ws[(size_t) sel]; return eps::sliceSplit (i, sel, eps::zeroNear (*q.wave, (q.start + q.end) / 2, 200)); }); });
        button (g, "SAME SETTINGS FOR ALL", { sx, sy + 166, 172, 26 }, false, [this, t, sel] { p.edit (t, [&] (eps::Instrument& i) { const auto src = i.ws[(size_t) sel]; for (auto& q : i.ws) { q.fine = src.fine; q.volume = src.volume; q.pan = src.pan; q.fc1 = src.fc1; q.fc2 = src.fc2; q.env = src.env; q.choke = src.choke; } return true; }); p.say ("ALL SLICES SET"); }, kBrass, "ALLSAME"); button (g, "KEYS IN ORDER", { sx + 178, sy + 166, 172, 26 }, false, [this, t] { p.edit (t, [&] (eps::Instrument& i) { eps::sliceRenumber (i); return true; }); });
    }
    else text (g, "CHOP FIRST: EACH SLICE GETS A KEY FROM C2 UP", s.withTrimmedTop (22), 13, kSoft, Justification::centred);

    const R o (s.getRight() + 8, c.getY(), r.getRight() - s.getRight() - 16, c.getHeight()); box (g, o, "SLICES TO SEQUENCE " + String (seqIndex() + 1)); const double sec = (w.end - w.start) / w.wave->rate; const int beats = p.bank()->seq[(size_t) seqIndex()].beats, guess = jmax (1, (int) eps::loopBars (sec, p.raw ("tempo"), beats)), bars = chopBars > 0 ? chopBars : guess; const float ox = o.getX() + 10, oy = o.getY() + 28, ow = o.getWidth() - 20; const double bpm = bars * beats * 60.0 / sec;
    number (g, { ox, oy, ow / 2 - 3, 26 }, "BARS", String (bars), [this, bars] (int d) { chopBars = jlimit (1, 64, bars + d); }, [this] { chopBars = 0; }, 8); button (g, "TEMPO " + String (bpm, 1), { ox + ow / 2 + 3, oy, ow / 2 - 3, 26 }, false, [this, bpm] { p.set ("tempo", (float) bpm); p.say ("TEMPO " + String (bpm, 1)); }, kGreen, "CHOPTEMPO");
    for (int i = 0; i < 4; ++i) button (g, kOrders[i], { ox + (float) (i % 2) * (ow / 2 + 3), oy + 38 + (float) (i / 2) * 40, ow / 2 - 3, 34 }, false, [this, i, bars] { p.chopToSequence (bars, (eps::SliceOrder) i, 24); }, kGreen);
    text (g, "WRITES THE SLICES AS NOTES ON THIS TRACK.", { ox, oy + 124, ow, 16 }, 12, kSoft); text (g, "\"AS IT WAS\" KEEPS THE LOOP'S OWN FEEL.", { ox, oy + 140, ow, 16 }, 12, kSoft); button (g, "OPEN THE SEQUENCE", { ox, oy + 166, ow, 28 }, false, [this] { e.showPage (AsrEditor::sequence); });
}

// ================================================================ SEQUENCE
int Desk::grid() const { return kGrids[jlimit (0, 7, gridIndex)]; }
std::vector<int> Desk::rows() const
{
    std::vector<int> v; const auto in = p.instrument (p.track() - 1); if (fold && in != nullptr) { std::array<bool, 128> on {}; if (in->kit) for (auto& w : in->ws) on[(size_t) jlimit (0, 127, w.root)] = true; for (auto& ev : p.bank()->seq[(size_t) seqIndex()].events) if (ev.track == p.track() - 1) on[ev.note] = true; for (int n = 127; n >= 0; --n) if (on[(size_t) n]) v.push_back (n); if (! v.empty()) return v; }
    for (int n = 127; n >= 0; --n) v.push_back (n); return v;
}
void Desk::op (const S& name, const std::function<bool (eps::Sequence&, int)>& f) { const int si = seqIndex(), t = p.track() - 1; bool ok = false; p.editBank ([&] (eps::SeqBank& b) { return ok = f (b.seq[(size_t) si], t); }); p.say (ok ? name : name + ": NOTHING TO DO"); }
void Desk::sequencePage (G& g, R r)
{
    const int si = seqIndex(), t = p.track() - 1; const auto bank = p.bank(); const auto& q = bank->seq[(size_t) si]; const auto in = p.instrument (t); box (g, r); const int len = q.length(), bar = q.beats * eps::kPpq; const Colour tc = trackColour (t);
    float x = r.getX() + 8; const float y0 = r.getY() + 6; const auto b = [&] (const S& s, float w, bool on, std::function<void()> f, Colour c = kBrass, const S& nm = {}) { button (g, s, { x, y0, w - 3, 24 }, on, std::move (f), c, nm); x += w; };
    b ("DRAW", 54, tool == 0, [this] { tool = 0; }); b ("SELECT", 62, tool == 1, [this] { tool = 1; }); x += 6; number (g, { x, y0, 104, 24 }, "GRID", kGridNames[gridIndex], [this] (int d) { gridIndex = jlimit (0, 7, gridIndex + d); }, [this] { gridIndex = 3; }, 10); x += 110;
    number (g, { x, y0, 84, 24 }, "BARS", String (q.bars), [this, si] (int d) { p.editBank ([&] (eps::SeqBank& k) { auto& s = k.seq[(size_t) si]; return eps::seqedit::setBars (s, s.bars + d); }, "bars"); }, {}, 10); x += 88; number (g, { x, y0, 84, 24 }, "BEATS", String (q.beats), [this, si] (int d) { p.editBank ([&] (eps::SeqBank& k) { auto& s = k.seq[(size_t) si]; return eps::seqedit::setBeats (s, s.beats + d); }, "beats"); }, {}, 10); x += 92;
    b ("STEP REC", 74, p.stepping, [this] { p.stepping = ! p.stepping; p.stepSize = jmax (6, grid()); if (p.stepping) p.say ("PLAY A KEY OR CHORD: ONE STEP EACH"); }, kRed); if (p.stepping) { b ("REST", 46, false, [this, len] { p.stepAt = (p.stepAt + p.stepSize) % len; }); b ("BACK", 46, false, [this, len] { p.stepAt = (p.stepAt - p.stepSize + len) % len; }); p.stepSize = jmax (6, grid()); }
    b ("ONLY USED KEYS", 112, fold, [this] { fold = ! fold; rollTop = fold ? 0 : 40; }); x += 4; toggle (g, "CLICK", { x, y0, 50, 24 }, "click"); x += 54; knobParam (g, { x, y0 - 1, 90, 26 }, "SWING", "swing"); x += 98; b ("MIDI IN", 60, false, [this] { e.browse(); }); b ("MIDI OUT", 64, false, [this] { e.saveMidi(); });

    // the roll
    const auto rw = rows(); const float keyW = 84, laneH = 74; const R whole (r.getX() + 8, y0 + 32, r.getWidth() - 16, r.getHeight() - 32 - 92); screen (g, whole); rowH = fold ? jlimit (13.0f, 26.0f, (whole.getHeight() - laneH - 22) / (float) rw.size()) : 13.0f; rollArea = R::leftTopRightBottom (whole.getX() + keyW, whole.getY() + 18, whole.getRight() - 4, whole.getBottom() - laneH - 4);
    if (seqSeen != si * 100 + t + (fold ? 10000 : 0)) { seqSeen = si * 100 + t + (fold ? 10000 : 0); rollTick = 0; rollZoom = 0; int hi = -1; for (auto& ev : q.events) if (ev.track == t) hi = jmax (hi, (int) ev.note); if (hi < 0) hi = in != nullptr && in->kit ? 50 : 72; if (! fold) rollTop = jlimit (0, 127, 127 - hi - 6); else rollTop = 0; }
    const double fit = rollArea.getWidth() / (double) len; if (rollZoom < fit) rollZoom = fit; rollTick = jlimit (0.0, jmax (0.0, len - rollArea.getWidth() / rollZoom), rollTick); const int vis = (int) (rollArea.getHeight() / rowH); rollTop = jlimit (0, jmax (0, (int) rw.size() - vis), rollTop);
    {
        Graphics::ScopedSaveState s (g); g.reduceClipRegion (whole.reduced (2).toNearestInt());
        for (int k = 0; k <= vis && rollTop + k < (int) rw.size(); ++k)
        {
            const int n = rw[(size_t) (rollTop + k)]; const float y = rollArea.getY() + (float) k * rowH; if (y + rowH > rollArea.getBottom() + 1) break; const bool bl = MidiMessage::isMidiNoteBlack (n); g.setColour (bl ? Colour (0xff081208) : Colour (0xff0c1a0b)); g.fillRect (rollArea.getX(), y, rollArea.getWidth(), rowH - 0.8f);
            S nm = noteName (n); if (in != nullptr && in->kit) for (auto& w : in->ws) if (w.root == n) nm = noteName (n) + " " + String (w.name); const bool dn = (p.engine.keysDown[(size_t) (n >> 5)] >> (n & 31) & 1) != 0; g.setColour (dn ? kAmber : bl ? Colour (0xff20231f) : Colour (0xffc9c6ba)); g.fillRect (whole.getX() + 3, y, keyW - 5, rowH - 0.8f); if (rowH >= 12) text (g, nm, { whole.getX() + 6, y, keyW - 10, rowH - 1 }, 11, bl && ! dn ? kSoft : Colour (0xff1a1a18));
        }
        const int gr = grid() > 1 ? grid() : 24; for (int k = (int) (rollTick / gr) * gr; k <= len; k += gr) { const float X = xTick (k); if (X > rollArea.getRight()) break; if (X < rollArea.getX() - 1) continue; const bool isBar = k % bar == 0, beat = k % eps::kPpq == 0; if (! isBar && ! beat && gr * rollZoom < 6) continue; g.setColour (isBar ? kGreen.withAlpha (0.55f) : beat ? kGreen.withAlpha (0.25f) : kGreen.withAlpha (0.10f)); g.fillRect (X, rollArea.getY(), 1.0f, rollArea.getHeight()); if (isBar && k < len) text (g, String (k / bar + 1), { X + 3, whole.getY() + 3, 30, 14 }, 12, kGreen); }
        std::array<int, 128> rowOf; rowOf.fill (-1); for (int k = 0; k < (int) rw.size(); ++k) rowOf[(size_t) rw[(size_t) k]] = k; const float laneY = whole.getBottom() - laneH, laneB = whole.getBottom() - 5;
        g.setColour (kGlass); g.fillRect (whole.getX() + 2, laneY - 2, whole.getWidth() - 4, laneH); g.setColour (kEdge); g.fillRect (whole.getX() + 2, laneY - 3, whole.getWidth() - 4, 1.0f);
        { Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (rollArea.getSmallestIntegerContainer());
          for (auto& ev : q.events) { if (ev.track == t) continue; const int k = rowOf[ev.note] - rollTop; if (rowOf[ev.note] < 0 || k < 0 || k >= vis) continue; g.setColour (trackColour (ev.track).withAlpha (0.13f)); g.fillRect (xTick (ev.tick), rollArea.getY() + (float) k * rowH + 1, jmax (3.0f, (float) (ev.length * rollZoom) - 1), rowH - 2.6f); }
          for (auto& ev : q.events) { if (ev.track != t) continue; const int k = rowOf[ev.note] - rollTop; if (rowOf[ev.note] < 0 || k < 0 || k >= vis) continue; const R z (xTick (ev.tick + (double) ev.fine), rollArea.getY() + (float) k * rowH + 0.6f, jmax (4.0f, (float) (ev.length * rollZoom) - 1), rowH - 2); const float al = ev.mute ? 0.15f : (0.4f + 0.6f * (float) ev.vel / 127) * (ev.chance < 100 ? 0.75f : 1.0f); g.setColour ((ev.sel ? Colours::white : tc).withAlpha (al)); g.fillRoundedRectangle (z, 2); g.setColour (ev.sel ? kAmber : tc); g.drawRoundedRectangle (z.reduced (0.5f), 2, ev.sel ? 1.6f : 0.8f); if (ev.ratchet > 1) for (int c = 1; c < ev.ratchet; ++c) { g.setColour (kGlass); g.fillRect (z.getX() + z.getWidth() * (float) c / (float) ev.ratchet, z.getY(), 1.2f, z.getHeight()); } }
          if (p.stepping) { g.setColour (kRed.withAlpha (0.25f)); g.fillRect (xTick (p.stepAt), rollArea.getY(), (float) (p.stepSize * rollZoom), rollArea.getHeight()); }
          if (marquee) { const R m = R::leftTopRightBottom (jmin (from.x, to.x), jmin (from.y, to.y), jmax (from.x, to.x), jmax (from.y, to.y)); g.setColour (Colours::white.withAlpha (0.12f)); g.fillRect (m); g.setColour (Colours::white.withAlpha (0.7f)); g.drawRect (m, 1); }
          if (p.engine.running && p.engine.currentSeq == si) { g.setColour (Colours::white); g.fillRect (xTick (p.engine.tickPos), rollArea.getY(), 1.5f, rollArea.getHeight()); } }
        // the lane: loudness, chance or repeats of every note
        static const char* const ln[] { "VELOCITY", "CHANCE", "REPEATS" }; for (int k = 0; k < 3; ++k) button (g, ln[k], { whole.getX() + 5, laneY + 2 + (float) k * 22, keyW - 9, 19 }, lane == k, [this, k] { lane = k; }, tc); const R lr (rollArea.getX(), laneY + 2, rollArea.getWidth(), laneB - laneY - 2);
        { Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (lr.getSmallestIntegerContainer()); for (auto& ev : q.events) if (ev.track == t) { const float v = lane == 0 ? (float) ev.vel / 127 : lane == 1 ? (float) ev.chance / 100 : (float) ev.ratchet / 8; g.setColour (ev.sel ? Colours::white : tc.withAlpha (0.8f)); g.fillRect (xTick (ev.tick), lr.getBottom() - lr.getHeight() * jmin (1.0f, v), 5.0f, lr.getHeight() * jmin (1.0f, v)); } }
        Zone lz; lz.r = lr; lz.down = lz.drag = [this, lr] (const M& m) { laneMouse (m, lr); }; zones.push_back (std::move (lz));
    }
    { Zone z; z.r = { whole.getX() + 3, rollArea.getY(), keyW - 5, rollArea.getHeight() }; z.down = z.drag = [this, rw, t] (const M& m) { const int k = rollTop + (int) ((m.position.y - rollArea.getY()) / rowH); if (k >= 0 && k < (int) rw.size() && rw[(size_t) k] != heldNote) strike (t, rw[(size_t) k], 105); }; z.wheel = [this] (float d, const M&) { rollTop += d > 0 ? -3 : 3; }; zones.push_back (std::move (z)); }
    { Zone z; z.r = rollArea; z.down = [this] (const M& m) { rollMouse (m, true); }; z.drag = [this] (const M& m) { rollMouse (m, false); }; z.wheel = [this] (float d, const M& m) { if (m.mods.isCommandDown()) { const double at = tickAt (m.position.x); rollZoom = jmin (12.0, rollZoom * std::pow (1.5, d * 3)); rollTick = at - (m.position.x - rollArea.getX()) / rollZoom; } else if (m.mods.isShiftDown()) rollTick -= d * 300 / rollZoom; else rollTop += d > 0 ? -3 : 3; }; zones.push_back (std::move (z)); }

    // what can be done to the notes
    const float oy = whole.getBottom() + 7, ow = (r.getWidth() - 16) / 12; int i = 0; namespace se = eps::seqedit; const auto o = [&] (const S& s, std::function<void()> f) { button (g, s, { r.getX() + 8 + (float) (i % 12) * ow, oy + (float) (i / 12) * 26, ow - 4, 23 }, false, std::move (f)); ++i; }; const int gr = jmax (6, grid());
    o ("QUANTIZE", [this, gr] { op ("QUANTIZED", [&] (auto& s, int k) { return se::quantize (s, k, gr, strength / 100.0); }); }); o ("ENDS TOO", [this, gr] { op ("QUANTIZED", [&] (auto& s, int k) { return se::quantize (s, k, gr, strength / 100.0, true); }); }); o ("HUMANIZE", [this] { op ("HUMANIZED", [] (auto& s, int k) { return se::humanize (s, k, 4, 12, Time::getMillisecondCounter()); }); }); o ("LEGATO", [this] { op ("LEGATO", [] (auto& s, int k) { return se::legato (s, k); }); }); o ("SHORTER", [this] { op ("SHORTER", [] (auto& s, int k) { return se::lengths (s, k, 0.5); }); }); o ("LONGER", [this] { op ("LONGER", [] (auto& s, int k) { return se::lengths (s, k, 2); }); });
    o ("SPLIT", [this] { op ("SPLIT", [] (auto& s, int k) { return se::split (s, k, 2); }); }); o ("REVERSE", [this] { op ("REVERSED", [] (auto& s, int k) { return se::reverse (s, k); }); }); o ("2x SPEED", [this] { op ("DOUBLE TIME", [] (auto& s, int k) { return se::stretch (s, k, 1, 2); }); }); o ("1/2 SPEED", [this] { op ("HALF TIME", [] (auto& s, int k) { return se::stretch (s, k, 2, 1); }); }); o ("OCTAVE +", [this] { nudgeKey (0, 12); }); o ("OCTAVE -", [this] { nudgeKey (0, -12); });
    o ("LOUDER", [this] { op ("LOUDER", [] (auto& s, int k) { return se::velocity (s, k, 1, 8); }); }); o ("SOFTER", [this] { op ("SOFTER", [] (auto& s, int k) { return se::velocity (s, k, 1, -8); }); }); o ("SWELL", [this] { op ("SWELL", [] (auto& s, int k) { return se::velocityRamp (s, k, 30, 125); }); }); o ("SHIFT <", [this, gr] { op ("SHIFTED", [&] (auto& s, int k) { return se::nudge (s, k, -gr); }); }); o ("SHIFT >", [this, gr] { op ("SHIFTED", [&] (auto& s, int k) { return se::nudge (s, k, gr); }); }); o ("MUTE", [this] { op ("MUTED / UNMUTED", [] (auto& s, int k) { return se::each (s, k, [] (auto& n) { n.mute = ! n.mute; }); }); });
    o ("COPY", [this] { copyKey(); }); o ("PASTE", [this] { pasteKey(); }); o ("SELECT ALL", [this] { selectAll(); }); o ("ERASE", [this] { op ("ERASED", [] (auto& s, int k) { return se::erase (s, k); }); }); o ("REPEAT ALL", [this] { op ("TWICE AS LONG", [] (auto& s, int) { return se::twiceAsLong (s); }); });
    o ("SPREAD...", [this] { StringArray m; for (int h = 2; h <= 11; ++h) m.add (String (h) + " HITS IN 16"); m.add ("3 HITS IN 8"); m.add ("5 HITS IN 8"); m.add ("5 HITS IN 12"); m.add ("7 HITS IN 12"); menu (m, [this] (int k) { const int hits[] { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 3, 5, 5, 7 }, steps = k < 10 ? 16 : k < 12 ? 8 : 12; const auto* w = p.wave(); const int note = w != nullptr ? w->root : 36; op ("SPREAD ON " + noteName (note), [&] (auto& s, int tr) { return se::euclid (s, tr, note, hits[k], steps, 0, jmax (6, grid())); }); }); });
    const R st (r.getX() + 8, oy + 55, 300, 25); slider (g, st, "QUANTIZE STRENGTH", (float) strength / 100, String (strength) + " %", [this] (float v) { strength = roundToInt (v * 100); }, 1); text (g, "DRAW: CLICK ADDS, DRAG MOVES, RIGHT EDGE STRETCHES, RIGHT CLICK ERASES     CTRL-WHEEL ZOOMS, SHIFT-WHEEL SCROLLS     NOTHING MARKED = ALL NOTES OF THE TRACK", { st.getRight() + 14, oy + 56, 760, 24 }, 11, kSoft);
}
int Desk::hitNote (Point<float> m, bool& right) const
{
    const auto rw = rows(); const int k = rollTop + (int) ((m.y - rollArea.getY()) / rowH), t = p.track() - 1; if (k < 0 || k >= (int) rw.size()) return -1; const auto& ev = p.bank()->seq[(size_t) seqIndex()].events;
    for (int i = (int) ev.size(); --i >= 0;) { const auto& x = ev[(size_t) i]; if (x.track != t || x.note != rw[(size_t) k]) continue; const float a0 = xTick (x.tick), a1 = a0 + jmax (4.0f, (float) (x.length * rollZoom)); if (m.x >= a0 - 1 && m.x <= a1 + 2) { right = m.x > a1 - jmin (7.0f, (a1 - a0) * 0.35f) && a1 - a0 > 8; return i; } } return -1;
}
void Desk::rollMouse (const M& m, bool first)
{
    const int si = seqIndex(), t = p.track() - 1, gr = grid(); const auto rw = rows(); const auto rowNote = [&] (float y) { return rw[(size_t) jlimit (0, (int) rw.size() - 1, rollTop + (int) std::floor ((y - rollArea.getY()) / rowH))]; };
    const auto hear = [&] (int n, int v = 112) { if (! p.stepping && ! (p.engine.running && p.raw ("record") > 0.5f)) strike (t, n, v); };      // looking, not playing: never recorded
    const auto mark = [&] (const std::function<bool (const eps::SeqEvent&, size_t)>& f, bool add) { p.quietBank ([&] (eps::SeqBank& b) { auto& v = b.seq[(size_t) si].events; for (size_t i = 0; i < v.size(); ++i) v[i].sel = v[i].track == t && (f (v[i], i) || (add && v[i].sel)); }); };
    if (first)
    {
        bool right = false; int h = hitNote (m.position, right); sizing = false; marquee = false; grabbed = -1; from = to = m.position;
        if (m.mods.isPopupMenu()) { if (h >= 0) p.editBank ([&] (eps::SeqBank& b) { auto& v = b.seq[(size_t) si].events; v.erase (v.begin() + h); return true; }); hold.drag = [this, si] (const M& q) { bool r2; if (const int k = hitNote (q.position, r2); k >= 0) p.editBank ([&] (eps::SeqBank& b) { auto& v = b.seq[(size_t) si].events; v.erase (v.begin() + k); return true; }); }; return; }
        if (h < 0 && tool == 1) { marquee = true; if (! m.mods.isShiftDown()) mark ([] (auto&, size_t) { return false; }, false); return; }
        if (h < 0)
        {
            const int note = rowNote (m.position.y), tick = jlimit (0, p.bank()->seq[(size_t) si].length() - 1, gr > 1 ? (int) std::floor (tickAt (m.position.x) / gr) * gr : (int) tickAt (m.position.x)); eps::SeqEvent n; n.tick = tick; n.length = jmax (6, gr > 1 ? gr : addedLength); n.track = (uint8_t) t; n.note = (uint8_t) note; n.sel = true;
            p.editBank ([&] (eps::SeqBank& b) { auto& s = b.seq[(size_t) si]; for (auto& x : s.events) x.sel = false; s.events.push_back (n); s.sort(); return true; }); right = sizing = true; h = 0; hear ( note); before = p.bank()->seq[(size_t) si]; grabbed = 0; return;
        }
        const auto hit = p.bank()->seq[(size_t) si].events[(size_t) h]; if (m.mods.isShiftDown()) mark ([h] (auto&, size_t i) { return (int) i == h; }, true); else if (! hit.sel) mark ([h] (auto&, size_t i) { return (int) i == h; }, false);
        sizing = right; grabbed = h; startI = hit.note; before = p.bank()->seq[(size_t) si]; hear ( hit.note, hit.vel); return;
    }
    if (marquee)
    {
        to = m.position; const double a0 = tickAt (jmin (from.x, to.x)), a1 = tickAt (jmax (from.x, to.x)); const int hi = rowNote (jmin (from.y, to.y)), lo = rowNote (jmax (from.y, to.y)); mark ([&] (const eps::SeqEvent& x, size_t) { return x.note >= lo && x.note <= hi && x.tick < a1 && x.tick + x.length > a0; }, false); return;
    }
    if (grabbed < 0) return; const double dx = (m.position.x - from.x) / rollZoom; const int snap = m.mods.isAltDown() || gr < 2 ? 1 : gr, by = (int) std::lround (dx / snap) * snap;
    if (sizing) { p.editBank ([&] (eps::SeqBank& b) { auto s = before; for (auto& x : s.events) if (x.sel && x.track == t) { x.length = jlimit (3, s.length() - x.tick, x.length + by); addedLength = x.length; } if (b.seq[(size_t) si].events.size() == s.events.size() && by == 0) return false; b.seq[(size_t) si] = s; return true; }, "size"); return; }
    const auto idx = [&] (int n) { for (int k = 0; k < (int) rw.size(); ++k) if (rw[(size_t) k] == n) return k; return 0; }; const int dr = idx (rowNote (m.position.y)) - idx (startI);
    p.editBank ([&] (eps::SeqBank& b)
    {
        auto s = before; int lo = 1 << 30, hi = 0; for (auto& x : s.events) if (x.sel && x.track == t) { lo = jmin (lo, x.tick); hi = jmax (hi, x.tick); } const int d = jlimit (-lo, s.length() - 1 - hi, by);
        for (auto& x : s.events) if (x.sel && x.track == t) { x.tick += d; if (d != 0) x.fine = 0; const int k = idx (x.note) + dr; if (k >= 0 && k < (int) rw.size()) x.note = (uint8_t) rw[(size_t) k]; } s.sort(); b.seq[(size_t) si] = s; return true;
    }, "move");
    if (const int n = rowNote (m.position.y); n != heldNote && dr != 0) hear ( n, 90);
}
void Desk::laneMouse (const M& m, R r)
{
    // everything between the last position and this one, so that a quick sweep misses nothing
    const int si = seqIndex(), t = p.track() - 1; const float v = jlimit (0.0f, 1.0f, (r.getBottom() - m.position.y) / r.getHeight()); const bool some = eps::seqedit::anyMarked (p.bank()->seq[(size_t) si], t);
    const bool first = m.getDistanceFromDragStart() == 0; const float x1 = m.position.x, x0 = first ? x1 : to.x, v0 = first ? v : jlimit (0.0f, 1.0f, (r.getBottom() - to.y) / r.getHeight()); to = m.position; const float lo = jmin (x0, x1) - 1, hi = jmax (x0, x1) + 1;
    p.editBank ([&] (eps::SeqBank& b)
    {
        auto& ev = b.seq[(size_t) si].events; int closest = -1; float best = 9; bool any = false; const auto counts = [&] (const eps::SeqEvent& x) { return x.track == t && (! some || x.sel); };
        const auto put = [&] (eps::SeqEvent& x, float q) { if (lane == 0) x.vel = (uint8_t) jlimit (1, 127, roundToInt (q * 127)); else if (lane == 1) x.chance = (uint8_t) roundToInt (q * 100); else x.ratchet = (uint8_t) jlimit (1, 8, roundToInt (q * 8)); any = true; };
        for (auto& x : ev) if (counts (x)) { const float at = xTick (x.tick) + 2; if (at >= lo && at <= hi) put (x, std::abs (x1 - x0) < 1 ? v : v0 + (v - v0) * jlimit (0.0f, 1.0f, (at - x0) / (x1 - x0))); if (const float d = std::abs (at - x1); d < best) { best = d; closest = x.tick; } }
        if (! any && closest >= 0) for (auto& x : ev) if (counts (x) && x.tick == closest) put (x, v);
        return any;
    }, "lane");
}
void Desk::deleteKey() { if (p.page == AsrEditor::sequence) { if (eps::seqedit::anyMarked (p.bank()->seq[(size_t) seqIndex()], p.track() - 1)) op ("ERASED", [] (auto& s, int k) { return eps::seqedit::erase (s, k); }); else p.say ("MARK SOME NOTES FIRST"); } else if (p.page == AsrEditor::chop && isChopped() && ! again) press ("JOIN"); }
void Desk::selectAll() { const int t = p.track() - 1, si = seqIndex(); p.quietBank ([&] (eps::SeqBank& b) { for (auto& x : b.seq[(size_t) si].events) x.sel = x.track == t; }); }
void Desk::copyKey() { clip = eps::seqedit::copy (p.bank()->seq[(size_t) seqIndex()], p.track() - 1); p.say (String ((int) clip.size()) + " NOTES COPIED"); }
void Desk::pasteKey() { const int bar = p.bank()->seq[(size_t) seqIndex()].beats * eps::kPpq, at = (int) std::ceil ((rollTick - 1) / bar) * bar; op ("PASTED AT BAR " + String (at / bar + 1), [&] (auto& s, int k) { return eps::seqedit::paste (s, k, at, clip); }); }
void Desk::nudgeKey (int dx, int dy) { op (dy != 0 ? "TRANSPOSED" : "MOVED", [&] (auto& s, int k) { return dy != 0 ? eps::seqedit::transpose (s, k, dy) : eps::seqedit::nudge (s, k, dx * jmax (1, grid())); }); }

// ================================================================ SONG
void Desk::songPage (G& g, R r)
{
    const auto bank = p.bank(); const int si = seqIndex(); const R l (r.getX(), r.getY(), 530, r.getHeight()); box (g, l, "80 SEQUENCES - CLICK TO CHOOSE, DOUBLE CLICK TO PUT IN THE SONG"); const float cw = (l.getWidth() - 20) / 8, ch = (l.getHeight() - 74) / 10;
    for (int k = 0; k < eps::kSequences; ++k)
    {
        const auto& q = bank->seq[(size_t) k]; const R b (l.getX() + 10 + (float) (k % 8) * cw, l.getY() + 28 + (float) (k / 8) * ch, cw - 4, ch - 4); const bool now = p.engine.running && p.engine.currentSeq == k; g.setColour (k == si ? kBrass.withAlpha (0.30f) : q.events.empty() ? kInk : kPanel2); g.fillRoundedRectangle (b, 3); g.setColour (now ? kGreen : k == si ? kBrass : kEdge); g.drawRoundedRectangle (b.reduced (0.5f), 3, now ? 2.0f : 1.0f); text (g, String (k + 1), b.reduced (5, 2).withHeight (14), 13, q.events.empty() ? kSoft : kText, Justification::centredLeft, 2);
        if (! q.events.empty()) { text (g, String (q.bars) + (q.bars == 1 ? " BAR" : " BARS"), b.reduced (5, 2).withHeight (14), 11, kSoft, Justification::centredRight); for (auto& ev : q.events) { g.setColour (trackColour (ev.track)); g.fillRect (b.getX() + 4 + (b.getWidth() - 8) * (float) ev.tick / (float) q.length(), b.getBottom() - 5 - (float) ev.track * 2.4f, 2.0f, 1.8f); } }
        Zone z; z.r = b; z.name = "SEQ" + String (k + 1); z.click = [this, k] { p.set ("sequence", (float) k + 1); }; z.twice = [this, k] (const M&) { p.editBank ([&] (eps::SeqBank& x) { if (x.song.size() >= 256) return false; x.song.push_back ({ k, 1, 0 }); return true; }); }; zones.push_back (std::move (z));
    }
    const float by = l.getBottom() - 38; button (g, "COPY TO NEXT EMPTY", { l.getX() + 10, by, 160, 28 }, false, [this, si] { int to = -1; const auto k = p.bank(); for (int i = 0; i < eps::kSequences && to < 0; ++i) if (k->seq[(size_t) i].events.empty()) to = i; if (to < 0) { p.say ("ALL SEQUENCES ARE IN USE"); return; } p.editBank ([&] (eps::SeqBank& x) { x.seq[(size_t) to] = x.seq[(size_t) si]; return true; }); p.set ("sequence", (float) to + 1); p.say ("COPIED TO SEQUENCE " + String (to + 1)); }); button (g, "CLEAR THIS SEQUENCE", { l.getX() + 176, by, 160, 28 }, false, [this, si] { p.editBank ([&] (eps::SeqBank& x) { auto& s = x.seq[(size_t) si]; if (s.events.empty()) return false; s.events.clear(); return true; }); }); button (g, "ADD TO SONG", { l.getX() + 342, by, 176, 28 }, false, [this, si] { p.editBank ([&] (eps::SeqBank& x) { if (x.song.size() >= 256) return false; x.song.push_back ({ si, 1, 0 }); return true; }); }, kGreen);

    const R s (l.getRight() + 8, r.getY(), r.getRight() - l.getRight() - 8, r.getHeight()); box (g, s, "SONG"); int bars = 0; for (auto& k : bank->song) bars += k.repeats * bank->seq[(size_t) k.seq].bars; text (g, String ((int) bank->song.size()) + " STEPS, " + String (bars) + " BARS", s.withHeight (24).withTrimmedRight (160), 12, kSoft, Justification::centredRight); toggle (g, "PLAY AS SONG", { s.getRight() - 146, s.getY() + 5, 138, 22 }, "song", kGreen);
    const int rowsN = 15; const float rh = 32, y0 = s.getY() + 54; songScroll = jlimit (0, jmax (0, (int) bank->song.size() - rowsN), songScroll); text (g, "STEP", { s.getX() + 12, s.getY() + 32, 40, 18 }, 11, kSoft); text (g, "SEQUENCE", { s.getX() + 54, s.getY() + 32, 90, 18 }, 11, kSoft); text (g, "TIMES", { s.getX() + 158, s.getY() + 32, 60, 18 }, 11, kSoft); text (g, "TRACKS THAT PLAY", { s.getX() + 232, s.getY() + 32, 140, 18 }, 11, kSoft);
    { Zone z; z.r = s.withTrimmedTop (30); z.wheel = [this] (float d, const M&) { songScroll += d > 0 ? -1 : 1; }; zones.push_back (std::move (z)); }
    for (int k = songScroll; k < (int) bank->song.size() && k < songScroll + rowsN; ++k)
    {
        const auto& st = bank->song[(size_t) k]; const float y = y0 + (float) (k - songScroll) * rh; const bool now = p.engine.running && p.raw ("song") > 0.5f && p.engine.songStep == k; if (now) { g.setColour (kGreen.withAlpha (0.18f)); g.fillRoundedRectangle (s.getX() + 6, y - 2, s.getWidth() - 12, rh - 2, 3); } text (g, String (k + 1), { s.getX() + 14, y, 34, 26 }, 14, now ? kGreen : kText);
        const auto ch2 = [this, k] (const char* key, std::function<void (eps::SongStep&)> f) { p.editBank ([&] (eps::SeqBank& x) { if (k >= (int) x.song.size()) return false; f (x.song[(size_t) k]); return true; }, key); }; number (g, { s.getX() + 52, y, 96, 26 }, "SEQ", String (st.seq + 1), [ch2] (int d) { ch2 ("sseq", [&] (auto& q) { q.seq = jlimit (0, eps::kSequences - 1, q.seq + d); }); }, {}, 6); number (g, { s.getX() + 154, y, 66, 26 }, "x", String (st.repeats), [ch2] (int d) { ch2 ("srep", [&] (auto& q) { q.repeats = jlimit (1, 99, q.repeats + d); }); }, {}, 8);
        for (int t = 0; t < 8; ++t) button (g, String (t + 1), { s.getX() + 230 + (float) t * 23, y + 2, 21, 22 }, (st.mutes >> t & 1) == 0, [ch2, t] { ch2 (nullptr, [t] (auto& q) { q.mutes ^= (uint8_t) (1 << t); }); }, trackColour (t), "SM" + String (k) + "_" + String (t));
        button (g, "^", { s.getX() + 422, y, 28, 26 }, false, [this, k] { p.editBank ([&] (eps::SeqBank& x) { if (k < 1 || k >= (int) x.song.size()) return false; std::swap (x.song[(size_t) k], x.song[(size_t) k - 1]); return true; }); }, kBrass, "UP" + String (k)); button (g, "+", { s.getX() + 453, y, 28, 26 }, false, [this, k] { p.editBank ([&] (eps::SeqBank& x) { if (k >= (int) x.song.size() || x.song.size() >= 256) return false; const auto c = x.song[(size_t) k]; x.song.insert (x.song.begin() + k, c); return true; }); }, kBrass, "DUP" + String (k)); button (g, "x", { s.getX() + 484, y, 28, 26 }, false, [this, k] { p.editBank ([&] (eps::SeqBank& x) { if (k >= (int) x.song.size()) return false; x.song.erase (x.song.begin() + k); return true; }); }, kRed, "DEL" + String (k));
    }
}

// ================================================================ SOUND, EFFECTS, DISK
void Desk::soundPage (G& g, R r)
{
    box (g, r); const auto& pg = edittable::pages(); const int n = (int) pg.size(); soundPageAt = jlimit (0, n - 1, soundPageAt); const float tw = (r.getWidth() - 16) / (float) n; for (int k = 0; k < n; ++k) button (g, pg[(size_t) k].name, { r.getX() + 8 + (float) k * tw, r.getY() + 8, tw - 4, 26 }, soundPageAt == k, [this, k] { soundPageAt = k; }, kBrass, String ("P_") + pg[(size_t) k].name);
    const int t = p.track() - 1; const auto in = p.instrument (t); if (in == nullptr) return; const int sel = p.waveIndex (t); button (g, "<", { r.getX() + 8, r.getY() + 42, 26, 22 }, false, [this, t, sel] { p.selectWave (t, sel - 1); }, kBrass, "wave-"); button (g, ">", { r.getX() + 38, r.getY() + 42, 26, 22 }, false, [this, t, sel] { p.selectWave (t, sel + 1); }, kBrass, "wave+"); const auto* w = p.wave(); if (w == nullptr) return; text (g, "WAVESAMPLE " + String (sel + 1) + " OF " + String ((int) in->ws.size()) + "   " + String (w->name) + "   " + noteName (w->keyLo) + " - " + noteName (w->keyHi), { r.getX() + 74, r.getY() + 42, 600, 22 }, 14);
    button (g, "SET ALL WAVESAMPLES LIKE THIS ONE", { r.getRight() - 290, r.getY() + 42, 282, 22 }, false, [this, t, sel, k = soundPageAt] { p.edit (t, [&] (eps::Instrument& i) { const auto s = i.ws[(size_t) sel]; for (auto& q : i.ws) { if (k < 3) q.env[(size_t) k] = s.env[(size_t) k]; else if (k == 4) { q.filter = s.filter; q.fc1 = s.fc1; q.fc2 = s.fc2; q.fc1Env = s.fc1Env; q.fc2Env = s.fc2Env; q.fc1Kbd = s.fc1Kbd; q.fc2Kbd = s.fc2Kbd; q.fcSrc = s.fcSrc; q.fcAmt = s.fcAmt; q.fc2Src = s.fc2Src; q.fc2Amt = s.fc2Amt; q.parallel = s.parallel; q.reso = s.reso; q.drive = s.drive; } else if (k == 3) { q.pitchEnv = s.pitchEnv; q.pitchLfo = s.pitchLfo; q.pitchSrc = s.pitchSrc; q.pitchAmt = s.pitchAmt; q.pitchRandom = s.pitchRandom; } else if (k == 6) { q.lfoWave = s.lfoWave; q.lfoRate = s.lfoRate; q.lfoDepth = s.lfoDepth; q.lfoDelay = s.lfoDelay; q.lfoSrc = s.lfoSrc; } else if (k == 8) { q.waveMod = s.waveMod; q.waveSrc = s.waveSrc; q.waveAmt = s.waveAmt; q.waveRange = s.waveRange; q.transIndex = s.transIndex; q.mixSrc1 = s.mixSrc1; q.mixSrc2 = s.mixSrc2; q.mixScale = s.mixScale; q.mixShape = s.mixShape; q.noiseRate = s.noiseRate; q.lfoReset = s.lfoReset; } else if (k == 5) { q.volume = s.volume; q.ampSrc = s.ampSrc; q.ampAmt = s.ampAmt; } else return false; } return true; }); p.say ("ALL WAVESAMPLES SET"); }, kBrass, "SETALL");
    const auto& f = pg[(size_t) soundPageAt].fields; const int half = ((int) f.size() + 1) / 2; const float cw = (r.getWidth() - 24) / 2, fh = jmin (44.0f, (r.getHeight() - 84) / (float) jmax (1, half));
    for (int k = 0; k < (int) f.size(); ++k)
    {
        const auto& q = f[(size_t) k]; const int v = q.get (p), hi = q.hi > 100000 && w->wave != nullptr ? (int) w->wave->pcm.size() : q.hi; const R b (r.getX() + 12 + (float) (k / half) * cw, r.getY() + 76 + (float) (k % half) * fh, cw - 14, jmin (34.0f, fh - 4));
        slider (g, b, q.name, (float) (v - q.lo) / (float) jmax (1, hi - q.lo), q.text (v), [this, pgi = soundPageAt, k, lo = q.lo, hi] (float x) { edittable::apply (p, edittable::pages()[(size_t) pgi].fields[(size_t) k], lo + roundToInt (x * (float) (hi - lo))); }, (float) (q.def - q.lo) / (float) jmax (1, hi - q.lo));
        if (hi - q.lo < 40) { Zone z = zones.back(); zones.pop_back(); z.wheel = [this, pgi = soundPageAt, k, v] (float d, const M&) { edittable::apply (p, edittable::pages()[(size_t) pgi].fields[(size_t) k], v + (d > 0 ? 1 : -1)); }; zones.push_back (std::move (z)); }
    }
}
void Desk::effectsPage (G& g, R r)
{
    const int n = p.engine.effectCount(), fx = jlimit (0, n - 1, (int) p.raw ("fx") - 1); const R l (r.getX(), r.getY(), 230, r.getHeight()); box (g, l, p.hasRom() ? "ASR-10 EFFECTS" : "BUILT-IN EFFECTS"); const int vis = 17; fxScroll = jlimit (0, jmax (0, n - vis), fxScroll); { Zone z; z.r = l; z.wheel = [this] (float d, const M&) { fxScroll += d > 0 ? -1 : 1; }; zones.push_back (std::move (z)); }
    for (int k = fxScroll; k < n && k < fxScroll + vis; ++k) button (g, p.effectName (k), { l.getX() + 8, l.getY() + 28 + (float) (k - fxScroll) * 28, l.getWidth() - 16, 25 }, k == fx, [this, k] { p.selectEffect (k, 0); }, kGreen, "FX" + String (k + 1)); toggle (g, "EFFECT ON", { l.getX() + 8, l.getBottom() - 36, 104, 28 }, "fxon", kGreen); button (g, "LOAD FROM DISK", { l.getX() + 116, l.getBottom() - 36, 106, 28 }, false, [this] { e.browse(); });
    const R m (l.getRight() + 8, r.getY(), r.getRight() - l.getRight() - 8, r.getHeight()); box (g, m, p.effectName (fx)); const auto vars = p.variationNames (fx); for (int k = 0; k < vars.size(); ++k) button (g, vars[k], { m.getX() + 10 + (float) k * 208, m.getY() + 28, 202, 26 }, p.variation == k, [this, fx, k] { p.selectEffect (fx, k); }, kBrass, "VAR" + String (k + 1));
    const auto info = p.effectParams (fx); const int cols = info.size() > 34 ? 4 : 3, rowsN = jmax (1, ((int) info.size() + cols - 1) / cols); const float cw = (m.getWidth() - 20) / (float) cols, fh = jmin (40.0f, (m.getHeight() - 124) / (float) rowsN);
    for (int k = 0; k < (int) info.size(); ++k) { const S id = "fx" + String (k + 1); const auto& f = info[(size_t) k]; const float v = p.raw (id); slider (g, { m.getX() + 10 + (float) (k / rowsN) * cw, m.getY() + 64 + (float) (k % rowsN) * fh, cw - 14, jmin (30.0f, fh - 3) }, f.name, v, String (roundToInt ((float) f.lo + v * (float) (f.hi - f.lo))), [this, id] (float x) { p.set (id, x); }, 0.5f); }
    text (g, "WHERE EACH TRACK GOES", { m.getX() + 12, m.getBottom() - 52, 160, 18 }, 12, kSoft); static const char* const bus[] { "DRY", "BUS 1", "BUS 2", "BUS 3" }; for (int t = 0; t < 8; ++t) { const S id = AsrProcessor::tid ("bus", t); button (g, String (t + 1) + "  " + bus[jlimit (0, 3, (int) p.raw (id))], { m.getX() + 10 + (float) t * 103, m.getBottom() - 34, 98, 24 }, p.raw (id) > 0.5f, [this, id] { p.set (id, (float) (((int) p.raw (id) + 1) % 4)); }, trackColour (t), "BUS" + String (t + 1)); }
}
void Desk::diskPage (G& g, R r)
{
    const R l (r.getX(), r.getY(), 660, r.getHeight()); box (g, l, p.diskImage() != nullptr ? "DISK - " + p.diskName : String ("DISK")); const int n = (int) p.diskList.size(), vis = 17; diskScroll = jlimit (0, jmax (0, n - vis * 2), diskScroll); { Zone z; z.r = l; z.wheel = [this] (float d, const M&) { diskScroll += d > 0 ? -4 : 4; }; zones.push_back (std::move (z)); }
    if (n == 0) { text (g, "DROP A FILE ANYWHERE: AUDIO, A FOLDER OF SAMPLES, MIDI,", l.withTrimmedBottom (60), 15, kSoft, Justification::centred); text (g, "OR A SAMPLER DISK (ENSONIQ ASR / EPS, AKAI, E-MU, ROLAND, KURZWEIL)", l.withTrimmedBottom (20), 15, kSoft, Justification::centred); }
    for (int k = diskScroll; k < n && k < diskScroll + vis * 2; ++k) { const auto& it = p.diskList[(size_t) k]; button (g, (it.program ? "" : "~ ") + it.name, { l.getX() + 8 + (float) ((k - diskScroll) / vis) * 323, l.getY() + 28 + (float) ((k - diskScroll) % vis) * 28, 318, 25 }, false, [this, k] { String err; const bool ok = p.loadDiskItem (k, err); e.report (ok, err); }, kGreen, "ITEM" + String (k)); } button (g, "OPEN...", { l.getX() + 8, l.getBottom() - 38, 200, 30 }, true, [this] { e.browse(); }, kGreen, "OPEN"); text (g, "LOADS ON TRACK " + String (p.track()) + (n > vis * 2 ? "   -   WHEEL FOR MORE" : ""), { l.getX() + 220, l.getBottom() - 38, 400, 30 }, 13, kSoft);
    const R u (l.getRight() + 8, r.getY(), r.getRight() - l.getRight() - 8, r.getHeight()); box (g, u, "MY SOUNDS"); static Array<File> mine; static int seen = -1; if (seen != p.revision) { seen = p.revision; mine = AsrProcessor::userFolder().findChildFiles (File::findFiles, false, "*.a10"); mine.sort(); }
    for (int k = 0; k < jmin (16, mine.size()); ++k) button (g, mine[k].getFileNameWithoutExtension(), { u.getX() + 8, u.getY() + 28 + (float) k * 28, u.getWidth() - 16, 25 }, false, [this, f = mine[k]] { String err; const bool ok = p.importFiles ({ f.getFullPathName() }, err); e.report (ok, err); }, kGreen, "MINE" + String (k)); if (mine.isEmpty()) text (g, "SAVED SOUNDS SHOW UP HERE", u, 14, kSoft, Justification::centred);
    button (g, "SAVE TRACK " + String (p.track()), { u.getX() + 8, u.getBottom() - 38, 194, 30 }, true, [this] { String err; const bool ok = p.saveUser (err); e.report (ok, err); }, kGreen, "SAVE"); button (g, "NEW SOUND", { u.getX() + 208, u.getBottom() - 38, u.getWidth() - 216, 30 }, false, [this] { p.newInstrument(); }, kBrass, "NEW");
}
