/*
  Momentum-PD: a phase distortion tone, with the parameters of a Casio CZ-101/1000 tone.

  Values are the ones the CZ shows (rates and levels 0-99, key follow 0-9, ...), not the
  bytes of its tone data. pdDecodeCZ() reads the 128 bytes of CZ tone data (from SysEx or a
  .syx file) into a PDTone. pdPackTone() and pdUnpackTone() store a tone in a patch.

  CZ tone data, as documented by youngmonkey.ca (Casio CZ series SysEx) and kasploosh.com
  (Casio CZ-1 spelunking, CZ envelope machine values), and checked against CZ-1 dumps:
    0 PFLAG   line select (bits 1-0), octave (bits 3-2: 00 0, 01 +1, 10 -1)
    1 PDS     detune direction (0 +, 1 -)
    2 PDETL   detune fine 0-60 (0x10, 0x20, 0x30 unused)
    3 PDETH   detune octave * 12 + note
    4 PVK     vibrato wave (08 1, 04 2, 20 3, 02 4)
    5-7       vibrato delay, 8-10 rate, 11-13 depth: the first byte of each is the value 0-99
    14-15 MFW line 1 waveforms, window and modulation (16 bits, high byte first):
              15-13 first wave, 12-10 second wave, 9 second wave on, 8-6 window,
              5-3 modulation, 2 line 1 muted (SysEx only), 1-0 unused
    16-17     line 1 DCA key follow (first byte 0-9), 18-19 DCW key follow
    20        DCA end step (0-7), 21-36 DCA envelope (rate, level) x 8
    37        DCW end step, 38-53 DCW envelope
    54        DCO end step, 55-70 DCO envelope
    71-127    line 2 as 14-70 (its waveform has no modulation bits)
  Rate bytes have bit 7 set on a step that goes down. Level bytes have bit 7 set on the
  sustain step. A CZ-1 adds a 16 character name (bytes 128-143).
*/
#ifndef MOMENTUM_PD_TONE_H
#define MOMENTUM_PD_TONE_H

#include <stdint.h>
#include <string.h>

#define PD_STEPS 8
#define PD_NO_SUSTAIN 0xFF
#define CZ_TONE_BYTES 128

// Waveform codes, as in the CZ tone data. The front panel's 8 waves are the first 5 codes
// below and code 6 (multi-sine) through windows 1-3, the resonance waves.
enum PDWave : uint8_t
{
    PDW_SAW = 0,
    PDW_SQUARE = 1,
    PDW_PULSE = 2,
    PDW_NULL = 3,       // SysEx only: silent but for a click
    PDW_SINE_PULSE = 4, // Front panel 4, "double sine"
    PDW_SAW_PULSE = 5,
    PDW_MULTI_SINE = 6, // Front panel 6-8 with windows 1-3
    PDW_PULSE2 = 7,     // SysEx only: pulse twice a period
};

enum PDWindow : uint8_t
{
    PDWIN_NONE = 0,
    PDWIN_SAW = 1,
    PDWIN_TRIANGLE = 2,
    PDWIN_TRAPEZOID = 3,
    PDWIN_PULSE = 4,      // SysEx only
    PDWIN_DOUBLE_SAW = 5, // SysEx only (6 and 7 are the same)
};

enum PDLineSelect : uint8_t
{
    PDLS_1 = 0,      // Line 1
    PDLS_2 = 1,      // Line 2
    PDLS_1_1P = 2,   // Line 1 + line 1' (line 1 twice, the second detuned)
    PDLS_1_2P = 3,   // Line 1 + line 2' (line 2 detuned)
};

// Modulation codes (3 bits). The front panel has off, ring (4) and noise (3).
enum PDModulation : uint8_t
{
    PDMOD_OFF = 0,
    PDMOD_RING2 = 2, // SysEx only: played as ring
    PDMOD_NOISE = 3,
    PDMOD_RING = 4,
    PDMOD_RING3 = 6, // SysEx only: played as ring
    PDMOD_NOISE2 = 7, // SysEx only: played as noise
};

enum PDEnvKind : uint8_t
{
    PDENV_DCO = 0, // Pitch
    PDENV_DCW = 1, // Waveshape
    PDENV_DCA = 2, // Amplitude
};

