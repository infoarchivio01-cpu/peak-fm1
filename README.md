# PEAK for the M-VAVE FM-1

Free firmware that turns the M-VAVE FM-1 into an eight-voice polyphonic synthesizer for ambient, pads, textures and techno,
with stereo USB audio into your DAW.

**[Try it in the browser or install it](https://infoarchivio01-cpu.github.io/peak-fm1/)** (Chrome or Edge, over USB)

![PEAK's home screen: the patch name, the active voices, the ridges of the sound and four macro knobs](docs/img/screen-home.png)

- Three oscillators a voice with shape, sync, density, FM and 16 wavetables
- 12 / 24 dB low, band and high pass filter with drive before and after it
- Three envelopes, four LFOs, a 16-slot matrix; velocity and pressure from the keys
- Distortion, chorus, delay, and a reverb with shimmer
- A new patch in six buttons, with a line on the screen that says what every knob does
- A step sequencer that plays any patch: 16 patterns of up to 64 steps with chords, chance, strikes, slides and recorded knob movements; one button takes out a wrong note
- Live and step recording from the keys, with a count-in, undo and erase; tap tempo; chords from one key
- A random sound of any category at the press of two buttons, and an edit that comes back if you turn the preset knob by mistake
- Free tuning: each oscillator over ten octaves without steps, off the keys or below hearing if you like
- 214 patches in 19 categories, Detroit and ambient techno among them, and 32 of your own; an arpeggiator with 33 rhythms and latch
- Follows clock and plays from USB or the MIDI jack, so it works with a groovebox and no computer
- [Backup](https://infoarchivio01-cpu.github.io/peak-fm1/backup/) of your patches and patterns to a file

[Manual](docs/MANUAL.md)

## Status

0.15 is a beta. It has been tested on one real FM-1 on 24 December 2026, driven from a computer: the forty new patches with eight notes each,
GLO, the arpeggiator and LATCH under held keys, editing and emptying a pattern, the metronome, MIDI and clock from 60 to 174 BPM, and a minute of
random handling while it recorded over USB, without a crash or a gap. The other patches, step recording and saving were last tested there in 0.12.
The whole code was reviewed for 0.15; [the release](https://github.com/infoarchivio01-cpu/peak-fm1/releases/tag/v0.15) lists what was fixed. `app/tests` has the tests.
Hands on the instrument, and other FM-1s, are what it needs next.

Known: VEL CURVE does nothing on the seven highest keys; a note played just before one pattern follows another is recorded in the first; a sustain
pedal held across a patch change has to be pressed again.

## Credits and licence

By ArchivOne. MPL-2.0. Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) (Hügelton Instruments), both MPL-2.0. The browser demo runs in
[fm1-emu](https://github.com/joakimeriksson/fm1-emu) (Joakim Eriksson, MIT).

Independent and non-commercial. Not made, endorsed or supported by M-VAVE or Novation. The voice follows the architecture
published in the Novation Peak user guide; the code, wavetables and patches are original. Install at your own risk.
