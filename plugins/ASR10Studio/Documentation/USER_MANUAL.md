# ASR-10 STUDIO: user manual (1.0.0)

A Windows VST3 instrument and standalone app: an Ensoniq ASR-10 with a modern sampling, chopping and sequencing desk.
Independent work, not made or endorsed by Ensoniq.

**HOME** is the instrument itself. The other pages, at the top right, are the editors.
Drag knobs up or down. Shift = fine, double click = default, the mouse wheel works too. One drag is one UNDO.

## Play
**PLAY starts the sequencer, PLAY again stops it.** The space bar does the same. REC records from the next bar (COUNT gives one bar
of clicks first). With SYNC lit the sequencer follows your DAW. The computer keys A W S E D F ... play notes.

## SLOW DOWN
The SLOW DOWN slider slows everything, each track has its own SLOW as well. **TAPE** lowers the pitch along with the speed;
**KEEP PITCH** keeps the notes where they are. The SLOW button on the keyboard is half speed, on and off. It slows sounds and
samples, not the sequencer's tempo.

## SAMPLE
- SAMPLE waits until the input is louder than the threshold, records in stereo, and stops when pressed again. THIS PLUGIN records its own output.
- LENGTH 1, 2, 4 or 8 bars: with the sequencer running, recording starts on the next bar and is exactly that long.
- NEXT KEY OF KIT puts each take on the next key, so a kit is recorded hit by hit.
- Drag across the wave to mark a part, drag the lines for start, end and loop. Commands work on the marked part.
- TIME COMPRESS changes the length, PITCH SHIFT the pitch. FIT TO BPM matches a loop to the song. USE ITS TEMPO does the opposite.

## CHOP
1. AT THE HITS finds the drum hits (SENSITIVITY = how many), IN EQUAL PARTS cuts evenly.
2. Drag the lines, double click to add, right click to remove. Alt = no snapping to zero crossings.
3. CHOP ON THIS TRACK puts each slice on its own key, from C2 up. Slices share one sample and stay editable.
4. AS IT WAS writes the loop back as notes with its own feel. STRAIGHT, BACKWARDS and SHUFFLED are new grooves from the same slices.

Each slice has its own pitch, volume, pan, filter, fade, release, direction and loop.

## SEQUENCE and SONG
- DRAW: click adds, drag moves, the right edge stretches, right click erases. SELECT marks notes with a box.
- The strip below edits VELOCITY, CHANCE (how often a note plays) or REPEATS (rolls, up to 8).
- The buttons work on the marked notes, or on the whole track if nothing is marked.
- STEP REC: every key or chord you play is one step of the GRID. REST and BACK move the step.
- Ctrl+Z, Ctrl+Y, Ctrl+A, Ctrl+C, Ctrl+V, Delete and the arrow keys work here. Ctrl-wheel zooms, Shift-wheel scrolls.
- MIDI IN and MIDI OUT read and write .mid files.
- SONG: 80 sequences. Double click one to add it. Every step has repeats and its own set of playing tracks.

## SOUND
Eleven pages: three envelopes, pitch, two filters, amplifier, LFO, wave, wave modulation with transwaves, layer, track.
Names ending in + are not on the original machine.

## EFFECTS
The effects are the real programs of the Ensoniq signal processor, read from **your** ASR-10 OS disk (image, or a zip in Downloads).
The plugin contains none of them. Use LOAD FROM DISK if they are not found. Without the disk there are simple built-in effects.

## DISK
Drop audio, MIDI or a sampler disk image anywhere on the window: Ensoniq, Akai, Roland, E-mu, Kurzweil.
SAVE writes the selected track's sound to your Documents folder.

## What is measured and what is not
The effect programs are the original code. The filters and the interpolation follow the documented sound chip. The envelope times,
LFO rates and some curves are **estimates** taken from the related EPS-16 PLUS, because the ASR-10's boot ROM was not available.
The hardware's audio tracks are not included.
