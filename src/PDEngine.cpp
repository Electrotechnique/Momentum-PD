/*
  Momentum-PD: the phase distortion engine. See PDEngine.h.
*/
#include "PDEngine.h"
#include <math.h>
#include <string.h>

// ---- Estimates of the CZ's curves ----

// Time for a DCA or DCW envelope step to cover the full 0-99 range, at rate 0 and rate 99.
// A step's time is in proportion to how far its level moves: a rate is a slope.
static const float DCAW_TIME_SLOW = 104.04f; // Seconds
static const float DCAW_TIME_FAST = 0.004f;
// DCO (pitch) envelope: rate 0 235.64 s, faster with rate as exp(-13.984 * rate / 99)
static const float DCO_TIME_SLOW = 235.64f;
static const float DCO_TIME_CURVE = -13.984f;
// DCA level: 0.5 dB a step down from 99, level 0 silent
static const float DCA_DB_PER_STEP = 0.5f;
// Key follow: from KF_NOTE up to KF_NOTE + KF_SPAN, the most is at key follow 9
static const float KF_NOTE = 48.0f;
static const float KF_SPAN = 48.0f;
static const float KF_DCA_TIME = 0.75f;  // Envelope times shortened by up to 75%
static const float KF_DCW_DEPTH = 0.85f; // Waveshaping reduced by up to 85%
// Vibrato. Fastest rate (99) in Hz; the CZ's own figures for rate, depth and delay set the curves.
static const float VIB_RATE_MAX_HZ = 35.0f;
static const float VIB_DEPTH_MAX_SEMIS = 12.0f; // Depth 99
static const float VIB_DELAY_UNIT = 0.01f;      // Seconds per delay figure (99 = 6.4 s)
static const float WHEEL_VIB_SEMIS = 1.0f;      // Mod wheel or aftertouch vibrato at range 99
// Mix
static const float DUAL_LINE_GAIN = 0.5f;
static const float DC_BLOCK = 0.9985f; // About 10 Hz

// The CZ's tone data stores vibrato rate, depth and delay as table values: these are a few of
// them (the value given for figures 0, 24/31, 50, 75, 99). Between them, exponential.
struct Anchor
{
    float at, value;
};
static const Anchor VIB_RATE_TABLE[] = {{0, 32}, {24, 800}, {50, 2528}, {75, 7392}, {99, 21472}};
static const Anchor VIB_DEPTH_TABLE[] = {{0, 1}, {31, 32}, {50, 79}, {75, 231}, {99, 768}};
static const Anchor VIB_DELAY_TABLE[] = {{0, 0}, {31, 31}, {50, 75}, {75, 223}, {99, 639}};

static float anchorLookup(const Anchor *t, uint8_t n, float x)
{
    for (uint8_t i = 1; i < n; i++)
        if (x <= t[i].at)
        {
            float f = (x - t[i - 1].at) / (t[i].at - t[i - 1].at);
            if (t[i - 1].value <= 0.0f)
                return t[i].value * f;
            return t[i - 1].value * powf(t[i].value / t[i - 1].value, f);
        }
    return t[n - 1].value;
}

// ---- Tables ----

#define COS_BITS 10
#define COS_SIZE (1 << COS_BITS)
static float cosTable[COS_SIZE + 1];
static float dcaGainTable[101]; // Level 0-99 (100 copies 99, for interpolation)
static bool tablesReady = false;

static void buildTables()
{
    if (tablesReady)
        return;
    for (int i = 0; i <= COS_SIZE; i++)
        cosTable[i] = cosf(2.0f * PD_PI * i / COS_SIZE);
    dcaGainTable[0] = 0.0f;
    for (int l = 1; l <= 99; l++)
        dcaGainTable[l] = powf(10.0f, (l - 99) * DCA_DB_PER_STEP / 20.0f);
    dcaGainTable[100] = 1.0f;
    tablesReady = true;
}

// cos(2 pi y), y >= 0
static inline float cos2pi(float y)
{
    float f = y * COS_SIZE;
    int32_t i = (int32_t)f;
    float frac = f - i;
    i &= COS_SIZE - 1;
    return cosTable[i] + frac * (cosTable[i + 1] - cosTable[i]);
}

static inline float dcaGain(float level) // level 0-1
{
    float f = level * 99.0f;
    int32_t i = (int32_t)f;
    if (i >= 99)
        return 1.0f;
    if (i < 0)
        return 0.0f;
    return dcaGainTable[i] + (f - i) * (dcaGainTable[i + 1] - dcaGainTable[i]);
}

