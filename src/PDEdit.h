/*
  Momentum-PD: editing the tone with the four encoders.

  On the line pages the top left encoder selects the line (1 or 2), and the page stays the
  same when it changes, so the lines can be compared. Envelopes are edited a step at a time,
  as on a CZ: one encoder selects the step (1 to the end step), two set its rate and level.
  Sustain and end are on the next page.

  Tone parameters use encoder codes PD_PARAM_BASE + id (see PD_PARAMS). They don't go
  through myControlChange(): pdEncoderTurn() and pdEncoderPush() handle them.
*/
#ifndef MOMENTUM_PD_EDIT_H
#define MOMENTUM_PD_EDIT_H

#include "PDCodes.h"

uint8_t pdLine = 0;               // Line being edited, 0-1
uint8_t pdStep[3] = {0, 0, 0};    // Step being edited of each envelope (PDEnvKind), 0-7

typedef enum PDKind : uint8_t
{
    PDK_TONE,    // Tone parameter: index = PDP id
    PDK_LINE,    // Line parameter: index = PDP id
    PDK_RATE,    // Rate of the step being edited: index = PDEnvKind
    PDK_LEVEL,   // Level of the step being edited
    PDK_SUSTAIN, // Sustain step: 0 none, 1-8
    PDK_END,     // End step: 0-7
    PDK_MW_RANGE, // Mod wheel range (patch, not tone)
    PDK_MW_TARGET,
    PDK_AT_RANGE, // Aftertouch range
    PDK_AT_TARGET,
    PDK_VEL, // Velocity sensitivity: index 0 amp, 1 timbre
} PDKind;

typedef enum PDFormat : uint8_t
{
    PDF_NUM,     // 0..max
    PDF_PLUS1,   // 1..max+1
    PDF_SUSTAIN, // Off, 1-8
    PDF_LINESEL, // 1, 2, 1+1', 1+2'
    PDF_OCTAVE,  // -1, 0, +1
    PDF_SIGN,    // +, -
    PDF_VIBWAVE, // Triangle...
    PDF_MOD,     // Off, Ring, Noise
    PDF_LINE1,   // On, Muted
    PDF_WAVE,    // 1 Saw ... 8 Reso Trap
    PDF_WAVE2,   // Off, 1 Saw ...
    PDF_TARGET,  // Controller target bits
} PDFormat;

typedef struct PDParamDef
{
    const char *name;
    PDKind kind;
    uint8_t index;
    uint8_t max;
    uint8_t defaultValue; // Encoder push, as in the init tone
    PDFormat format;
} PDParamDef;

const PDParamDef PD_PARAMS[PDP_COUNT] = {
    {"Line Select", PDK_TONE, PDP_LINESELECT, 3, 0, PDF_LINESEL},
    {"Octave", PDK_TONE, PDP_OCTAVE, 2, 1, PDF_OCTAVE},
    {"Detune", PDK_TONE, PDP_DETUNE_DIR, 1, 0, PDF_SIGN},
    {"Octave", PDK_TONE, PDP_DETUNE_OCT, 3, 0, PDF_NUM},
    {"Note", PDK_TONE, PDP_DETUNE_NOTE, 11, 0, PDF_NUM},
    {"Fine", PDK_TONE, PDP_DETUNE_FINE, 60, 0, PDF_NUM},
    {"Wave", PDK_TONE, PDP_VIB_WAVE, 3, 0, PDF_VIBWAVE},
    {"Delay", PDK_TONE, PDP_VIB_DELAY, 99, 0, PDF_NUM},
    {"Rate", PDK_TONE, PDP_VIB_RATE, 99, 50, PDF_NUM},
    {"Depth", PDK_TONE, PDP_VIB_DEPTH, 99, 0, PDF_NUM},
    {"Modulation", PDK_TONE, PDP_MODULATION, 2, 0, PDF_MOD},
    {"Line 1 Out", PDK_TONE, PDP_LINE1_OUT, 1, 0, PDF_LINE1},
    {"Wave 1", PDK_LINE, PDP_WAVE1, 7, 0, PDF_WAVE},
    {"Wave 2", PDK_LINE, PDP_WAVE2, 8, 0, PDF_WAVE2},
    {"Key Follow", PDK_LINE, PDP_KF_DCA, 9, 0, PDF_NUM},
    {"Key Follow", PDK_LINE, PDP_KF_DCW, 9, 0, PDF_NUM},
    {"Rate", PDK_RATE, PDENV_DCO, 99, 50, PDF_NUM},
    {"Level", PDK_LEVEL, PDENV_DCO, 99, 0, PDF_NUM},
    {"Sustain", PDK_SUSTAIN, PDENV_DCO, 8, 0, PDF_SUSTAIN},
    {"End", PDK_END, PDENV_DCO, 7, 1, PDF_PLUS1},
    {"Rate", PDK_RATE, PDENV_DCW, 99, 50, PDF_NUM},
    {"Level", PDK_LEVEL, PDENV_DCW, 99, 0, PDF_NUM},
    {"Sustain", PDK_SUSTAIN, PDENV_DCW, 8, 0, PDF_SUSTAIN},
    {"End", PDK_END, PDENV_DCW, 7, 1, PDF_PLUS1},
    {"Rate", PDK_RATE, PDENV_DCA, 99, 50, PDF_NUM},
    {"Level", PDK_LEVEL, PDENV_DCA, 99, 99, PDF_NUM},
    {"Sustain", PDK_SUSTAIN, PDENV_DCA, 8, 0, PDF_SUSTAIN},
    {"End", PDK_END, PDENV_DCA, 7, 1, PDF_PLUS1},
    {"Wheel Range", PDK_MW_RANGE, 0, 99, 50, PDF_NUM},
    {"Wheel Dest", PDK_MW_TARGET, 0, 7, 1, PDF_TARGET},
    {"AT Range", PDK_AT_RANGE, 0, 99, 0, PDF_NUM},
    {"AT Dest", PDK_AT_TARGET, 0, 7, 0, PDF_TARGET},
    {"Vel Amp", PDK_VEL, 0, 9, 0, PDF_NUM},
    {"Vel Timbre", PDK_VEL, 1, 9, 0, PDF_NUM},
};

