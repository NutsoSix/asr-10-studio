# ASR-10 STUDIO

[![CI](https://github.com/NutsoSix/asr-10-studio/actions/workflows/ci.yml/badge.svg)](https://github.com/NutsoSix/asr-10-studio/actions/workflows/ci.yml)

An emulation of the Ensoniq ASR-10 sampling workstation for Windows, with a modern chop editor and sequencer: VST3 instrument
and standalone app with ASIO. Independent work, not affiliated with or endorsed by Ensoniq or its successors.

![ASR-10 STUDIO](docs/screenshot.png)

## Download
Get **ASR10Studio-1.0.0-Windows-Setup.exe** from the [latest release](https://github.com/NutsoSix/asr-10-studio/releases/latest).
Windows 10/11 x64. A portable zip and the full source are on the same page.

## What it does
- **Sampling** in stereo from the input or from the plugin itself, freely or exactly 1 to 8 bars long. Time compress, pitch shift,
  rate convert, loop search, splice, normalise and more, with undo.
- **Chopping** at the drum hits or in equal parts. Every slice sits on its own key with its own settings, and one button turns
  the slices back into a pattern.
- **Sequencing** on 8 tracks: 80 sequences, piano roll, step recording, chance and repeats per note, song page, MIDI files.
- **Slow Down** for the whole machine or per track, like tape or with the pitch kept.
- Two filters per voice, three envelopes, transwaves and wave modulation.
- The original effect programs, run from **your own** ASR-10 OS disk. **They are not included** and not needed: without the disk
  you get simple built-in effects.
- Opens WAV, AIFF, FLAC, OGG and MP3, and Ensoniq, Akai, Roland, E-mu and Kurzweil disk images.

![Chop editor](docs/chop.png)

## How close is it?
The effect programs are the original code. The filters follow the documented sound chip. Envelope times, LFO rates and some curves are
**estimates** based on the related EPS-16 PLUS, **not measured against an ASR-10**. The hardware's audio tracks are not included.
Corrections from ASR-10 owners are welcome in the issues.

[User manual](plugins/ASR10Studio/Documentation/USER_MANUAL.md) · [Build from source](BUILD.md) · [Changelog](CHANGELOG.md)

## License
GNU AGPLv3, see [LICENSE](LICENSE). Third-party notices: [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
Ensoniq and ASR-10 are trademarks of their owners, used here only to say what is emulated.
