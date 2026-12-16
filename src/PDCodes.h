/*
  Momentum-PD: encoder codes and ids of the tone parameters (see PDEdit.h)
*/
#ifndef MOMENTUM_PD_CODES_H
#define MOMENTUM_PD_CODES_H

#define pdLineSelectEnc 194 // Line being edited, 1-2
#define pdStepDCO 195       // Envelope step being edited, 1-8, of each envelope
#define pdStepDCW 196
#define pdStepDCA 197
#define syxPage 198   // Edit Banks: open the CZ .syx page
#define syxImport 199 // .syx page: choose a file / import it
#define PD_PARAM_BASE 200
// Tone browser (Recall page): codes after the tone parameters (200 to 200 + PDP_COUNT - 1)
#define vbOpen 240  // Recall page: open the tone browser
#define vbFile 241  // Tone browser: choose a .syx file
#define vbVoice 242 // Tone browser: choose a tone (plays it), push to keep it
#define vbSave 243  // Tone browser: save the tone as a patch

enum PDParamId
{
    // Tone
    PDP_LINESELECT,
    PDP_OCTAVE,
    PDP_DETUNE_DIR,
    PDP_DETUNE_OCT,
    PDP_DETUNE_NOTE,
    PDP_DETUNE_FINE,
    PDP_VIB_WAVE,
    PDP_VIB_DELAY,
    PDP_VIB_RATE,
    PDP_VIB_DEPTH,
    PDP_MODULATION,
    PDP_LINE1_OUT, // SysEx only on a CZ: line 1 muted, only the modulated line sounds
    // Line being edited
    PDP_WAVE1,
    PDP_WAVE2,
    PDP_KF_DCA,
    PDP_KF_DCW,
    // Envelopes of the line being edited: the step being edited
    PDP_DCO_RATE,
    PDP_DCO_LEVEL,
    PDP_DCO_SUSTAIN,
    PDP_DCO_END,
    PDP_DCW_RATE,
    PDP_DCW_LEVEL,
    PDP_DCW_SUSTAIN,
    PDP_DCW_END,
    PDP_DCA_RATE,
    PDP_DCA_LEVEL,
    PDP_DCA_SUSTAIN,
    PDP_DCA_END,
    // Patch (not part of a CZ tone)
    PDP_MWRANGE,
    PDP_MWTARGET,
    PDP_ATRANGE,
    PDP_ATTARGET,
    PDP_VEL_AMP,
    PDP_VEL_TIMBRE,
    PDP_COUNT
};

static_assert(PD_PARAM_BASE + PDP_COUNT <= vbOpen, "Tone parameter codes run into the tone browser codes");

inline bool isPDParam(uint8_t code) { return code >= PD_PARAM_BASE && code < PD_PARAM_BASE + PDP_COUNT; }
inline bool isPDSelect(uint8_t code) { return code >= pdLineSelectEnc && code <= pdStepDCA; }

#endif