const char *PD_WAVE_STR[8] = {"1 Saw", "2 Square", "3 Pulse", "4 Dbl Sine", "5 Saw-Pulse", "6 Reso Saw", "7 Reso Tri", "8 Reso Trap"};
const char *PD_LINESEL_STR[4] = {"1", "2", "1+1'", "1+2'"};
const char *PD_VIBWAVE_STR[4] = {"Triangle", "Saw Up", "Saw Down", "Square"};
const char *PD_MOD_STR[3] = {"Off", "Ring", "Noise"};
const char *PD_TARGET_STR[8] = {"Off", "Vibrato", "Timbre", "Vib+Timbre", "Tremolo", "Vib+Trem", "Timb+Trem", "All"};
const char *PD_ENV_NAME[3] = {"Pitch", "Timbre", "Amp"};

// Front panel wave 1-8 of a waveform code, with the line's window for the resonance waves.
// 0 for a SysEx only wave.
FLASHMEM uint8_t pdPanelOf(uint8_t code, uint8_t window)
{
    if (code == PDW_MULTI_SINE)
        return (window >= 1 && window <= 3) ? 5 + window : 0;
    return pdPanelWave(code, PDWIN_NONE);
}

FLASHMEM bool pdIsReso(uint8_t code) { return code == PDW_MULTI_SINE; }

const PDLine &pdEditLine() { return groupvec[activeGroupIndex]->getTone().line[pdLine]; }

