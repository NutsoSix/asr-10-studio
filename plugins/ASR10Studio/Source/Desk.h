// Everything on the screen. It is drawn in one go, and whatever is drawn registers what the mouse
// does there; nothing else keeps track of positions.
#pragma once
#include "PluginEditor.h"
#include "EditTable.h"
#include "Layout.h"

struct Fonts
{
    juce::Typeface::Ptr bold, semi, term; juce::Image face, page, hit; std::array<juce::Image, 62> key; std::array<juce::Point<int>, 62> keyAt; Fonts();      // and the pictures: shared by every open window
    juce::Font f (float size, int w = 1) const { return juce::Font (juce::FontOptions (w == 2 ? bold : w == 1 ? semi : term).withHeight (size)); }
};

class Desk final : public juce::Component
{
public:
    static constexpr float kW = lay::width, kH = lay::height; using R = juce::Rectangle<float>; using G = juce::Graphics; using M = juce::MouseEvent; using S = juce::String;
    explicit Desk (AsrEditor&);
    void paint (G&) override; void mouseDown (const M&) override; void mouseDrag (const M&) override; void mouseUp (const M&) override; void mouseDoubleClick (const M&) override; void mouseWheelMove (const M&, const juce::MouseWheelDetails&) override;
    void tick(); void deleteKey(); void selectAll(); void copyKey(); void pasteKey(); void nudgeKey (int dx, int dy);
    bool press (const S& name);                   // a button by its name, as if clicked (tests)
    juce::StringArray names() const { juce::StringArray a; for (auto& z : zones) if (z.click) a.add (z.name); return a; }
    int tool = 0;                                  // sequence page: 0 draw, 1 select

private:
    struct Zone { R r; S name; std::function<void()> click; std::function<void (const M&)> down, drag; std::function<void (float, const M&)> wheel; std::function<void (const M&)> twice; std::function<void()> up; };
    AsrEditor& e; AsrProcessor& p; Fonts& a; std::vector<Zone> zones; Zone hold; bool holding = false; int seenRevision = -1, frames = 0; juce::uint32 seenMessage = 0;
    float startV = 0; int startI = 0, grabbed = -1, heldNote = -1, heldTrack = 0; double startD = 0;

    // ---- pieces ----
    void text (G&, const S&, R, float size = 13, juce::Colour = juce::Colour (0xffe8e2d2), juce::Justification = juce::Justification::centredLeft, int w = 1);
    void box (G&, R, const S& title = {}); R screen (G&, R);
    void button (G&, const S&, R, bool on, std::function<void()>, juce::Colour = juce::Colour (0xffd9b45a), const S& name = {});
    void slider (G&, R, const S& label, float v, const S& value, std::function<void (float)>, float reset);
    void knobParam (G&, R, const S& label, const S& id);
    void number (G&, R, const S& label, const S& value, std::function<void (int)> move, std::function<void()> twice = {}, float perStep = 5);      // drag or wheel by steps
    void toggle (G& g, const S& label, R r, const S& id, juce::Colour c = juce::Colour (0xffd9b45a)) { button (g, label, r, p.raw (id) > 0.5f, [this, id] { p.set (id, p.raw (id) > 0.5f ? 0.0f : 1.0f); }, c); }
    void menu (const juce::StringArray&, std::function<void (int)>);
    void strike (int track, int note, int vel = 112); void letGo();
    juce::Colour trackColour (int t) const;

    // ---- the pictures ----
    juce::Image back; int backPage = -1; float phys = 1; juce::Point<float> origin; void backdrop (G&); M local (const M&) const; void shifted (G&, float dx, float dy, const std::function<void()>&);
    // ---- the front (Home.cpp) ----
    void knob (G&, const char* id, const S& label, float v, const S& value, std::function<void (float)>, float reset, bool centre); void fieldKnob (G&, const char* id, const S& label, int page, const char* name); void fader (G&, const char* id, const S& label, int page, const char* name);
    void header (G&); void homePage (G&); void spectrum (G&, R); void instrumentPanel (G&); int fieldAt = 1, listScroll = 0, gridBar = 0; float bend = 0, modWheel = 0; bool painting = false; const eps::Wave* specOf = nullptr; int specA = 0, specB = 0; std::vector<float> spec; juce::Image specImage;
    // ---- the fixed parts ----
    void top (G&); void tracks (G&, R); void keyboard (G&, R);
    // ---- pages ----
    void samplePage (G&, R); void chopPage (G&, R); void sequencePage (G&, R); void songPage (G&, R); void soundPage (G&, R); void effectsPage (G&, R); void diskPage (G&, R);

    // waveform view, shared by SAMPLE and CHOP
    double viewA = 0, viewB = 0; const eps::Wave* viewOf = nullptr;
    void waveEditor (G&, R); void lookAt (const eps::WaveSample*); void wave (G&, R, const eps::Wave&, juce::Colour); float xOf (R r, double s) const { return r.getX() + (float) ((s - viewA) / juce::jmax (1.0, viewB - viewA)) * r.getWidth(); } double sAt (R r, float x) const { return viewA + (x - r.getX()) / r.getWidth() * (viewB - viewA); }
    void zoomBar (G&, R, const eps::Wave&); void waveWheel (R, float, const M&, int length);
    double timeRatio = 1.0; int pitchBy = 0, rateTo = 0, gainBy = 6;

    // chop
    bool bySound = true, again = false; double sensitivity = 0.5; int parts = 16, chopBars = 0, chopGrid = 24; std::vector<int> cuts; const eps::Wave* cutsOf = nullptr; int cutsA = 0, cutsB = 0; bool cutsDirty = true;
    bool isChopped() const; eps::WaveSample chopSource() const; void findCuts();

    // sequence
    double rollTick = 0, rollZoom = 0; int rollTop = 84, lane = 0, gridIndex = 3, strength = 100; bool fold = false, marquee = false, sizing = false; R rollArea; float rowH = 14; juce::Point<float> from, to; eps::Sequence before; std::vector<eps::SeqEvent> clip; int seqSeen = -1, addedLength = 24;
    std::vector<int> rows() const; int grid() const; void rollMouse (const M&, bool first); void laneMouse (const M&, R); int hitNote (juce::Point<float>, bool& right) const; void op (const S&, const std::function<bool (eps::Sequence&, int)>&);
    float xTick (double t) const { return rollArea.getX() + (float) ((t - rollTick) * rollZoom); } double tickAt (float x) const { return rollTick + (x - rollArea.getX()) / rollZoom; }
    int seqIndex() const { return (int) p.raw ("sequence") - 1; }

    int soundPageAt = 4, fxScroll = 0, diskScroll = 0, songScroll = 0, keyLow = 36;
};
