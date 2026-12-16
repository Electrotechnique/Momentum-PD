/*
  Momentum-PD: the phase distortion engine, polyphonic, after the Casio CZ-101/1000.

  Each note has one or two lines (line select 1, 2, 1+1', 1+2'). A line reads a cosine
  through a phase transfer function that bends more as its DCW (waveshape) envelope rises:
  at DCW 0 every wave is a sine. With two waves on a line they take turns, a cycle each.
  The resonance waves (6-8) are a sine at a multiple of the pitch that DCW raises, under a
  window that falls to zero at the end of each cycle. Each line has a DCO (pitch), DCW and
  DCA (amplitude) envelope of 8 steps.

  The CZ's exact curves aren't published: rate times, the DCA level law, vibrato speeds and
  the waveshapes are estimates (see the constants in PDEngine.cpp).

  Plain C++: the Teensy audio object is AudioSynthPD (synth_pd.h). The engine also builds on
  a computer for the tests in test/.
*/
#ifndef MOMENTUM_PD_ENGINE_H
#define MOMENTUM_PD_ENGINE_H

#include <stdint.h>
#include "PDTone.h"

#define PD_MAX_VOICES 16
#define PD_SUBBLOCK 16 // Pitch and vibrato are worked out every 16 samples
#define PD_PI 3.14159265358979f

// Mod wheel and aftertouch destinations, bitmapped
#define PD_TARGET_VIBRATO 1
#define PD_TARGET_TIMBRE 2
#define PD_TARGET_TREMOLO 4

struct PDEnvState
{
    float level;  // 0-1
    float target; // 0-1
    float inc;    // Per sample, towards target; 0 = holding
    uint8_t step;
    bool releasing;
    bool done; // Past the end step
};

struct PDLineState
{
    uint32_t phase;
    uint32_t phaseInc;
    bool oddCycle; // Second wave of a two wave line
    PDEnvState env[3];
    float dcaTimeScale; // Key follow: < 1 is faster
    float dcwScale;     // Key follow and velocity
    float dcwLimit;     // Less waveshaping at high pitches, so the corners don't alias as much
};

struct PDVoice
{
    bool live;
    bool keyDown;
    bool sustained;
    uint8_t note;
    uint8_t velocity;
    uint32_t age;      // Note on order
    float pitch;       // Semitones (MIDI note) with portamento
    float vibPhase;    // 0-1
    uint32_t vibDelay; // Samples until the vibrato starts
    float ampScale;    // Velocity
    uint32_t noise;
    PDLineState ln[2];
};

class PDEngine
{
public:
    explicit PDEngine(float sampleRate = 44100.0f);

    void setTone(const PDTone &t); // Notes keep playing with the new settings
    const PDTone &getTone() const { return tone; }
    PDTone &editTone() { return tone; } // Change values in place, then call toneChanged()
    void toneChanged();

    void noteOn(uint8_t note, uint8_t velocity);
    void noteOff(uint8_t note);
    void allNotesOff(); // Release
    void panic();       // Silence now
    void setSustain(bool on);
    void setPitchBend(int16_t bend) { bendSemis = bend * bendRange / 8192.0f; bendValue = bend; } // -8192 to 8191
    void setBendRange(uint8_t semitones)
    {
        bendRange = semitones;
        setPitchBend(bendValue);
    }
    void setPortamento(uint8_t time); // 0-99, 0 off
    void setMono(bool on);
    bool getMono() const { return mono; }
    void setModWheel(uint8_t value) { wheel = value / 127.0f; }
    void setAftertouch(uint8_t value) { pressure = value / 127.0f; }
    void setWheelController(uint8_t range, uint8_t target)
    {
        wheelRange = range / 99.0f;
        wheelTarget = target;
    }
    void setAftertouchController(uint8_t range, uint8_t target)
    {
        atRange = range / 99.0f;
        atTarget = target;
    }
    void setVelocitySens(uint8_t amp, uint8_t timbre) // 0-9 each, 0 = none (as a CZ-101)
    {
        velAmp = amp / 9.0f;
        velTimbre = timbre / 9.0f;
    }
    void setMasterTune(float semitones) { masterTune = semitones; }

    // Adds n samples to out (-1 to 1 for one note at full level)
    void render(float *out, uint16_t n);

    // ---- Voices, for the display and the CPU guard ----
    bool voiceLive(uint8_t i) const { return voices[i].live; }
    bool voiceHeld(uint8_t i) const { return voices[i].keyDown || voices[i].sustained; }
    uint8_t voiceNote(uint8_t i) const { return voices[i].note; }
    uint8_t notesPlaying() const;
    void stopOldestVoice();

    // The waveshape of a line at DCW amount d (0-1), sampled at x (0-1): for drawing
    static float shape(uint8_t wave, uint8_t window, float x, float d);

private:
    float fs;
    PDTone tone;
    PDVoice voices[PD_MAX_VOICES];
    uint32_t ageCounter = 0;
    uint8_t lineCount = 1;
    const PDLine *lineSrc[2]; // Settings of each line of a note
    float detuneSemis = 0.0f; // Second line
    bool sustainPedal = false;
    bool mono = false;
    uint8_t heldNotes[16];
    uint8_t heldCount = 0;
    int16_t bendValue = 0;
    uint8_t bendRange = 2;
    float bendSemis = 0.0f;
    float masterTune = 0.0f;
    float glideCoeff = 1.0f; // 1 = no portamento
    float wheel = 0.0f, pressure = 0.0f;
    float wheelRange = 0.5f, atRange = 0.0f;
    uint8_t wheelTarget = PD_TARGET_VIBRATO, atTarget = 0;
    float velAmp = 0.0f, velTimbre = 0.0f;
    float vibInc = 0.0f;       // Per sample
    float vibDepthSemis = 0.0f;
    uint32_t vibDelaySamples = 0;
    float dcBlockX = 0.0f, dcBlockY = 0.0f;

    // Envelope times: samples for a full 0-1 change, by rate, for DCO and for DCA/DCW
    float rateIncDCO[100];
    float rateIncDCAW[100];

    void startVoice(PDVoice &v, uint8_t note, uint8_t velocity, bool retrigger);
    void releaseVoice(PDVoice &v);
    void startStep(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale);
    void envRelease(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale);
    inline void envAdvance(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale, uint16_t samples);
    void renderVoice(PDVoice &v, float *out, uint16_t n);
    int8_t findVoice(uint8_t note);
    uint8_t allocVoice();
};

#endif