FLASHMEM uint8_t pdGet(uint8_t id)
{
    VoiceGroup *vg = groupvec[activeGroupIndex];
    const PDTone &t = vg->getTone();
    const PDLine &ln = t.line[pdLine];
    const PDParamDef &p = PD_PARAMS[id];
    switch (p.kind)
    {
    case PDK_TONE:
        switch (id)
        {
        case PDP_LINESELECT:
            return t.lineSelect;
        case PDP_OCTAVE:
            return t.octave + 1;
        case PDP_DETUNE_DIR:
            return t.detuneDown;
        case PDP_DETUNE_OCT:
            return t.detuneOct;
        case PDP_DETUNE_NOTE:
            return t.detuneNote;
        case PDP_DETUNE_FINE:
            return t.detuneFine;
        case PDP_VIB_WAVE:
            return t.vibWave - 1;
        case PDP_VIB_DELAY:
            return t.vibDelay;
        case PDP_VIB_RATE:
            return t.vibRate;
        case PDP_VIB_DEPTH:
            return t.vibDepth;
        case PDP_MODULATION:
            return pdIsRingMod(t.modulation) ? 1 : (pdIsNoiseMod(t.modulation) ? 2 : 0);
        case PDP_LINE1_OUT:
            return t.muteLine1;
        }
        return 0;
    case PDK_LINE:
        switch (id)
        {
        case PDP_WAVE1:
        {
            uint8_t w = pdPanelOf(ln.wave1, ln.window);
            return w ? w - 1 : 0;
        }
        case PDP_WAVE2:
            return ln.wave2On ? pdPanelOf(ln.wave2, ln.window) : 0;
        case PDP_KF_DCA:
            return ln.keyFollowDCA;
        case PDP_KF_DCW:
            return ln.keyFollowDCW;
        }
        return 0;
    case PDK_RATE:
        return ln.env[p.index].rate[pdStep[p.index]];
    case PDK_LEVEL:
        return ln.env[p.index].level[pdStep[p.index]];
    case PDK_SUSTAIN:
        return ln.env[p.index].sustain == PD_NO_SUSTAIN ? 0 : ln.env[p.index].sustain + 1;
    case PDK_END:
        return ln.env[p.index].end;
    case PDK_MW_RANGE:
        return currentPatch.ModWheelRange;
    case PDK_MW_TARGET:
        return currentPatch.ModWheelTarget;
    case PDK_AT_RANGE:
        return currentPatch.AftertouchRange;
    case PDK_AT_TARGET:
        return currentPatch.AftertouchTarget;
    case PDK_VEL:
        return p.index == 0 ? currentPatch.VelocityAmp : currentPatch.VelocityTimbre;
    }
    return 0;
}

// The window of a line follows its resonance wave: there's one window a line, so two
// resonance waves on a line are the same one (as a CZ, which only offers those pairs)
FLASHMEM void pdFixWindow(PDLine &ln, uint8_t setPanel)
{
    if (setPanel >= 6)
        ln.window = setPanel - 5;
    else if (!pdIsReso(ln.wave1) && !(ln.wave2On && pdIsReso(ln.wave2)))
        ln.window = PDWIN_NONE;
}

FLASHMEM void pdSet(uint8_t id, uint8_t value)
{
    VoiceGroup *vg = groupvec[activeGroupIndex];
    const PDParamDef &p = PD_PARAMS[id];
    if (value > p.max)
        value = p.max;
    switch (p.kind)
    {
    case PDK_MW_RANGE:
    case PDK_MW_TARGET:
        p.kind == PDK_MW_RANGE ? currentPatch.ModWheelRange = value : currentPatch.ModWheelTarget = value;
        vg->setModWheelController(currentPatch.ModWheelRange, currentPatch.ModWheelTarget);
        return;
    case PDK_AT_RANGE:
    case PDK_AT_TARGET:
        p.kind == PDK_AT_RANGE ? currentPatch.AftertouchRange = value : currentPatch.AftertouchTarget = value;
        vg->setAftertouchController(currentPatch.AftertouchRange, currentPatch.AftertouchTarget);
        return;
    case PDK_VEL:
        p.index == 0 ? currentPatch.VelocityAmp = value : currentPatch.VelocityTimbre = value;
        vg->setVelocitySens(currentPatch.VelocityAmp, currentPatch.VelocityTimbre);
        return;
    default:
        break;
    }

    AudioUpdateLock lock; // The engine plays from the tone
    PDTone &t = vg->editTone();
    PDLine &ln = t.line[pdLine];
    switch (p.kind)
    {
    case PDK_TONE:
        switch (id)
        {
        case PDP_LINESELECT:
            t.lineSelect = value;
            break;
        case PDP_OCTAVE:
            t.octave = (int8_t)value - 1;
            break;
        case PDP_DETUNE_DIR:
            t.detuneDown = value;
            break;
        case PDP_DETUNE_OCT:
            t.detuneOct = value;
            break;
        case PDP_DETUNE_NOTE:
            t.detuneNote = value;
            break;
        case PDP_DETUNE_FINE:
            t.detuneFine = value;
            break;
        case PDP_VIB_WAVE:
            t.vibWave = value + 1;
            break;
        case PDP_VIB_DELAY:
            t.vibDelay = value;
            break;
        case PDP_VIB_RATE:
            t.vibRate = value;
            break;
        case PDP_VIB_DEPTH:
            t.vibDepth = value;
            break;
        case PDP_MODULATION:
        {
            const uint8_t codes[3] = {PDMOD_OFF, PDMOD_RING, PDMOD_NOISE};
            t.modulation = codes[value];
            break;
        }
        case PDP_LINE1_OUT:
            t.muteLine1 = value;
            break;
        }
        break;
    case PDK_LINE:
        switch (id)
        {
        case PDP_WAVE1:
            ln.wave1 = pdWaveCode(value + 1);
            pdFixWindow(ln, value + 1);
            break;
        case PDP_WAVE2:
            ln.wave2On = value > 0;
            if (value > 0)
                ln.wave2 = pdWaveCode(value);
            pdFixWindow(ln, value);
            break;
        case PDP_KF_DCA:
            ln.keyFollowDCA = value;
            break;
        case PDP_KF_DCW:
            ln.keyFollowDCW = value;
            break;
        }
        break;
    case PDK_RATE:
        ln.env[p.index].rate[pdStep[p.index]] = value;
        break;
    case PDK_LEVEL:
        ln.env[p.index].level[pdStep[p.index]] = value;
        break;
    case PDK_SUSTAIN:
    {
        PDEnv &e = ln.env[p.index];
        if (value > e.end)
            value = e.end;
        e.sustain = value == 0 ? PD_NO_SUSTAIN : value - 1;
        break;
    }
    case PDK_END:
    {
        PDEnv &e = ln.env[p.index];
        e.end = value;
        if (e.sustain != PD_NO_SUSTAIN && e.sustain >= e.end)
            e.sustain = PD_NO_SUSTAIN; // The sustain step comes before the end
        if (pdStep[p.index] > e.end)
            pdStep[p.index] = e.end;
        break;
    }
    default:
        break;
    }
    vg->toneChanged();
}

