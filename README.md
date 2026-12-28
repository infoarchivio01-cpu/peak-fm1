# PEAK for the M-VAVE FM-1

Free custom firmware that turns the M-VAVE FM-1 groovebox into an eight-voice polyphonic synthesizer for techno, dub techno, ambient,
pads and textures, with a step sequencer, MIDI and stereo USB audio into your DAW.

**[Try it in the browser or install it](https://infoarchivio01-cpu.github.io/peak-fm1/)** (Chrome or Edge, over USB)

**[Watch the five-minute tutorial](https://youtu.be/tzzkeiO5TiM)**: installing it, finding your way around, a sound from nothing, a pattern, recording it in Ableton Live

[![An M-VAVE FM-1 in a dark room, lit by its own screen, running PEAK](docs/img/card.png)](https://infoarchivio01-cpu.github.io/peak-fm1/)

- Three oscillators a voice with shape, sync, density, FM and 16 wavetables
- 12 / 24 dB low, band and high pass filter with drive before and after it
- Three envelopes, four LFOs, a 16-slot matrix; velocity and pressure from the keys
- Distortion, chorus, delay, and a reverb with shimmer
- A new patch in six buttons, with a line on the screen that says what every knob does
- A step sequencer that plays any patch: 16 patterns of up to 64 steps with chords, chance, strikes, slides and recorded knob movements; one button takes out a wrong note
- Two sounds at once, four notes each: the sequencer keeps one while the keys play another, or a second track on MIDI channel 2
- Live and step recording from the keys, with a count-in, undo and erase; tap tempo; chords from one key
- A random sound of any category at the press of two buttons, and an edit that comes back if you turn the preset knob by mistake
- Free tuning: each oscillator over ten octaves without steps, off the keys or below hearing if you like
- 254 patches in 21 categories, chords, Detroit, ambient techno and dark techno among them, and 32 of your own; an arpeggiator with 33 rhythms and latch
- Follows clock and plays from USB or the MIDI jack, so it works with a groovebox and no computer
- [Backup](https://infoarchivio01-cpu.github.io/peak-fm1/backup/) of your patches and patterns to a file

**[The complete guide](https://infoarchivio01-cpu.github.io/peak-fm1/guide/)**: every button, page and knob, all 254 sounds, the sequencer, MIDI and Ableton Live ([the same text here](docs/MANUAL.md))

## Status

0.18.2 is a beta. Each section now opens on the page you left it on, instead of its first one; the sound engine is the same as in 0.18.1. It was tested on the same FM-1 on 28 December 2026, driven from a computer: installed over 0.18.1 with the saved patches, patterns and settings still there, the pages of every section, GLO, editing steps, and two sounds at once recorded over USB without a gap.

0.18.1 is 0.18 with an identification number of its own (`FM-1_83…`; the old one could be mistaken for another firmware) and was tested on the same FM-1 on 27 December 2026: installed over 0.18, replaced by Felucca 1.8.6, installed again over Felucca, with the saved patches, patterns and settings still there. It has not been installed straight from the official firmware. 0.18 has been tested on one real FM-1 on 26 December 2026, driven from a computer: two sounds at once (the 36 heaviest pairs of the
heaviest patches, an outside clock, chords held for a minute and a half, the knobs turning on the heaviest pair), GLO, the pedal, recording across a
pattern change, editing and emptying a pattern, the metronome, MIDI and clock, and random handling while it recorded over USB, without a crash or a gap.
With one sound it plays every patch as 0.17 does, sample by sample in the simulator. The [releases](https://github.com/infoarchivio01-cpu/peak-fm1/releases)
list what changed. `app/tests` has the tests.

What to know: two very heavy sounds leave little to spare, and turning knobs on them can cost the quietest note. VEL CURVE on the seven highest keys
and the MIDI jack with a real cable have only been tried in the simulator and an emulator. Hands on the instrument, and other FM-1s, are what it needs next.

## Follow, talk, support

- **News and talk:** [@archivone on Instagram](https://www.instagram.com/archivone/). Write there with questions, ideas or something you made with PEAK.
- **Something does not work:** open an [issue](https://github.com/infoarchivio01-cpu/peak-fm1/issues) and say what you pressed and what happened.
- **Buy me a coffee:** PEAK is free. If it ends up in your music, [a coffee with PayPal](https://www.paypal.com/paypalme/archivone) helps me make new sounds, fixes and updates.

## Credits and licence

By ArchivOne. MPL-2.0. Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) (Hügelton Instruments), both MPL-2.0. The browser demo runs in
[fm1-emu](https://github.com/joakimeriksson/fm1-emu) (Joakim Eriksson, MIT).

Independent, free and open source. Not made, endorsed or supported by M-VAVE or Novation. The voice follows the architecture
published in the Novation Peak user guide; the code, wavetables and patches are original. Install at your own risk.
