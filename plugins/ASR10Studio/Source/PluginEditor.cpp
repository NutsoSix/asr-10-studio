#include "Desk.h"
#include "Asr10Assets.h"
using namespace juce;

Fonts::Fonts()
{
    bold = Typeface::createSystemTypefaceFor (Asr10Assets::ChakraPetchBold_ttf, Asr10Assets::ChakraPetchBold_ttfSize); semi = Typeface::createSystemTypefaceFor (Asr10Assets::ChakraPetchSemiBold_ttf, Asr10Assets::ChakraPetchSemiBold_ttfSize); term = Typeface::createSystemTypefaceFor (Asr10Assets::VT323Regular_ttf, Asr10Assets::VT323Regular_ttfSize);
    const auto img = [] (const char* d, int n) { return ImageFileFormat::loadFrom (d, (size_t) n); }; face = img (Asr10Assets::face_jpg, Asr10Assets::face_jpgSize); page = img (Asr10Assets::page_jpg, Asr10Assets::page_jpgSize); hit = img (Asr10Assets::hit_png, Asr10Assets::hit_pngSize).convertedToFormat (Image::RGB);
        const auto own = img (Asr10Assets::owner_png, Asr10Assets::owner_pngSize).convertedToFormat (Image::RGB); const Image st[3] { img (Asr10Assets::keys1_jpg, Asr10Assets::keys1_jpgSize).convertedToFormat (Image::RGB), img (Asr10Assets::keys2_jpg, Asr10Assets::keys2_jpgSize).convertedToFormat (Image::RGB), img (Asr10Assets::keys3_jpg, Asr10Assets::keys3_jpgSize).convertedToFormat (Image::RGB) };
        std::array<juce::Rectangle<int>, 62> box; std::array<int, 62> from {}; const Image::BitmapData o (own, Image::BitmapData::readOnly);
        const auto who = [&] (int c, int x, int y) { const auto* p = (const PixelRGB*) o.getPixelPointer (x, y); return c == 0 ? p->getRed() : c == 1 ? p->getGreen() : p->getBlue(); };
        for (int c = 0; c < 3; ++c) for (int y = 0; y < own.getHeight(); ++y) for (int x = 0; x < own.getWidth(); ++x) if (const int k = who (c, x, y); k > 0 && k < 62) { const juce::Rectangle<int> r (x, y, 1, 1); box[(size_t) k] = box[(size_t) k].isEmpty() ? r : box[(size_t) k].getUnion (r); from[(size_t) k] = c; }
        for (size_t k = 1; k < 62; ++k)
        {
            if (box[k].isEmpty()) continue; key[k] = Image (Image::ARGB, box[k].getWidth(), box[k].getHeight(), true); keyAt[k] = box[k].getPosition(); const Image::BitmapData s (st[from[k]], Image::BitmapData::readOnly); Image::BitmapData d (key[k], Image::BitmapData::writeOnly);
            for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) if (who (from[k], x + keyAt[k].x, y + keyAt[k].y) == (int) k) { const auto* p = (const PixelRGB*) s.getPixelPointer (x + keyAt[k].x, y + keyAt[k].y); ((PixelARGB*) d.getPixelPointer (x, y))->setARGB (255, p->getRed(), p->getGreen(), p->getBlue()); }
        }
}
AsrEditor::AsrEditor (AsrProcessor& q) : AudioProcessorEditor (q), proc (q)
{
    desk = std::make_unique<Desk> (*this); addAndMakeVisible (*desk); setWantsKeyboardFocus (true); typed.fill (-1); setOpaque (true); desk->setOpaque (true);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio (Desk::kW / Desk::kH); getConstrainer()->setSizeLimits (900, 552, 2688, 1648); setSize (jmax (900, proc.editorW), roundToInt ((float) jmax (900, proc.editorW) * Desk::kH / Desk::kW)); startTimerHz (30);
}
AsrEditor::~AsrEditor() { stopTimer(); for (size_t i = 0; i < typed.size(); ++i) if (typed[i] >= 0) proc.engine.uiNote (typedTrack[i], typed[i], 0); }
void AsrEditor::paint (Graphics& g) { g.fillAll (Colour (0xff15161a)); }
void AsrEditor::resized() { proc.editorW = getWidth(); desk->setBounds (0, 0, (int) Desk::kW, (int) Desk::kH); desk->setTransform (AffineTransform::scale ((float) getWidth() / Desk::kW)); }
void AsrEditor::timerCallback() { desk->tick(); }
void AsrEditor::showPage (int n) { proc.page = jlimit (0, pages - 1, n); desk->repaint(); }
void AsrEditor::report (bool ok, const String& error) { if (! ok && error.isNotEmpty()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "ASR-10 STUDIO", error, "OK", this); desk->repaint(); }
void AsrEditor::filesDropped (const StringArray& f, int, int) { String err; const bool ok = proc.importFiles (f, err); report (ok, err); }
void AsrEditor::browse()
{
    if (chooser != nullptr && chooser->bringToFront()) return; chooser = std::make_unique<nativepopups::OwnedFileChooser> ("Open audio, a MIDI file, a sampler disk image or an ASR-10 effects disk", File(), "*");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [sp = SafePointer<AsrEditor> (this)] (const FileChooser& c) { if (sp == nullptr) return; StringArray f; for (auto& r : c.getResults()) f.add (r.getFullPathName()); if (f.isEmpty()) return; String err; const bool ok = sp->proc.importFiles (f, err); sp->report (ok, err); });
}
void AsrEditor::saveMidi()
{
    if (chooser != nullptr && chooser->bringToFront()) return; const int si = (int) proc.raw ("sequence") - 1; chooser = std::make_unique<nativepopups::OwnedFileChooser> ("Save this sequence as a MIDI file", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("SEQUENCE " + String (si + 1) + ".mid"), "*.mid");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [sp = SafePointer<AsrEditor> (this), si] (const FileChooser& c) { const auto f = c.getResult(); if (sp == nullptr || f == File()) return; const auto t = f.withFileExtension ("mid"); const bool ok = eps::saveMidi (sp->proc.bank()->seq[(size_t) si], sp->proc.raw ("tempo"), t); if (ok) sp->proc.say ("SAVED " + t.getFileName()); sp->report (ok, "Could not write " + t.getFullPathName()); });
}
void AsrEditor::soundMenu()
{
    PopupMenu m; const auto& n = eps::factoryNames(); for (int i = 0; i < (int) n.size(); ++i) m.addItem (i + 1, String (n[(size_t) i]), true, proc.instrument (proc.track() - 1) != nullptr && proc.instrument (proc.track() - 1)->source == n[(size_t) i]);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [sp = SafePointer<AsrEditor> (this)] (int r) { if (sp != nullptr && r > 0) sp->proc.loadFactory (sp->proc.track() - 1, String (eps::factoryNames()[(size_t) r - 1])); });
}
bool AsrEditor::keyPressed (const KeyPress& k)
{
    const bool cmd = k.getModifiers().isCommandDown(), shift = k.getModifiers().isShiftDown(); const int c = k.getKeyCode();
    if (k == KeyPress::spaceKey) { proc.playButton(); return true; }
    if (cmd && (c == 'Z' || c == 'z')) { shift ? proc.redo() : proc.undo(); return true; } if (cmd && (c == 'Y' || c == 'y')) { proc.redo(); return true; }
    if (proc.page == sequence)
    {
        if (cmd && (c == 'A' || c == 'a')) { desk->selectAll(); return true; } if (cmd && (c == 'C' || c == 'c')) { desk->copyKey(); return true; } if (cmd && (c == 'V' || c == 'v')) { desk->pasteKey(); return true; }
        if (c == KeyPress::leftKey) { desk->nudgeKey (-1, 0); return true; } if (c == KeyPress::rightKey) { desk->nudgeKey (1, 0); return true; } if (c == KeyPress::upKey) { desk->nudgeKey (0, shift ? 12 : 1); return true; } if (c == KeyPress::downKey) { desk->nudgeKey (0, shift ? -12 : -1); return true; }
    }
    if (c == KeyPress::deleteKey || c == KeyPress::backspaceKey) { desk->deleteKey(); return true; }
    return ! cmd && String ("AWSEDFTGYHUJKOLP").containsChar ((juce_wchar) CharacterFunctions::toUpperCase ((juce_wchar) c));
}
bool AsrEditor::keyStateChanged (bool)
{
    static const int keys[] { 'A', 'W', 'S', 'E', 'D', 'F', 'T', 'G', 'Y', 'H', 'U', 'J', 'K', 'O', 'L', 'P' }; bool any = false; const auto in = proc.instrument (proc.track() - 1); const int base = in != nullptr && in->kit ? 36 : 60;
    for (size_t i = 0; i < std::size (keys); ++i) { const bool d = KeyPress::isKeyCurrentlyDown (keys[i]) && ! ModifierKeys::currentModifiers.isCommandDown(); auto& t = typed[i]; if (d && t < 0) { t = base + (int) i; typedTrack[i] = proc.track() - 1; proc.engine.uiNote (typedTrack[i], t, 100); any = true; } else if (! d && t >= 0) { proc.engine.uiNote (typedTrack[i], t, 0); t = -1; any = true; } }
    return any;
}
