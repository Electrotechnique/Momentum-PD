/*
  Momentum-PD: the phase distortion engine (PDEngine) as a Teensy audio object, mono out.

  The engine renders in floats; the block is scaled by the gain (setGain()) and saturated to
  16 bits. Change the engine from outside the audio interrupt only under AudioUpdateLock.
*/
#ifndef MOMENTUM_SYNTH_PD_H
#define MOMENTUM_SYNTH_PD_H

#include <Arduino.h>
#include "AudioStream.h"
#include "PDEngine.h"

class AudioSynthPD : public AudioStream
{
public:
    AudioSynthPD() : AudioStream(0, nullptr), engine(AUDIO_SAMPLE_RATE_EXACT) {}

    PDEngine engine;

    void setGain(float g) { gain = g * 32767.0f; }
    uint32_t getRenderTimeMax() const { return renderTimeMax; } // Microseconds
    void resetRenderTimeMax() { renderTimeMax = 0; }

    virtual void update(void)
    {
        audio_block_t *block = allocate();
        if (!block)
            return;
        uint32_t start = micros();
        float buf[AUDIO_BLOCK_SAMPLES];
        engine.render(buf, AUDIO_BLOCK_SAMPLES);
        for (uint16_t i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
        {
            int32_t v = (int32_t)(buf[i] * gain);
            block->data[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
        }
        uint32_t took = micros() - start;
        if (took > renderTimeMax)
            renderTimeMax = took;
        transmit(block);
        release(block);
    }

private:
    float gain = 0.2f * 32767.0f;
    volatile uint32_t renderTimeMax = 0;
};

#endif