// Pitch of a DCO envelope level (0-99) in semitones: 1/8 semitone a step up to 64, then 2 a step
static inline float dcoSemitones(float level) // 0-1
{
    float l = level * 99.0f;
    return l <= 64.0f ? l * 0.125f : 8.0f + (l - 64.0f) * 2.0f;
}

// ---- Waveshapes ----
// A wave's phase transfer at DCW d: the phase x (0-1) is read as y, and the output is
// -cos(2 pi y). At d = 0 y = x for every wave but null and pulse 2: a sine.

struct Warp
{
    uint8_t wave;
    float p, e, k1, k2;
};

// d is clamped to dMax (from the pitch) so the sharpest segment is about 1.5 samples or more
static inline void prepWarp(Warp &w, uint8_t wave, float d, float cyclesPerSample)
{
    w.wave = wave;
    if (wave == PDW_MULTI_SINE)
    {
        float m = 1.0f + 14.0f * d;
        float mMax = 0.45f / (cyclesPerSample > 1e-6f ? cyclesPerSample : 1e-6f);
        w.k1 = m < mMax ? m : (mMax > 1.0f ? mMax : 1.0f);
        return;
    }
    float dMax = (0.5f - 1.5f * cyclesPerSample) / 0.49f;
    if (d > dMax)
        d = dMax > 0.0f ? dMax : 0.0f;
    switch (wave)
    {
    case PDW_SAW:
        w.p = 0.5f - 0.49f * d;
        w.k1 = 0.5f / w.p;
        w.k2 = 0.5f / (1.0f - w.p);
        break;
    case PDW_SQUARE:
        w.p = 0.5f - 0.49f * d;
        w.k1 = 0.5f / w.p;
        break;
    case PDW_PULSE:
    case PDW_PULSE2:
    {
        float width = 1.0f - 0.97f * d; // The full cycle squeezed into the middle
        w.p = 0.5f * (1.0f - width);
        w.e = w.p + width;
        w.k1 = 1.0f / width;
        break;
    }
    case PDW_SINE_PULSE:
        w.e = 1.0f - 0.9f * d; // A quick cycle, then a slow one
        w.k1 = 1.0f / w.e;
        w.k2 = w.e < 1.0f ? 1.0f / (1.0f - w.e) : 0.0f;
        break;
    case PDW_SAW_PULSE:
        w.p = 0.5f - 0.49f * d;
        w.e = 1.0f - 0.5f * d;
        w.k1 = 0.5f / w.p;
        w.k2 = 0.5f / (w.e - w.p);
        break;
    default: // Null
        break;
    }
}

static inline float warpPhase(const Warp &w, float x)
{
    switch (w.wave)
    {
    case PDW_SAW:
        return x < w.p ? x * w.k1 : 0.5f + (x - w.p) * w.k2;
    case PDW_SQUARE:
        if (x < 0.5f)
            return x < w.p ? x * w.k1 : 0.5f;
        x -= 0.5f;
        return x < w.p ? 0.5f + x * w.k1 : 1.0f;
    case PDW_PULSE2:
        x *= 2.0f;
        if (x >= 1.0f)
            x -= 1.0f;
        // Fall through
    case PDW_PULSE:
        return x < w.p ? 0.0f : (x >= w.e ? 1.0f : (x - w.p) * w.k1);
    case PDW_SINE_PULSE:
        return x < w.e ? x * w.k1 : 1.0f + (x - w.e) * w.k2;
    case PDW_SAW_PULSE:
        return x < w.p ? x * w.k1 : (x < w.e ? 0.5f + (x - w.p) * w.k2 : 1.0f);
    case PDW_MULTI_SINE:
        return x * w.k1;
    default: // Null
        return 0.0f;
    }
}

// Window amplitude at x (0-1)
static inline float windowAt(uint8_t window, float x)
{
    switch (window)
    {
    case PDWIN_SAW:
        return 1.0f - x;
    case PDWIN_TRIANGLE:
        return x < 0.5f ? 2.0f * x : 2.0f - 2.0f * x;
    case PDWIN_TRAPEZOID:
        return x < 0.5f ? 1.0f : 2.0f - 2.0f * x;
    case PDWIN_PULSE:
        return x < 0.5f ? 1.0f - 2.0f * x : 0.0f;
    case PDWIN_NONE:
        return 1.0f;
    default: // Double saw
        return x < 0.5f ? 2.0f * x : 2.0f * x - 1.0f;
    }
}

