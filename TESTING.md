# Hardware test checklist

For the runs on a Momentum. `CPUMonitor()` in `loop()` (main.cpp) prints CPU, audio memory,
display stack and engine figures to USB serial once a second: keep the Serial Monitor open.
Ticked items were checked on a Momentum over USB (notes and SysEx sent from a script, pages
reached with the serial `P` and `E` commands, screenshots over serial).

## 1. Basics
- [x] Boots to the main page; patch name, bank, line select and the waves show (top right)
- [x] Notes sound from USB MIDI; the voice grid lights
- [ ] Notes from USB host and TRS MIDI
- [ ] Pitch bend, mod wheel (Vibrato by default; Timbre and Tremolo on Ctrl 3) and sustain pedal
- [ ] Volume buttons change the level; no clipping at full volume with several notes; level
  close to the other Momentum firmwares (`PD_ENGINE_GAIN` in VoiceGroup.h)
- [ ] Listen: each starter patch sounds like its name; no clicks at note on and off

## 1b. SD card

Setting up a card (as in the README):

1. Get the repository's files: on GitHub, **Code > Download ZIP**, and unzip it.
2. Format the micro SD card as FAT32 (Windows does for cards of up to 32 GB).
3. Copy everything inside the `SDCard` folder to the root of the card: `Bank1`, `Banknames`, `SYX`.
4. Put the card in Momentum and switch on.

For the blank card test, skip step 3.

- [x] Blank card: the folders are made, the init tone plays, banks named Strings ... User 4
- [ ] The repository's SDCard folder copied: Bank 1 lists 16 patches in order (PD Brass to
  Brass Stack), each plays; CZ Tones lists the 35 magazine tones in SYX, each plays

## 2. Pages and encoders
- [x] Every page draws: Waves, Pitch Env (2), Lines, Detune, Timbre Env (2), Vibrato, Ctrl (2),
  Amp Env (2), Velocity, CZ .syx, CZ Tones
- [x] Line (TL) changes the line and the other encoders follow it; the title is grey for a line
  the line select doesn't play
- [x] Wave 1 changes the wave and its drawing; Step selects a step and Rate/Level show it
- [ ] Each button cycles its pages (DCO 3, Lines 2, DCW 2, Vib/Ctrl 3, DCA 3); holding still
  gives Perfm, Arp, Seq, MIDI, Settings
- [ ] Every encoder changes the sound; push resets it
- [ ] End shortens the envelope (Step and Sustain follow it); Sustain Off: the note runs to its end
- [ ] Wave 2 of a resonance wave with wave 1 another resonance wave: both take the same window
- [ ] Line select 1+2' with Ring and Noise; Line 1 Out Muted
- [ ] Performance encoders: vibrato, detune, velocity ... change the sound

## 3. Patches
- [ ] Save a patch, recall another, recall the saved one: the sound comes back the same
- [ ] Rename and delete a patch
- [ ] A patch from the subtractive Momentum or Momentum-Dexed loads as the init tone with its
  name and effects
- [ ] Program change from MIDI recalls patches

## 4. SysEx (USB)
- [x] CZ-1 tone dump: becomes the current tone, "CZ Tone" and its name shown, plays
- [x] CZ-101 tone dump (264 bytes): the same
- [ ] The reverb and ensemble of the patch that was playing stay on
- [ ] From a librarian on the computer, and through the USB host port
- [ ] Notes playing while a dump arrives: no clicks or hanging notes

## 4b. .syx files (SD card, SYX folder)
- [ ] Edit Banks > CZ .syx lists the files; Bank and Import File scroll
- [ ] Import a file of one tone and one of many: "n of n added", names right (CZ-1 names, else
  the file name numbered), "Importing .syx file" with a progress bar, the first new one plays
- [ ] Import into a nearly full bank: "n of m added: bank full"
- [ ] A file that isn't CZ: "No CZ tones in the file"

## 4c. Tone browser (Recall > CZ Tones)
- [ ] Recall page shows CZ Tones top left; pushing it lists the .syx files and plays tone 1
- [ ] Turning Tone plays each tone; fast turns don't freeze or click badly
- [ ] Turning File reads the next file
- [ ] Effects of the previous patch stay on while browsing
- [ ] Cancel: the previous patch comes back
- [ ] Tone push: back to the main page with the tone, its name shown
- [ ] Save (TL) and the Save button: naming page with the tone's name; the saved patch recalls the same
- [ ] No SYX folder / no card: message, no crash

## 5. Arp, sequencer, effects
- [ ] Arpeggiator and sequencer play the tone, start/stop as before
- [ ] Ensemble and reverb pages work
- [ ] Performances recall patch and encoder assignments

## 6. Load
- [x] 16 notes of a one line tone: `CPU 19.9/20.5% ... pd 13.2/13.9 ... notes 16 render max 201us`
- [x] 16 notes of a two line tone: `CPU 35.1/35.4%  MEM 2/5  Display stack 696/8192 |  pd
  28.4/28.7  mix 0.3/0.3  ensemble 6.2/6.2  reverb 0.0/0.0  out 0.1/0.1 notes 16 render max 416us`
- [ ] The same with the ensemble and reverb fully on, at a high arpeggiator tempo: no clicks
- [ ] Display stack (CPUMonitor) stays well below 8192 on every page
- [ ] Changing pages quickly while playing: no clicks, no freeze

Report the CPUMonitor lines and anything that doesn't work.

Screenshots: `python tools/screenshot.py COM7 screen.png` saves what's on the display (needs
pyserial and Pillow; close the Serial Monitor first, with the bin icon in VS Code: closing the
panel leaves it running and holding the port).
