/*
  Momentum-PD: the voice group is one phase distortion engine (PDEngine, in global.pd).

  It keeps the interface the rest of Momentum uses (arpeggiator, sequencer, MIDI, performance,
  patch and settings code) and gives the editing pages the tone (PDTone).

  The engine runs in the audio interrupt: everything that changes it takes AudioUpdateLock.
*/
#ifndef MOMENTUM_VOICE_GROUP_H
#define MOMENTUM_VOICE_GROUP_H

#include <Arduino.h>
#include <vector>
#include <stdint.h>
#include <stddef.h>
#include "Constants.h"
#include "AudioPatching.h"
#include "PDTone.h"

#define MONOPHONIC_OFF 0
#define MONOPHONIC_LAST 1

#define PD_ENGINE_GAIN 0.2f // Engine output to 16 bits: about five full level notes before clipping

class VoiceGroup
{
private:
    String patchName;
    uint32_t patchIndex = 0;
    uint32_t UID = 0;
    Global &g;
    uint8_t monophonic = MONOPHONIC_OFF;
    float ensembleEffectAmount = 0.0f;
    float ensembleEffectMix = 0.0f;
    float reverbEffectTime = 0.0f;
    float reverbEffectMix = 0.0f;

    PDEngine &e() { return g.pd.engine; }

public:
    VoiceGroup(Global &global) : g(global)
    {
        g.pd.setGain(PD_ENGINE_GAIN);
        setEnsembleEffectMix(0.0f);
    }

    // ---- Patch identity ----
    inline String getPatchName() { return patchName; }
    inline void setPatchName(String name) { patchName = name; }
    inline uint32_t getPatchIndex() { return patchIndex; }
    inline void setPatchIndex(uint32_t index) { patchIndex = index; }
    inline uint32_t getUID() { return UID; }
    inline void setUID(uint32_t uid) { UID = uid; }

    // ---- The tone ----
    // Read freely from the main loop and the display; change it with setTone(), or with
    // editTone() and toneChanged() under AudioUpdateLock.
    const PDTone &getTone() { return e().getTone(); }
    PDTone &editTone() { return e().editTone(); }
    void toneChanged() { e().toneChanged(); }
    void setTone(const PDTone &t)
    {
        AudioUpdateLock lock;
        e().setTone(t);
    }
    void loadInitTone()
    {
        PDTone t;
        pdInitTone(t);
        setTone(t);
    }
    void setVelocitySens(uint8_t amp, uint8_t timbre)
    {
        AudioUpdateLock lock;
        e().setVelocitySens(amp, timbre);
    }

    // ---- Notes ----
    void noteOn(uint8_t note, uint8_t velocity)
    {
        AudioUpdateLock lock;
        e().noteOn(note, velocity);
    }
    void noteOff(uint8_t note)
    {
        AudioUpdateLock lock;
        e().noteOff(note);
    }
    void allNotesOff()
    {
        AudioUpdateLock lock;
        e().allNotesOff();
    }
    void panic()
    {
        AudioUpdateLock lock;
        e().panic();
    }
    void closeEnvelopes() { allNotesOff(); }
    void setSustain(bool on)
    {
        AudioUpdateLock lock;
        e().setSustain(on);
    }
    void pitchBend(int16_t bend) { e().setPitchBend(bend); } // -8192 to 8191
    void setPitchbendRange(uint8_t semitones) { e().setBendRange(semitones); }
    void setModWheel(uint8_t value) { e().setModWheel(value); }
    // Range 0-99, target bitmapped: PD_TARGET_VIBRATO, _TIMBRE, _TREMOLO
    void setModWheelController(uint8_t range, uint8_t target) { e().setWheelController(range, target); }
    void setAftertouch(uint8_t value) { e().setAftertouch(value); }
    void setAftertouchController(uint8_t range, uint8_t target) { e().setAftertouchController(range, target); }
    void setBreathController(uint8_t value) { e().setAftertouch(value); } // Breath plays as aftertouch
    void setFootController(uint8_t) {}
    void setPortamento(uint8_t time) { e().setPortamento(time); } // 0-99, 0 = off
    void setMasterTune(int8_t cents) { e().setMasterTune(cents / 100.0f); } // Global tuning, Settings

    inline void setMonophonic(uint8_t mode)
    {
        monophonic = mode;
        AudioUpdateLock lock;
        e().setMono(mode != MONOPHONIC_OFF);
    }
    inline uint8_t getMonophonicMode() { return monophonic; }
    void setSameVoiceRetrig(bool) {} // A repeated note always plays on its own voice

    // Voice i for the voice grid: 0 silent, 1 fading out in its release, 2 held by the key or a pedal
    uint8_t voiceState(uint8_t i)
    {
        if (i >= PD_MAX_VOICES || !e().voiceLive(i))
            return 0;
        return e().voiceHeld(i) ? 2 : 1;
    }
    // The lowest note sounding, 255 if none
    uint8_t lowestNote()
    {
        uint8_t lowest = 255;
        for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
            if (e().voiceLive(i) && e().voiceNote(i) < lowest)
                lowest = e().voiceNote(i);
        return lowest;
    }
    uint8_t size() { return PD_MAX_VOICES; }

    // The audio processing overran (from the audio interrupt): stop the oldest note
    void shedVoice() { e().stopOldestVoice(); }

    void serviceVoices() {} // The engine frees voices itself
    void updateVoices() {}

    void setVolume(float amount) { g.volumeMixer.gain(0, amount); }

    // ---- MIDI clock: the CZ vibrato has no clock sync ----
    void midiClockStart() {}
    void midiClockStop() {}
    void midiClockBeat(uint32_t, float) {}

    // ---- Effects (as the subtractive Momentum) ----
    float getEnsebleEffectAmount() { return ensembleEffectAmount; }
    float getEnsembleEffectMix() { return ensembleEffectMix; }
    float getReverbEffectTime() { return reverbEffectTime; }
    float getReverbEffectMix() { return reverbEffectMix; }

    void setEnsembleEffectAmount(float value)
    {
        ensembleEffectAmount = value;
        g.ensemble.lfoRate(value);
    }

    void setEnsembleEffectMix(float value)
    {
        ensembleEffectMix = value;
        g.ensembleEffectMixerL.gain(0, 1.0f - value); // Dry
        g.ensembleEffectMixerL.gain(1, value);        // Wet
        g.ensembleEffectMixerR.gain(0, 1.0f - value);
        g.ensembleEffectMixerR.gain(1, value);
    }

    void setEnsembleEffectDepth(float value) { g.ensemble.depth(value); }
    void setEnsembleEffectDelay(float samples) { g.ensemble.baseDelay(samples); }
    float getEnsembleEffectDelayMs() { return g.ensemble.effectiveDelaySamples() * 1000.0f / AUDIO_SAMPLE_RATE_EXACT; }

    void setReverbEffectTime(float value)
    {
        reverbEffectTime = value;
        g.reverb.size(value);
    }
    void setReverbEffectDamping(float value) { g.reverb.hidamp(value); }
    void setReverbEffectBassCut(float value) { g.reverb.lodamp(value); }
    void setReverbEffectMix(float value)
    {
        reverbEffectMix = value;
        g.reverb.mix(value / 2.0f);             // Up to 50:50
        g.reverb.bypass_set(value <= 0.0f);     // Bypassed at zero mix to save CPU time
    }
};

#endif