FLASHMEM String pdValueStr(uint8_t id, uint8_t v)
{
    switch (PD_PARAMS[id].format)
    {
    case PDF_PLUS1:
        return String(v + 1);
    case PDF_SUSTAIN:
        return v == 0 ? String(F("Off")) : String(v);
    case PDF_LINESEL:
        return PD_LINESEL_STR[v & 3];
    case PDF_OCTAVE:
        return v == 1 ? String("0") : (v > 1 ? String("+1") : String("-1"));
    case PDF_SIGN:
        return v ? F("-") : F("+");
    case PDF_VIBWAVE:
        return PD_VIBWAVE_STR[v & 3];
    case PDF_MOD:
        return PD_MOD_STR[v < 3 ? v : 0];
    case PDF_LINE1:
        return v ? F("Muted") : F("On");
    case PDF_WAVE:
        if (id == PDP_WAVE1 && pdPanelOf(pdEditLine().wave1, pdEditLine().window) == 0)
            return F("SysEx"); // A wave the CZ front panel doesn't have
        return PD_WAVE_STR[v & 7];
    case PDF_WAVE2:
        if (v > 0 && pdPanelOf(pdEditLine().wave2, pdEditLine().window) == 0)
            return F("SysEx");
        return v == 0 ? String(F("Off")) : String(PD_WAVE_STR[(v - 1) & 7]);
    case PDF_TARGET:
        return PD_TARGET_STR[v & 7];
    default:
        return String(v);
    }
}

FLASHMEM void pdAssignStrings()
{
    for (uint8_t i = 0; i < PDP_COUNT; i++)
        ParameterStrMap[PD_PARAM_BASE + i] = PD_PARAMS[i].name;
    ParameterStrMap[pdLineSelectEnc] = "Line";
    ParameterStrMap[pdStepDCO] = "Step";
    ParameterStrMap[pdStepDCW] = "Step";
    ParameterStrMap[pdStepDCA] = "Step";
    ParameterStrMap[CCglide] = "Portamento";
    ParameterStrMap[pitchbendrange] = "Bend Range";
    ParameterStrMap[CCmonomode] = "Mono";
    ParameterStrMap[syxPage] = "CZ .syx";
    ParameterStrMap[syxImport] = "Import File";
    ParameterStrMap[vbOpen] = "CZ Tones";
    ParameterStrMap[vbFile] = "File";
    ParameterStrMap[vbVoice] = "Tone";
    ParameterStrMap[vbSave] = "Save";
}

FLASHMEM void configurePD(EncoderMappingStruct *enc, uint8_t id, State st)
{
    const PDParamDef &p = PD_PARAMS[id];
    enc->active = true;
    enc->Parameter = PD_PARAM_BASE + id;
    enc->ShowValue = true;
    enc->Value = pdGet(id);
    enc->DefaultValue = p.defaultValue;
    enc->Range = p.max;
    if (p.kind == PDK_SUSTAIN) // Sustain comes before the end step
        enc->Range = pdEditLine().env[p.index].end;
    enc->Counter = 0;
    enc->ValueStr = pdValueStr(id, enc->Value);
    enc->ParameterStr = p.name;
    enc->Push = true;
    enc->PushAction = st;
}