struct PDEnv
{
    uint8_t rate[PD_STEPS];  // 0-99, 99 fastest
    uint8_t level[PD_STEPS]; // 0-99
    uint8_t sustain;         // Step 0-7, or PD_NO_SUSTAIN
    uint8_t end;             // Step 0-7: the last step, which goes to 0
};

struct PDLine
{
    uint8_t wave1;   // PDWave
    uint8_t wave2;   // PDWave, played every other cycle if wave2On
    uint8_t wave2On;
    uint8_t window;  // PDWindow, for the whole line
    uint8_t keyFollowDCA; // 0-9: higher notes have faster DCA envelopes
    uint8_t keyFollowDCW; // 0-9: higher notes have less waveshaping
    PDEnv env[3];         // Indexed by PDEnvKind
};

struct PDTone
{
    uint8_t lineSelect; // PDLineSelect
    int8_t octave;      // -1, 0, +1
    uint8_t detuneDown; // 0 up, 1 down: the second line (1' or 2')
    uint8_t detuneOct;  // 0-3
    uint8_t detuneNote; // 0-11
    uint8_t detuneFine; // 0-60, 60 = a semitone
    uint8_t vibWave;    // 1-4: triangle, saw up, saw down, square
    uint8_t vibDelay;   // 0-99
    uint8_t vibRate;    // 0-99
    uint8_t vibDepth;   // 0-99
    uint8_t modulation; // PDModulation, on the second line (1' or 2')
    uint8_t muteLine1;  // SysEx only: with modulation, only the second line sounds
    PDLine line[2];
};

// ---- Front panel waves 1-8 ----

// The front panel wave (1-8) of a waveform code and window, 0 if it isn't one of the eight
inline uint8_t pdPanelWave(uint8_t code, uint8_t window)
{
    static const uint8_t panel[8] = {1, 2, 3, 0, 4, 5, 0, 0};
    if (code == PDW_MULTI_SINE)
        return (window >= 1 && window <= 3) ? 5 + window : 0;
    return window == PDWIN_NONE ? panel[code & 7] : 0;
}

// The waveform code of front panel wave 1-8
inline uint8_t pdWaveCode(uint8_t panel)
{
    static const uint8_t code[9] = {0, PDW_SAW, PDW_SQUARE, PDW_PULSE, PDW_SINE_PULSE, PDW_SAW_PULSE,
                                    PDW_MULTI_SINE, PDW_MULTI_SINE, PDW_MULTI_SINE};
    return panel <= 8 ? code[panel] : (uint8_t)PDW_SAW;
}

// The window of front panel wave 1-8: 6-8 are the resonance waves
inline uint8_t pdWaveWindow(uint8_t panel) { return panel >= 6 && panel <= 8 ? panel - 5 : PDWIN_NONE; }

inline bool pdIsRingMod(uint8_t mod) { return mod == PDMOD_RING || mod == PDMOD_RING2 || mod == PDMOD_RING3 || mod == 5; }
inline bool pdIsNoiseMod(uint8_t mod) { return mod == PDMOD_NOISE || mod == PDMOD_NOISE2; }

// Lines that sound: line 1 settings play for 1 and 1+1', line 2 settings for 2 and 1+2'
inline bool pdLineUsed(uint8_t lineSelect, uint8_t line)
{
    return line == 0 ? lineSelect != PDLS_2 : (lineSelect == PDLS_2 || lineSelect == PDLS_1_2P);
}

// ---- The init tone: line 1, sawtooth ----

inline void pdInitEnv(PDEnv &e, uint8_t level1, uint8_t rate2, bool sustain)
{
    memset(&e, 0, sizeof(e));
    for (uint8_t s = 0; s < PD_STEPS; s++)
        e.rate[s] = 50;
    e.rate[0] = 99;
    e.level[0] = level1;
    e.rate[1] = rate2;
    e.sustain = sustain ? 0 : PD_NO_SUSTAIN;
    e.end = 1;
}

inline void pdInitTone(PDTone &t)
{
    memset(&t, 0, sizeof(t));
    t.lineSelect = PDLS_1;
    t.vibWave = 1;
    t.vibRate = 50;
    for (uint8_t l = 0; l < 2; l++)
    {
        PDLine &ln = t.line[l];
        ln.wave1 = PDW_SAW;
        ln.wave2 = PDW_SAW;
        pdInitEnv(ln.env[PDENV_DCA], 99, 60, true);
        pdInitEnv(ln.env[PDENV_DCW], 70, 60, true);
        pdInitEnv(ln.env[PDENV_DCO], 0, 99, false);
    }
}

