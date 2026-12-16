#pragma once
#include <stdint.h>
#include <MIDI.h>
#include <Constants.h>

// Globals used for Settings
extern byte midiChannel;
extern byte midiOutCh;
extern midi::Thru::Mode MIDIThru;
extern String patchName;
extern boolean encCW;
extern boolean vuMeter;
extern boolean sendCC;
extern boolean syncToMIDIClk;
extern int8_t tuningCents;
extern float tuningCentsFrac;

// Global patch modifiers
extern float lfoSyncFreq;
extern float lfoFilterTempoValue;
extern float lfoPitchTempoValue;

// Exponential envelopes
extern int8_t envTypeAmp;
extern int8_t envTypeFilt;
// Glide shape
extern int8_t glideShape;

extern uint8_t currentVolume;

extern int8_t charCursor;
extern int8_t nameCursor;

// extern uint8_t currentSettingsOption;
// extern uint8_t currentSettingsValue;

// *** PD patch: the phase distortion tone plus Momentum's effects and performance controls ***
// *** Initialised with a default patch to store when there are no patches on SD card ***
#include "PDTone.h"
typedef struct PatchStruct
{
    uint32_t UID = 0;
    char PatchName[64] = "Init"; // INITPATCHNAME;
    uint8_t Tone[PD_PACKED_SIZE] = {}; // The tone, packed (pdPackTone())
    bool ToneValid = false;            // false: the init tone
    // Velocity, 0-9 (a CZ-101 has none: 0)
    uint8_t VelocityAmp = 0;
    uint8_t VelocityTimbre = 0;
    // Controllers (not part of a CZ tone)
    uint8_t PitchBend = 2;        // Semitones
    uint8_t ModWheelRange = 50;   // 0-99
    uint8_t ModWheelTarget = 1;   // Bitmapped: 1 Vibrato, 2 Timbre, 4 Tremolo
    uint8_t AftertouchRange = 0;  // 0-99
    uint8_t AftertouchTarget = 0; // Bitmapped as the mod wheel
    uint8_t MonophonicMode = 0;
    uint8_t PortamentoTime = 0;   // 0-99, 0 = off
    // Effects
    uint8_t EnsembleEffectAmt = 8;
    uint8_t EnsembleEffectMix = 0;
    uint8_t ReverbEffectTime = 8;
    uint8_t ReverbEffectMix = 0;
    uint8_t EnsembleEffectDepth = 64; // 64 = original depth (25-200%)
    uint8_t EnsembleEffectDelay = 64; // 64 = 11.6ms, the original (2-40ms)
    uint8_t ReverbEffectDamping = 64; // 64 = 0.5
    uint8_t ReverbEffectBassCut = 26; // 26 = 0.2
} PatchStruct;