// The output of a line: -cos(y), or under a window from -1 up and back
static inline float lineOutput(const Warp &w, uint8_t window, float x)
{
    float c = cos2pi(warpPhase(w, x));
    if (window == PDWIN_NONE)
        return -c;
    return -1.0f + windowAt(window, x) * (1.0f - c);
}

float PDEngine::shape(uint8_t wave, uint8_t window, float x, float d)
{
    buildTables();
    Warp w = {};
    prepWarp(w, wave, d, 0.0f);
    return lineOutput(w, window, x);
}

// ---- Engine ----

PDEngine::PDEngine(float sampleRate) : fs(sampleRate)
{
    buildTables();
    for (int r = 0; r < 100; r++)
    {
        float tAW = DCAW_TIME_SLOW * powf(DCAW_TIME_FAST / DCAW_TIME_SLOW, r / 99.0f);
        float tO = DCO_TIME_SLOW * expf(DCO_TIME_CURVE * r / 99.0f);
        rateIncDCAW[r] = 1.0f / (tAW * fs);
        rateIncDCO[r] = 1.0f / (tO * fs);
    }
    memset(voices, 0, sizeof(voices));
    pdInitTone(tone);
    toneChanged();
}

void PDEngine::setTone(const PDTone &t)
{
    tone = t;
    toneChanged();
}

void PDEngine::toneChanged()
{
    uint8_t ls = tone.lineSelect & 3;
    lineCount = (ls == PDLS_1 || ls == PDLS_2) ? 1 : 2;
    lineSrc[0] = ls == PDLS_2 ? &tone.line[1] : &tone.line[0];
    lineSrc[1] = ls == PDLS_1_1P ? &tone.line[0] : &tone.line[1];
    float d = tone.detuneOct * 12.0f + tone.detuneNote + tone.detuneFine / 60.0f;
    detuneSemis = tone.detuneDown ? -d : d;
    vibInc = anchorLookup(VIB_RATE_TABLE, 5, tone.vibRate) / VIB_RATE_TABLE[4].value * VIB_RATE_MAX_HZ / fs;
    vibDepthSemis = tone.vibDepth == 0 ? 0.0f : anchorLookup(VIB_DEPTH_TABLE, 5, tone.vibDepth) / VIB_DEPTH_TABLE[4].value * VIB_DEPTH_MAX_SEMIS;
    vibDelaySamples = (uint32_t)(anchorLookup(VIB_DELAY_TABLE, 5, tone.vibDelay) * VIB_DELAY_UNIT * fs);
}

void PDEngine::setPortamento(uint8_t time)
{
    if (time == 0)
    {
        glideCoeff = 1.0f;
        return;
    }
    float t = time / 99.0f;
    float seconds = 0.01f + 2.0f * t * t; // Time to get most of the way
    glideCoeff = 1.0f - expf(-PD_SUBBLOCK / (seconds * 0.33f * fs));
}

void PDEngine::setMono(bool on)
{
    if (on == mono)
        return;
    panic();
    mono = on;
}

// ---- Envelopes ----

void PDEngine::startStep(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale)
{
    uint8_t s = e.step;
    e.target = s >= p.end ? 0.0f : p.level[s] / 99.0f;
    float inc = (kind == PDENV_DCO ? rateIncDCO : rateIncDCAW)[p.rate[s] > 99 ? 99 : p.rate[s]] / timeScale;
    e.inc = e.target >= e.level ? inc : -inc;
}

void PDEngine::envRelease(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale)
{
    if (e.done || e.releasing)
        return;
    e.releasing = true;
    if (p.sustain == PD_NO_SUSTAIN || p.sustain >= p.end)
        return; // No sustain: the envelope runs on to its end
    if (e.step <= p.sustain)
    {
        e.step = p.sustain + 1;
        startStep(e, p, kind, timeScale);
    }
}

inline void PDEngine::envAdvance(PDEnvState &e, const PDEnv &p, uint8_t kind, float timeScale, uint16_t samples)
{
    float left = samples;
    while (!e.done && left > 0.0f)
    {
        if (e.inc == 0.0f)
            return; // Held at the sustain step
        float need = (e.target - e.level) / e.inc; // Samples to reach the target
        if (need > left)
        {
            e.level += e.inc * left;
            return;
        }
        if (need > 0.0f)
            left -= need;
        e.level = e.target;
        if (e.step >= p.end)
        {
            e.done = true;
            e.level = 0.0f;
            return;
        }
        if (!e.releasing && e.step == p.sustain)
        {
            e.inc = 0.0f;
            return;
        }
        e.step++;
        startStep(e, p, kind, timeScale);
    }
}

