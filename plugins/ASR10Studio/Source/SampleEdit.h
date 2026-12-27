// The COMMAND page: editing sample memory, and chopping it. Works on both sides of a stereo sample.
#pragma once
#include "Model.h"

namespace eps
{
enum class Edit { normalize, gain, removeDc, reverse, truncate, trimSilence, cut, silence, fadeIn, fadeOut, crossfade, autoLoop, toMono, bits12, rateConvert, timeStretch, pitchShift };
// amount: gain in dB; rateConvert in Hz; timeStretch as new length / old (0.25..4); pitchShift in semitones (-24..24).
// Works on start..end. False when there is nothing to do; the wavesample is untouched then.
bool applyEdit (WaveSample&, Edit, double amount = 0);
int zeroNear (const Wave&, int at, int range);            // the closest place to cut without a click

// ---- chopping. Slices are wavesamples that share one wave: nothing is copied, everything stays editable. ----
std::vector<int> findSlices (const Wave&, int start, int end, double sensitivity);      // 0..1; the first is always start
std::vector<int> gridSlices (const Wave&, int start, int end, int parts);
std::shared_ptr<Instrument> chop (const WaveSample& source, const std::string& name, const std::vector<int>& at, int firstKey = 36);
bool sliceMove (Instrument&, int slice, int newStart);     // the slice before gives or takes what this one takes or gives
bool sliceSplit (Instrument&, int slice, int at);          // the new half goes on the next free key, so patterns stay right
bool sliceMerge (Instrument&, int slice);                  // into the one before it
void sliceRenumber (Instrument&);                          // keys in the order of the sample
int sliceBefore (const Instrument&, int slice);            // the neighbour in the same wave, or -1

double loopBars (double seconds, double nearBpm, int beats = 4);           // how many bars a loop most likely has
enum class SliceOrder { original, straight, reversed, shuffled };
bool slicesToSequence (const Instrument&, Sequence&, int track, int bars, SliceOrder, int grid, uint32_t seed);      // replaces the track's notes, sets the length
}
