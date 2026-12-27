// Getting sounds in and out: factory sounds, audio files, sampler disk images, saved instruments.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Factory.h"
#include "SampleEdit.h"
#include "SeqEdit.h"
#include "disk/DiskImage.h"

namespace eps
{
using InstPtr = std::shared_ptr<const Instrument>;

InstPtr factoryInstrument (const std::string& name);             // made once, then shared by every copy of the plugin
void warmFactory (const std::vector<std::string>& names);         // several at once, in parallel

juce::MemoryBlock saveInstrument (const Instrument&);
std::shared_ptr<Instrument> loadInstrument (const void*, size_t);
juce::MemoryBlock saveBank (const SeqBank&);
std::shared_ptr<SeqBank> loadBank (const void*, size_t);

std::shared_ptr<Instrument> importAudio (const juce::File&, juce::String& error);
std::shared_ptr<Instrument> importKit (const juce::Array<juce::File>&, juce::String& error);      // one file per key from C2 up
struct DiskItem { bool program = false; juce::String id, name; };
std::vector<DiskItem> diskItems (const disk::Image&);
std::shared_ptr<Instrument> importDisk (const disk::Image&, const DiskItem&, juce::String& error);

// sequences to and from standard MIDI files (96 ticks a quarter; one MIDI channel per track)
bool saveMidi (const Sequence&, double bpm, const juce::File&);
bool loadMidi (const juce::File&, Sequence&, int onlyTrack, juce::String& error);      // onlyTrack -1: channels 1-8 to tracks 1-8

// what an ASR-10 disk image (or a zip with one) holds as raw files: the effects are among them
std::vector<std::vector<uint8_t>> diskFiles (const juce::File&);
}