// ---- Notes ----

int8_t PDEngine::findVoice(uint8_t note)
{
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        if (voices[i].live && voices[i].note == note)
            return i;
    return -1;
}

// A free voice, or the oldest released one, or the oldest
uint8_t PDEngine::allocVoice()
{
    int8_t oldestReleased = -1, oldest = -1;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
    {
        const PDVoice &v = voices[i];
        if (!v.live)
            return i;
        if (!v.keyDown && !v.sustained && (oldestReleased < 0 || v.age < voices[oldestReleased].age))
            oldestReleased = i;
        if (oldest < 0 || v.age < voices[oldest].age)
            oldest = i;
    }
    return oldestReleased >= 0 ? oldestReleased : oldest;
}

static float lastPitch = -1.0f; // For portamento: where the next note glides from

void PDEngine::startVoice(PDVoice &v, uint8_t note, uint8_t velocity, bool retrigger)
{
    bool wasLive = v.live;
    v.live = true;
    v.keyDown = true;
    v.sustained = false;
    v.note = note;
    v.velocity = velocity;
    v.age = ++ageCounter;
    v.pitch = (glideCoeff < 1.0f && lastPitch >= 0.0f) ? lastPitch : note;
    lastPitch = note;
    if (!retrigger)
        return;
    v.vibPhase = 0.0f;
    v.vibDelay = vibDelaySamples;
    float vel = velocity / 127.0f;
    v.ampScale = 1.0f - velAmp * (1.0f - vel);
    v.noise = 0x9E3779B9u * (note + 1) + ageCounter;
    float kf = note > KF_NOTE ? (note - KF_NOTE) / KF_SPAN : 0.0f;
    if (kf > 1.0f)
        kf = 1.0f;
    for (uint8_t l = 0; l < 2; l++)
    {
        PDLineState &ls = v.ln[l];
        const PDLine &src = *lineSrc[l];
        if (!wasLive)
        {
            ls.phase = 0;
            ls.oddCycle = false;
        }
        ls.dcaTimeScale = 1.0f - src.keyFollowDCA / 9.0f * kf * KF_DCA_TIME;
        float dcw = 1.0f - src.keyFollowDCW / 9.0f * kf * KF_DCW_DEPTH;
        ls.dcwScale = dcw * (1.0f - velTimbre * (1.0f - vel));
        for (uint8_t k = 0; k < 3; k++)
        {
            PDEnvState &e = ls.env[k];
            // A note played again keeps its level, rather than clicking down to 0
            float from = (wasLive && k == PDENV_DCA) ? e.level : 0.0f;
            memset(&e, 0, sizeof(e));
            e.level = from;
            startStep(e, src.env[k], k, k == PDENV_DCA ? ls.dcaTimeScale : 1.0f);
        }
    }
}

void PDEngine::releaseVoice(PDVoice &v)
{
    for (uint8_t l = 0; l < 2; l++)
    {
        PDLineState &ls = v.ln[l];
        for (uint8_t k = 0; k < 3; k++)
            envRelease(ls.env[k], lineSrc[l]->env[k], k, k == PDENV_DCA ? ls.dcaTimeScale : 1.0f);
    }
}

void PDEngine::noteOn(uint8_t note, uint8_t velocity)
{
    if (velocity == 0)
    {
        noteOff(note);
        return;
    }
    if (mono)
    {
        // Last note priority, legato: a note played while another is held changes the pitch only
        for (uint8_t i = 0; i < heldCount; i++)
            if (heldNotes[i] == note)
            {
                memmove(&heldNotes[i], &heldNotes[i + 1], heldCount - i - 1);
                heldCount--;
                break;
            }
        if (heldCount == sizeof(heldNotes))
        {
            memmove(&heldNotes[0], &heldNotes[1], heldCount - 1);
            heldCount--;
        }
        heldNotes[heldCount++] = note;
        PDVoice &v = voices[0];
        bool legato = v.live && v.keyDown;
        startVoice(v, note, velocity, !legato);
        return;
    }
    int8_t i = findVoice(note);
    startVoice(voices[i >= 0 ? i : allocVoice()], note, velocity, true);
}

