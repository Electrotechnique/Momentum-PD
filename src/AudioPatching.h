/*
  Momentum-PD audio graph

  pd (mono) --> volumeMixer --> ensemble (stereo) --> ensembleEffectMixerL/R (dry + wet)
               --> reverb (stereo) --> I2S (PCM5102A) / USB audio / peak meter

  pd is the phase distortion engine (PDEngine, synth_pd.h).
  The ensemble and plate reverb are the same effects as the subtractive Momentum.
*/

#ifndef MOMENTUM_AUDIO_PATCHING_H
#define MOMENTUM_AUDIO_PATCHING_H

#include <vector>
#include "Constants.h"

// Polyphony of the phase distortion engine: PD_MAX_VOICES (PDEngine.h)

struct Global
{
public:
    AudioSynthPD pd;
    AudioMixer4TS volumeMixer;
    AudioEffectEnsemble ensemble;
    AudioMixer4TS ensembleEffectMixerL;
    AudioMixer4TS ensembleEffectMixerR;
    AudioEffectPlateReverb reverb; // Stereo, in series after the ensemble
    AudioOutputUSB usbAudio;
    AudioAnalyzePeak peak;
    Oscilloscope scope;
    AudioCpuGuard cpuGuard; // Drops notes if the audio processing overruns, rather than hang
    AudioOutputI2S i2s;

    AudioConnection connectionsArray[15] = {
        {pd, 0, volumeMixer, 0},
        {volumeMixer, 0, ensemble, 0},
        {ensemble, 0, ensembleEffectMixerL, 1},
        {ensemble, 1, ensembleEffectMixerR, 1},
        {volumeMixer, 0, ensembleEffectMixerL, 0},
        {volumeMixer, 0, ensembleEffectMixerR, 0},
        {ensembleEffectMixerL, 0, reverb, 0},
        {ensembleEffectMixerR, 0, reverb, 1},
        {reverb, 0, peak, 0},
        {reverb, 0, i2s, 0},
        {reverb, 1, i2s, 1},
        {reverb, 0, usbAudio, 0},
        {reverb, 1, usbAudio, 1},
        {reverb, 0, cpuGuard, 0}, // Only so it runs every update
        // Scope taps the engine before the effects for a clean trace
        {pd, 0, scope, 0}};

    Global(float mixerLevel)
    {
        // Fixed reverb tone settings (0.0 - 1.0). Size and mix are patch parameters.
        reverb.hidamp(0.5f);
        reverb.lodamp(0.2f);
        reverb.lowpass(0.3f);
        reverb.hipass(0.0f);
        reverb.diffusion(1.0f);

        volumeMixer.gain(0, mixerLevel); // Set by VoiceGroup setVolume(float amount)
        volumeMixer.gain(1, 0);
        volumeMixer.gain(2, 0);
        volumeMixer.gain(3, 0);
    }

    inline int maxVoices() { return PD_MAX_VOICES; }
    inline int maxTimbre() { return 1; }
    inline int maxVoicesPerGroup() { return PD_MAX_VOICES; }
    inline int maxTimbres() { return 1; }
};

#endif
