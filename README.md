# Momentum-PD

Momentum with a phase distortion engine, after the Casio CZ-101/1000, in place of the
subtractive one. It plays CZ tones: the parameters have the CZ's ranges, and CZ tone dumps load
from `.syx` files on the SD card or over USB MIDI SysEx. It's the same hardware and the same
interface: patches, banks, performances, the arpeggiator, the sequencer, the ensemble and reverb,
MIDI and settings all work as on Momentum.

**Version 1.00.** It runs on a Momentum (Teensy MicroMod). 16 notes of a two line tone use 35%
CPU (the engine 28%), with the longest audio block 417 µs of the 1451 µs available. What's
still to be checked on the hardware is in [TESTING.md](TESTING.md).

## Installing

The firmware is `MomentumPD_V1.00.hex` on the
[release page](https://github.com/Electrotechnique/Momentum-PD/releases/latest).

- **From your browser:** the [web flasher](https://electrotechnique.cc/flash/?synth=momentum&fw=pd)
  installs Momentum-PD in Chrome, Edge or Opera on a computer, with nothing to install, whatever
  firmware Momentum has now.
- **With the Teensy Loader:** open the [Teensy Loader](https://www.pjrc.com/teensy/loader.html),
  **File > Open HEX File**, choose the `.hex` file, and press the program button on the Teensy.
- **From the SD card**, once Momentum-PD is installed: copy a new `.hex` file to the root of the
  card, switch on, and choose **Update**. Settings are kept.

## Licence

GPLv3 (see LICENSE): the sequencer code comes from MicroDexed, which is GPLv3. It can be built
and sold, including commercially, provided the source is made available under the same licence.

Based on the [Momentum](https://github.com/ElectroTechnique/Momentum) V2.00 firmware (MIT), by
way of Momentum-Dexed. The hardware, build guide and 3D models are in the Momentum repository.

The magazine tones in `SDCard/SYX` are from [Mu:zines](https://www.muzines.co.uk), which
archives 1980s UK music magazines; the patches belong to their authors.

CZ, CZ-101, CZ-1000 and CZ-1 are Casio's names, used here only to say what the tones are
compatible with. The engine is written from the published descriptions of phase distortion and
the CZ tone data format, not from Casio's code or ROMs.

## Building

Open this repository in PlatformIO, or from its root:

```
pio run
```

The engine also builds on a computer, for tests that need no hardware (g++):

```
cd test/host
./run.sh                      # checks the engine; add .syx files to check their tones too
./pd_test bank ../../SDCard/Bank1 out/bank.wav   # checks the starter bank, and renders it
```

## SD card

To set up a card with the starter patches:

1. Get this repository's files: on GitHub, **Code > Download ZIP**, and unzip it (or clone it).
2. Format the micro SD card as **FAT32**. Windows formats cards of up to 32 GB as FAT32.
3. Copy everything **inside** the `SDCard` folder to the root of the card (not the `SDCard`
   folder itself). The card then has:
   - `Bank1`: 16 starter patches (brass, basses, leads, strings, keys, bells, pads, effects)
   - `Banknames`: the names of the 8 banks, Bank 1 to Bank 8 (rename them on the Edit Banks page)
   - `SYX`: 35 CZ tones printed in 1980s music magazines, to play with the tone browser or
     import. Add your own CZ `.syx` files here
4. Put the card in Momentum and switch on. Momentum makes the other folders (Bank2 to Bank8,
   Sequences, Performances) when it starts.

A blank card works too: Momentum makes all the folders, with the init tone in Bank1, and names
the banks Strings, Basses, Keys, FX, User 1 to User 4.

The starter patches are designed for this repository (`tools/make_bank.py` makes them). The
tones in `SYX` are patches printed in UK music magazines in the 1980s, as
SysEx from the [Mu:zines](https://www.muzines.co.uk) magazine archive. Their names are the
files' names.

## Pages

The buttons keep their positions. Press for the next page of an area, hold for the same
secondary functions as Momentum (Perfm, Arp, Seq, MIDI, Settings).

| Button | Pages | Encoders (TL, TR, BL, BR) |
|---|---|---|
| Osc → **DCO** | 1 Waves | Line, Wave 1, Wave 2, Octave |
| | 2 Pitch Env | Line, Step, Rate, Level |
| | 3 Pitch Env | Line, -, Sustain, End |
| Osc Mod → **Lines** | 1 Lines | Line Select, Modulation, -, Line 1 Out |
| | 2 Detune | Detune (+/-), Octave, Note, Fine |
| Filter → **DCW** | 1 Timbre Env | Line, Step, Rate, Level |
| | 2 Timbre Env | Line, Key Follow, Sustain, End |
| Filter Mod → **Vib / Ctrl** | 1 Vibrato | Wave, Delay, Rate, Depth |
| | 2 Bend & Portamento | Bend Range, Mono, Portamento, - |
| | 3 Wheel & Aftertouch | Wheel Range, Wheel Dest, AT Range, AT Dest |
| Amp → **DCA** | 1 Amp Env | Line, Step, Rate, Level |
| | 2 Amp Env | Line, Key Follow, Sustain, End |
| | 3 Velocity | Vel Amp, Vel Timbre, -, - |
| FX | as Momentum | as Momentum |

On the line pages the top left encoder selects line 1 or 2, and the page stays the same, so the
lines can be compared. The title is grey when the line select doesn't play that line (line 2
with 1 or 1+1'). Envelopes are edited a step at a time, as on a CZ: Step selects 1 to the end
step, Rate and Level set it. The drawing shows the steps, the selected one yellow, and the
sustain step with **S** and a grey hold. Pushing an encoder sets the parameter to a default.

- **Waves**: the 8 CZ waves (1 Saw, 2 Square, 3 Pulse, 4 Double Sine, 5 Saw-Pulse, 6 Reso Saw,
  7 Reso Triangle, 8 Reso Trapezoid). With Wave 2 on, the line plays wave 1 and wave 2 a cycle
  each, as a CZ. Two resonance waves on a line share one window, as on a CZ. Waves only a SysEx
  dump can set show as "SysEx" and play as the CZ plays them.
- **Lines**: 1, 2, 1+1' (line 1 twice, the second detuned), 1+2' (line 2 detuned). Modulation
  (Ring or Noise) acts on the second line; Line 1 Out Muted leaves only the modulated line.
- **Timbre Env** page 1 also draws the waves at the level of the selected step.
- **Wheel Dest / AT Dest**: Vibrato, Timbre (adds to the DCW), Tremolo, or any of them together.
- **Velocity**: a CZ-101 has none; 0-9 for the amplitude and the timbre. Saved with the patch.

The main page shows the line select and the waves of the lines played (top right). The voice
grid shows the 16 voices: blue while a key or the sustain pedal holds the note, dark blue while
it fades out in its release.

The performance encoders can be given vibrato rate, depth, delay and wave, detune fine and
note, octave, line select, modulation, wheel and aftertouch range, velocity and portamento.

## Patches

Patches are saved in the bank folders as on Momentum. A patch holds the tone (133 bytes, as
hex) and Momentum's settings: effects, controllers, velocity. Patches from the subtractive
Momentum or Momentum-Dexed load as the init tone, with their name and effects.

A CZ tone from outside (an imported or browsed `.syx` file, or SysEx) has no place for
Momentum's settings: it gets the effects of the patch that was playing, and the defaults for
the rest (controllers, velocity off).

## CZ .syx files

`.syx` files go in the `SYX` folder of the SD card. A file holds one or more tone dumps:
CZ-101/1000/3000/5000 dumps (264 bytes a tone) or CZ-1 dumps (296 bytes a tone, with a
name). A tone takes its CZ-1 name if it has one (other than "init"), or else the file's name,
numbered when the file holds several.

On the Edit Banks page (from Save), push **CZ .syx**:

- **Bank** (bottom left): the bank to import into
- **Import File** (bottom right): turn to choose a file, push to add its tones to the bank as
  new patches. A box shows the progress while they are saved, then the first new one plays
- **Cancel** (top right)

## Tone browser

The tones in the `SYX` folder can be played without importing them. On the Recall page, push
**CZ Tones** (top left):

- **File** (bottom left): the .syx file
- **Tone** (bottom right): the tone. It plays once the encoder stops, so play the keyboard
  while turning. Push to keep the tone and go back to the main page (unsaved)
- **Save** (top left), or the Save button: save the tone as a patch, choosing the bank, slot
  and name as usual
- **Cancel** (top right): back to the patch that was playing

## SysEx over USB

A CZ tone dump received over USB MIDI (the USB-C port or the USB host port) becomes the current
tone, keeping the effects; its name shows for a moment. Save it to keep it. Both the CZ-101/1000
format and the CZ-1 format load.

Only complete dump messages are read, as a librarian or a `.syx` file player sends them. The
CZ's own transfer, where the two sides answer each other, isn't done: Momentum can't ask a CZ
for a tone or send one to a CZ. SysEx on the DIN MIDI input isn't read.

## How close to a CZ

The tone data and its ranges are the CZ's, and the structure is the same: two lines, waves and
their windows, line select, ring and noise modulation, detune, vibrato, 8-step DCO, DCW and DCA
envelopes with sustain and end, key follow. Casio never published the exact curves, so these
are estimates, set by ear and from published measurements, in `src/PDEngine.cpp`:

- How long a rate takes: DCA and DCW from about 100 s at rate 0 to 4 ms at 99; DCO from about
  4 minutes to under a millisecond. Times are for the full range; shorter moves take less
- The DCA level law (0.5 dB a step below 99)
- The pitch envelope: up to level 64 an eighth of a semitone a step, then 2 semitones a step
- Vibrato: rate 99 is 35 Hz, depth 99 is ±12 semitones, delay steps of 10 ms
- Key follow: up to 75% shorter DCA times and 85% less DCW at the top of the keyboard
- The shapes of the waves and windows between DCW 0 and 99
- Ring modulation (the second line times the first) and noise modulation (the second line
  times white noise)

Also: the output is cleaner than a CZ's (no 12-bit converter hiss or aliasing), there are 16
voices with two lines each (a CZ-101 has 8 lines, so 4 notes with two lines).

## Tools

- `tools/make_bank.py SDCard/Bank1`: makes the starter bank from the tones designed in it
- `tools/svg_to_4bpp.py images/pd-synthesis-lines.svg src/PDLogo.h PD_LOGO 240 60`: makes the
  boot page logo from its SVG (no packages needed)
- `tools/screenshot.py COM7 screen.png`: saves what's on the display, over USB serial (close
  the Serial Monitor first). Needs pyserial and Pillow
- For testing pages without the buttons, the firmware also reads these over USB serial: `P`
  and a byte goes to that page (the `State` value), `E`, an encoder number (0 TR, 1 BR, 2 TL,
  3 BL) and a signed byte turns it that many counts, `U` and an encoder number pushes it

## Not done yet

- Output level on the hardware against the other Momentum firmwares (the engine output gain is
  0.2, `PD_ENGINE_GAIN` in VoiceGroup.h)
- Sending tones (SysEx or `.syx` export) and the CZ's handshake transfer
- SysEx on the DIN MIDI input (needs a larger SysEx buffer for the MIDI library)
- Panel legends for the new area names (DCO, Lines, DCW, Vib/Ctrl, DCA)