void PDEngine::noteOff(uint8_t note)
{
    if (mono)
    {
        for (uint8_t i = 0; i < heldCount; i++)
            if (heldNotes[i] == note)
            {
                memmove(&heldNotes[i], &heldNotes[i + 1], heldCount - i - 1);
                heldCount--;
                break;
            }
        PDVoice &v = voices[0];
        if (!v.live || !v.keyDown || v.note != note)
            return;
        if (heldCount > 0) // Back to the last note still held
        {
            v.note = heldNotes[heldCount - 1];
            lastPitch = v.note;
            return;
        }
        v.keyDown = false;
        if (sustainPedal)
            v.sustained = true;
        else
            releaseVoice(v);
        return;
    }
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
    {
        PDVoice &v = voices[i];
        if (v.live && v.keyDown && v.note == note)
        {
            v.keyDown = false;
            if (sustainPedal)
                v.sustained = true;
            else
                releaseVoice(v);
        }
    }
}

void PDEngine::setSustain(bool on)
{
    sustainPedal = on;
    if (on)
        return;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
    {
        PDVoice &v = voices[i];
        if (v.live && v.sustained && !v.keyDown)
        {
            v.sustained = false;
            releaseVoice(v);
        }
    }
}

void PDEngine::allNotesOff()
{
    heldCount = 0;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        if (voices[i].live)
        {
            voices[i].keyDown = false;
            voices[i].sustained = false;
            releaseVoice(voices[i]);
        }
}

void PDEngine::panic()
{
    heldCount = 0;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        voices[i].live = false;
}

uint8_t PDEngine::notesPlaying() const
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        n += voices[i].live;
    return n;
}

void PDEngine::stopOldestVoice()
{
    int8_t oldest = -1;
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        if (voices[i].live && (oldest < 0 || voices[i].age < voices[oldest].age))
            oldest = i;
    if (oldest >= 0)
        voices[oldest].live = false;
}

// ---- Rendering ----

static inline float lfoValue(uint8_t wave, float ph)
{
    switch (wave)
    {
    case 2: // Saw up
        return 2.0f * ph - 1.0f;
    case 3: // Saw down
        return 1.0f - 2.0f * ph;
    case 4: // Square
        return ph < 0.5f ? 1.0f : -1.0f;
    default: // Triangle
        return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    }
}