// ---- CZ tone data ----

inline uint8_t czRate(uint8_t kind, uint8_t b)
{
    b &= 0x7F;
    switch (kind)
    {
    case PDENV_DCA:
        return b == 0 ? 0 : (b >= 119 ? 99 : b * 99 / 119 + 1);
    case PDENV_DCW:
        return b <= 8 ? 0 : (b >= 127 ? 99 : (b - 8) * 99 / 119 + 1);
    default:
        return b == 0 ? 0 : (b >= 127 ? 99 : b * 99 / 127 + 1);
    }
}

inline uint8_t czLevel(uint8_t kind, uint8_t b)
{
    b &= 0x7F;
    uint8_t v;
    switch (kind)
    {
    case PDENV_DCA:
        v = b == 0 ? 0 : (b > 28 ? b - 28 : 1);
        break;
    case PDENV_DCW:
        v = b == 0 ? 0 : (b >= 127 ? 99 : b * 99 / 127 + 1);
        break;
    default:
        v = b > 63 ? (b >= 68 ? b - 4 : 63) : b;
        break;
    }
    return v > 99 ? 99 : v;
}

// An envelope: end step byte, then 8 x (rate, level)
inline void czDecodeEnv(const uint8_t *d, uint8_t kind, PDEnv &e)
{
    e.end = d[0] & 7;
    e.sustain = PD_NO_SUSTAIN;
    for (uint8_t s = 0; s < PD_STEPS; s++)
    {
        e.rate[s] = czRate(kind, d[1 + 2 * s]);
        e.level[s] = czLevel(kind, d[2 + 2 * s]);
        if ((d[2 + 2 * s] & 0x80) && e.sustain == PD_NO_SUSTAIN)
            e.sustain = s;
    }
}

// A line: waveform (2 bytes), DCA and DCW key follow (2 bytes each), DCA, DCW, DCO envelopes
inline void czDecodeLine(const uint8_t *d, PDLine &ln)
{
    uint16_t w = (d[0] << 8) | d[1];
    ln.wave1 = (w >> 13) & 7;
    ln.wave2 = (w >> 10) & 7;
    ln.wave2On = (w >> 9) & 1;
    ln.window = (w >> 6) & 7;
    if (ln.window > PDWIN_DOUBLE_SAW)
        ln.window = PDWIN_DOUBLE_SAW;
    ln.keyFollowDCA = d[2] > 9 ? 9 : d[2];
    ln.keyFollowDCW = d[4] > 9 ? 9 : d[4];
    czDecodeEnv(&d[6], PDENV_DCA, ln.env[PDENV_DCA]);
    czDecodeEnv(&d[23], PDENV_DCW, ln.env[PDENV_DCW]);
    czDecodeEnv(&d[40], PDENV_DCO, ln.env[PDENV_DCO]);
}

// 128 bytes of CZ tone data (not nibbles) into t
inline void pdDecodeCZ(const uint8_t *d, PDTone &t)
{
    memset(&t, 0, sizeof(t));
    t.lineSelect = d[0] & 3;
    uint8_t oct = (d[0] >> 2) & 3;
    t.octave = oct == 1 ? 1 : (oct == 2 ? -1 : 0);
    t.detuneDown = d[1] & 1;
    uint8_t fine = d[2] - (d[2] >> 4); // 0x11-0x1F are 16-30, and so on
    t.detuneFine = fine > 60 ? 60 : fine;
    t.detuneOct = (d[3] / 12) > 3 ? 3 : d[3] / 12;
    t.detuneNote = d[3] % 12;
    switch (d[4])
    {
    case 0x04:
        t.vibWave = 2;
        break;
    case 0x20:
        t.vibWave = 3;
        break;
    case 0x02:
        t.vibWave = 4;
        break;
    default:
        t.vibWave = 1;
        break;
    }
    t.vibDelay = d[5] > 99 ? 99 : d[5];
    t.vibRate = d[8] > 99 ? 99 : d[8];
    t.vibDepth = d[11] > 99 ? 99 : d[11];
    t.modulation = (d[15] >> 3) & 7;
    t.muteLine1 = (d[15] >> 2) & 1;
    czDecodeLine(&d[14], t.line[0]);
    czDecodeLine(&d[71], t.line[1]);
}