// The envelope kind of a step selector code
FLASHMEM uint8_t pdStepKind(uint8_t code) { return code - pdStepDCO; }

// Selectors: line 1-2 or step 1 to the end step, Value is 0 based
FLASHMEM void configurePDSelect(EncoderMappingStruct *enc, uint8_t code, State st)
{
    uint8_t current, range;
    if (code == pdLineSelectEnc)
    {
        current = pdLine;
        range = 1;
    }
    else
    {
        uint8_t kind = pdStepKind(code);
        range = pdEditLine().env[kind].end;
        if (pdStep[kind] > range)
            pdStep[kind] = range;
        current = pdStep[kind];
    }
    enc->active = true;
    enc->Parameter = code;
    enc->ShowValue = true;
    enc->Value = current;
    enc->DefaultValue = 0;
    enc->Range = range;
    enc->Counter = 0;
    enc->ValueStr = String(current + 1);
    enc->ParameterStr = ParameterStrMap[code];
    enc->Push = true;
    enc->PushAction = st;
}

// Patch level controls on the Ctrl page (MIDI CCs, through myControlChange())
FLASHMEM void configurePDCC(EncoderMappingStruct *enc, uint8_t cc, uint8_t value, uint8_t range, uint8_t defaultValue, String str, State st)
{
    enc->active = true;
    enc->Parameter = cc;
    enc->ShowValue = true;
    enc->Value = value;
    enc->DefaultValue = defaultValue;
    enc->Range = range;
    enc->Counter = 0;
    enc->ValueStr = str;
    enc->ParameterStr = ParameterStrMap[cc];
    enc->Push = true;
    enc->PushAction = st;
}

FLASHMEM void configurePitchBendRange(EncoderMappingStruct *enc, State st)
{
    configurePDCC(enc, pitchbendrange, currentPatch.PitchBend, 12, 2, String(currentPatch.PitchBend), st);
}

FLASHMEM void configureMonoMode(EncoderMappingStruct *enc, State st)
{
    configurePDCC(enc, CCmonomode, currentPatch.MonophonicMode, 1, 0, currentPatch.MonophonicMode ? F("On") : F("Off"), st);
}

FLASHMEM void configurePortamento(EncoderMappingStruct *enc, State st)
{
    uint8_t v = (currentPatch.PortamentoTime * 127 + 98) / 99;
    configurePDCC(enc, CCglide, v, 127, 0, currentPatch.PortamentoTime == 0 ? String(F("Off")) : String(currentPatch.PortamentoTime), st);
}

#include "CZSyx.h"