void PDEngine::renderVoice(PDVoice &v, float *out, uint16_t n)
{
    const bool ring = lineCount == 2 && pdIsRingMod(tone.modulation);
    const bool noise = lineCount == 2 && pdIsNoiseMod(tone.modulation);
    const bool mute1 = lineCount == 2 && tone.muteLine1 && (ring || noise);
    const float wheelAmt = wheel * wheelRange, atAmt = pressure * atRange;
    float vibCtrl = 0.0f, timbre = 0.0f, tremolo = 0.0f;
    if (wheelTarget & PD_TARGET_VIBRATO)
        vibCtrl += wheelAmt;
    if (atTarget & PD_TARGET_VIBRATO)
        vibCtrl += atAmt;
    if (wheelTarget & PD_TARGET_TIMBRE)
        timbre += wheelAmt;
    if (atTarget & PD_TARGET_TIMBRE)
        timbre += atAmt;
    if (wheelTarget & PD_TARGET_TREMOLO)
        tremolo += wheelAmt;
    if (atTarget & PD_TARGET_TREMOLO)
        tremolo += atAmt;
    if (timbre > 1.0f)
        timbre = 1.0f;
    if (tremolo > 1.0f)
        tremolo = 1.0f;

    for (uint16_t start = 0; start < n && v.live; start += PD_SUBBLOCK)
    {
        uint16_t len = n - start < PD_SUBBLOCK ? n - start : PD_SUBBLOCK;

        // Pitch: portamento and vibrato
        v.pitch += (v.note - v.pitch) * glideCoeff;
        float lfo = lfoValue(tone.vibWave, v.vibPhase);
        v.vibPhase += vibInc * len;
        if (v.vibPhase >= 1.0f)
            v.vibPhase -= 1.0f;
        float vib = vibCtrl * WHEEL_VIB_SEMIS;
        if (v.vibDelay > len)
            v.vibDelay -= len;
        else
        {
            v.vibDelay = 0;
            vib += vibDepthSemis;
        }
        float basePitch = v.pitch + tone.octave * 12.0f + bendSemis + masterTune + vib * lfo;
        float gain = v.ampScale * (1.0f - tremolo * 0.5f * (1.0f + lfo)) * (lineCount == 2 ? DUAL_LINE_GAIN : 1.0f);

        Warp warp[2][2] = {};
        float aStart[2], aStep[2];
        uint8_t window[2];
        bool twoWaves[2];
        bool allDone = true;
        for (uint8_t l = 0; l < lineCount; l++)
        {
            PDLineState &ls = v.ln[l];
            const PDLine &src = *lineSrc[l];
            float a0 = dcaGain(ls.env[PDENV_DCA].level);
            envAdvance(ls.env[PDENV_DCA], src.env[PDENV_DCA], PDENV_DCA, ls.dcaTimeScale, len);
            envAdvance(ls.env[PDENV_DCW], src.env[PDENV_DCW], PDENV_DCW, 1.0f, len);
            envAdvance(ls.env[PDENV_DCO], src.env[PDENV_DCO], PDENV_DCO, 1.0f, len);
            float a1 = ls.env[PDENV_DCA].done ? 0.0f : dcaGain(ls.env[PDENV_DCA].level);
            if (!ls.env[PDENV_DCA].done)
                allDone = false;
            aStart[l] = a0 * gain;
            aStep[l] = (a1 - a0) * gain / len;

            float semis = basePitch + dcoSemitones(ls.env[PDENV_DCO].level) + (l == 1 ? detuneSemis : 0.0f);
            float freq = 440.0f * exp2f((semis - 69.0f) / 12.0f);
            float cps = freq / fs; // Cycles per sample
            if (cps > 0.49f)
                cps = 0.49f;
            ls.phaseInc = (uint32_t)(cps * 4294967296.0f);

            float d = ls.env[PDENV_DCW].level * ls.dcwScale;
            d += (1.0f - d) * timbre;
            if (d > 1.0f)
                d = 1.0f;
            prepWarp(warp[l][0], src.wave1, d, cps);
            twoWaves[l] = src.wave2On;
            if (src.wave2On)
                prepWarp(warp[l][1], src.wave2, d, cps);
            window[l] = src.window;
        }
        if (allDone)
        {
            v.live = false;
            return;
        }

        float *o = out + start;
        if (lineCount == 1)
        {
            PDLineState &ls = v.ln[0];
            float a = aStart[0];
            for (uint16_t i = 0; i < len; i++)
            {
                uint32_t prev = ls.phase;
                ls.phase += ls.phaseInc;
                if (ls.phase < prev)
                    ls.oddCycle = !ls.oddCycle;
                float x = ls.phase * 2.3283064e-10f;
                const Warp &w = (twoWaves[0] && ls.oddCycle) ? warp[0][1] : warp[0][0];
                o[i] += lineOutput(w, window[0], x) * a;
                a += aStep[0];
            }
        }
        else
        {
            PDLineState &l0 = v.ln[0], &l1 = v.ln[1];
            float a0 = aStart[0], a1 = aStart[1];
            for (uint16_t i = 0; i < len; i++)
            {
                uint32_t prev = l0.phase;
                l0.phase += l0.phaseInc;
                if (l0.phase < prev)
                    l0.oddCycle = !l0.oddCycle;
                prev = l1.phase;
                l1.phase += l1.phaseInc;
                if (l1.phase < prev)
                    l1.oddCycle = !l1.oddCycle;
                const Warp &w0 = (twoWaves[0] && l0.oddCycle) ? warp[0][1] : warp[0][0];
                const Warp &w1 = (twoWaves[1] && l1.oddCycle) ? warp[1][1] : warp[1][0];
                float s0 = lineOutput(w0, window[0], l0.phase * 2.3283064e-10f);
                float s1 = lineOutput(w1, window[1], l1.phase * 2.3283064e-10f) * a1;
                if (ring)
                    s1 *= s0;
                else if (noise)
                {
                    v.noise = v.noise * 1664525u + 1013904223u;
                    s1 *= (int32_t)v.noise * 4.6566129e-10f;
                }
                o[i] += (mute1 ? 0.0f : s0 * a0) + s1;
                a0 += aStep[0];
                a1 += aStep[1];
            }
        }
    }
}

void PDEngine::render(float *out, uint16_t n)
{
    memset(out, 0, n * sizeof(float));
    for (uint8_t i = 0; i < PD_MAX_VOICES; i++)
        if (voices[i].live)
            renderVoice(voices[i], out, n);
    // DC blocker: phase distortion waves aren't centred, and their level changes with the envelopes
    float x1 = dcBlockX, y1 = dcBlockY;
    for (uint16_t i = 0; i < n; i++)
    {
        float x = out[i];
        float y = x - x1 + DC_BLOCK * y1;
        x1 = x;
        y1 = y;
        out[i] = y;
    }
    dcBlockX = x1;
    dcBlockY = y1;
}
