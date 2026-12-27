#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "NativePopups.h"

struct Fonts;
class Desk;
class AsrEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit AsrEditor (AsrProcessor&); ~AsrEditor() override;
    void paint (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override; bool keyStateChanged (bool) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; } void filesDropped (const juce::StringArray&, int, int) override;

    enum Page { sample, chop, sequence, song, sound, effects, disk, home, pages };
    void showPage (int); void browse(); void soundMenu(); void saveMidi(); void report (bool ok, const juce::String& error);
    AsrProcessor& proc; juce::SharedResourcePointer<Fonts> fonts; std::unique_ptr<Desk> desk;
private:
    std::unique_ptr<nativepopups::OwnedFileChooser> chooser; std::array<int, 128> typed {}; std::array<int, 128> typedTrack {};
    void timerCallback() override;
};