// The encoders of the tone pages
FLASHMEM bool setPDEncodersState(State s)
{
    switch (s)
    {
    case State::SYXPAGE:
        configureSyxPage();
        return true;
    case State::VOICEBROWSER:
        configureVoiceBrowserPage();
        return true;
    case State::DCOPAGE1:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePD(&encMap[ENC_TR], PDP_WAVE1, s);
        configurePD(&encMap[ENC_BL], PDP_WAVE2, s);
        configurePD(&encMap[ENC_BR], PDP_OCTAVE, s);
        return true;
    case State::DCOPAGE2:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePDSelect(&encMap[ENC_TR], pdStepDCO, s);
        configurePD(&encMap[ENC_BL], PDP_DCO_RATE, s);
        configurePD(&encMap[ENC_BR], PDP_DCO_LEVEL, s);
        return true;
    case State::DCOPAGE3:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configureOff(&encMap[ENC_TR]);
        configurePD(&encMap[ENC_BL], PDP_DCO_SUSTAIN, s);
        configurePD(&encMap[ENC_BR], PDP_DCO_END, s);
        return true;
    case State::LINEPAGE1:
        configurePD(&encMap[ENC_TL], PDP_LINESELECT, s);
        configurePD(&encMap[ENC_TR], PDP_MODULATION, s);
        configureOff(&encMap[ENC_BL]);
        configurePD(&encMap[ENC_BR], PDP_LINE1_OUT, s);
        return true;
    case State::LINEPAGE2:
        configurePD(&encMap[ENC_TL], PDP_DETUNE_DIR, s);
        configurePD(&encMap[ENC_TR], PDP_DETUNE_OCT, s);
        configurePD(&encMap[ENC_BL], PDP_DETUNE_NOTE, s);
        configurePD(&encMap[ENC_BR], PDP_DETUNE_FINE, s);
        return true;
    case State::DCWPAGE1:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePDSelect(&encMap[ENC_TR], pdStepDCW, s);
        configurePD(&encMap[ENC_BL], PDP_DCW_RATE, s);
        configurePD(&encMap[ENC_BR], PDP_DCW_LEVEL, s);
        return true;
    case State::DCWPAGE2:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePD(&encMap[ENC_TR], PDP_KF_DCW, s);
        configurePD(&encMap[ENC_BL], PDP_DCW_SUSTAIN, s);
        configurePD(&encMap[ENC_BR], PDP_DCW_END, s);
        return true;
    case State::VIBPAGE:
        configurePD(&encMap[ENC_TL], PDP_VIB_WAVE, s);
        configurePD(&encMap[ENC_TR], PDP_VIB_DELAY, s);
        configurePD(&encMap[ENC_BL], PDP_VIB_RATE, s);
        configurePD(&encMap[ENC_BR], PDP_VIB_DEPTH, s);
        return true;
    case State::CTRLPAGE1:
        configurePitchBendRange(&encMap[ENC_TL], s);
        configureMonoMode(&encMap[ENC_TR], s);
        configurePortamento(&encMap[ENC_BL], s);
        configureOff(&encMap[ENC_BR]);
        return true;
    case State::CTRLPAGE2:
        configurePD(&encMap[ENC_TL], PDP_MWRANGE, s);
        configurePD(&encMap[ENC_TR], PDP_MWTARGET, s);
        configurePD(&encMap[ENC_BL], PDP_ATRANGE, s);
        configurePD(&encMap[ENC_BR], PDP_ATTARGET, s);
        return true;
    case State::DCAPAGE1:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePDSelect(&encMap[ENC_TR], pdStepDCA, s);
        configurePD(&encMap[ENC_BL], PDP_DCA_RATE, s);
        configurePD(&encMap[ENC_BR], PDP_DCA_LEVEL, s);
        return true;
    case State::DCAPAGE2:
        configurePDSelect(&encMap[ENC_TL], pdLineSelectEnc, s);
        configurePD(&encMap[ENC_TR], PDP_KF_DCA, s);
        configurePD(&encMap[ENC_BL], PDP_DCA_SUSTAIN, s);
        configurePD(&encMap[ENC_BR], PDP_DCA_END, s);
        return true;
    case State::DCAPAGE3:
        configurePD(&encMap[ENC_TL], PDP_VEL_AMP, s);
        configurePD(&encMap[ENC_TR], PDP_VEL_TIMBRE, s);
        configureOff(&encMap[ENC_BL]);
        configureOff(&encMap[ENC_BR]);
        return true;
    default:
        return false;
    }
}

// Turning an encoder with a tone parameter or selector. Returns false if it isn't one.
// newDelta is from encScaling(), which has already moved enc->Value within its range.
FLASHMEM bool pdEncoderTurn(EncoderMappingStruct *enc, int8_t newDelta)
{
    uint8_t code = enc->Parameter;
    if (isPDSelect(code))
    {
        if (newDelta == 0)
            return true;
        if (code == pdLineSelectEnc)
            pdLine = enc->Value;
        else
            pdStep[pdStepKind(code)] = enc->Value;
        setPDEncodersState(state); // Other encoders now show this line/step
        return true;
    }
    if (!isPDParam(code))
        return false;
    if (newDelta == 0)
        return true;
    uint8_t id = code - PD_PARAM_BASE;
    pdSet(id, enc->Value);
    enc->ValueStr = pdValueStr(id, enc->Value);
    // The end step limits the step selector, and waves share a window: show the page again
    if (PD_PARAMS[id].kind == PDK_END || id == PDP_WAVE1 || id == PDP_WAVE2)
        setPDEncodersState(state);
    return true;
}

// Pushing an encoder with a tone parameter: back to its default. Returns false if it isn't one.
FLASHMEM bool pdEncoderPush(EncoderMappingStruct *enc)
{
    uint8_t code = enc->Parameter;
    if (isPDSelect(code))
        return true; // Nothing to reset
    if (!isPDParam(code))
        return false;
    uint8_t id = code - PD_PARAM_BASE;
    enc->Value = enc->DefaultValue;
    pdSet(id, enc->Value);
    enc->ValueStr = pdValueStr(id, enc->Value);
    if (PD_PARAMS[id].kind == PDK_END || id == PDP_WAVE1 || id == PDP_WAVE2)
        setPDEncodersState(state);
    return true;
}

#endif