// ---- Storing a tone in a patch ----
// A flat list of the values, in this order. PD_PACKED_VERSION is the first byte.

#define PD_PACKED_VERSION 1
#define PD_PACKED_ENV (PD_STEPS * 2 + 2)
#define PD_PACKED_LINE (6 + 3 * PD_PACKED_ENV)
#define PD_PACKED_SIZE (1 + 12 + 2 * PD_PACKED_LINE)

inline void pdPackTone(const PDTone &t, uint8_t *p)
{
    uint16_t i = 0;
    p[i++] = PD_PACKED_VERSION;
    const uint8_t head[12] = {t.lineSelect, (uint8_t)(t.octave + 1), t.detuneDown, t.detuneOct, t.detuneNote, t.detuneFine,
                              t.vibWave, t.vibDelay, t.vibRate, t.vibDepth, t.modulation, t.muteLine1};
    memcpy(&p[i], head, 12);
    i += 12;
    for (uint8_t l = 0; l < 2; l++)
    {
        const PDLine &ln = t.line[l];
        p[i++] = ln.wave1;
        p[i++] = ln.wave2;
        p[i++] = ln.wave2On;
        p[i++] = ln.window;
        p[i++] = ln.keyFollowDCA;
        p[i++] = ln.keyFollowDCW;
        for (uint8_t k = 0; k < 3; k++)
        {
            const PDEnv &e = ln.env[k];
            memcpy(&p[i], e.rate, PD_STEPS);
            i += PD_STEPS;
            memcpy(&p[i], e.level, PD_STEPS);
            i += PD_STEPS;
            p[i++] = e.sustain;
            p[i++] = e.end;
        }
    }
}

inline uint8_t pdClamp(uint8_t v, uint8_t max) { return v > max ? max : v; }

// Returns false (and t is the init tone) if p isn't a packed tone
inline bool pdUnpackTone(const uint8_t *p, PDTone &t)
{
    pdInitTone(t);
    if (p[0] != PD_PACKED_VERSION)
        return false;
    uint16_t i = 1;
    t.lineSelect = pdClamp(p[i++], 3);
    t.octave = (int8_t)pdClamp(p[i++], 2) - 1;
    t.detuneDown = pdClamp(p[i++], 1);
    t.detuneOct = pdClamp(p[i++], 3);
    t.detuneNote = pdClamp(p[i++], 11);
    t.detuneFine = pdClamp(p[i++], 60);
    t.vibWave = pdClamp(p[i++], 4);
    if (t.vibWave == 0)
        t.vibWave = 1;
    t.vibDelay = pdClamp(p[i++], 99);
    t.vibRate = pdClamp(p[i++], 99);
    t.vibDepth = pdClamp(p[i++], 99);
    t.modulation = pdClamp(p[i++], 7);
    t.muteLine1 = pdClamp(p[i++], 1);
    for (uint8_t l = 0; l < 2; l++)
    {
        PDLine &ln = t.line[l];
        ln.wave1 = pdClamp(p[i++], 7);
        ln.wave2 = pdClamp(p[i++], 7);
        ln.wave2On = pdClamp(p[i++], 1);
        ln.window = pdClamp(p[i++], PDWIN_DOUBLE_SAW);
        ln.keyFollowDCA = pdClamp(p[i++], 9);
        ln.keyFollowDCW = pdClamp(p[i++], 9);
        for (uint8_t k = 0; k < 3; k++)
        {
            PDEnv &e = ln.env[k];
            for (uint8_t s = 0; s < PD_STEPS; s++)
                e.rate[s] = pdClamp(p[i++], 99);
            for (uint8_t s = 0; s < PD_STEPS; s++)
                e.level[s] = pdClamp(p[i++], 99);
            e.sustain = p[i++];
            if (e.sustain >= PD_STEPS)
                e.sustain = PD_NO_SUSTAIN;
            e.end = pdClamp(p[i++], PD_STEPS - 1);
        }
    }
    return true;
}

#endif
