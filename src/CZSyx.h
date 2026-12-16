/*
  Momentum-PD: CZ .syx files on the SD card (the file list, the page encoders and the tone
  browser's data). Importing is in CZSysex.h, run from loop(); browsing in PDVoiceBrowser.h.

  .syx files go in the /SYX folder of the SD card. A file holds one or more CZ tone dumps,
  from a CZ-101/1000/3000/5000 (264 bytes each) or a CZ-1 (296 bytes each, with a name).
  See CZParse.h.
*/
#ifndef MOMENTUM_CZ_SYX_H
#define MOMENTUM_CZ_SYX_H

#include <vector>
#include <algorithm>
#include "CZParse.h"

#define SYX_FOLDER "/SYX"
#define SYX_MAX_FILES 100
#define CZ_SYX_MAX_BYTES 40000 // Over 128 CZ-1 tones
#define CZ_MAX_TONES 128

std::vector<String> syxFiles; // Names of the .syx files in SYX_FOLDER, sorted
uint8_t syxFileIndex = 0;
String syxStatus = "";                    // Result of the last import, shown on the page
volatile bool syxImportRequested = false; // Acted on from loop(): SD card writes take a while

// Progress of a job that takes seconds (a file of tones imported is saved as many patches),
// drawn over the page by the display thread
struct PDProgress
{
    volatile bool active = false;
    const char *title = "";
    volatile uint8_t done = 0;
    uint8_t total = 0;
} pdProgress;

FLASHMEM void pdProgressStart(const char *title, uint8_t total)
{
    pdProgress.title = title;
    pdProgress.done = 0;
    pdProgress.total = total;
    pdProgress.active = true;
    threads.yield(); // Let the display show it
}

FLASHMEM void pdProgressStep(uint8_t done)
{
    pdProgress.done = done;
    threads.yield(); // The job holds the display lock while it saves: let the display draw between
}

FLASHMEM void pdProgressEnd()
{
    pdProgress.active = false;
}

FLASHMEM bool syxIsSyxName(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && name[0] != '.' && strcasecmp(&name[n - 4], ".syx") == 0;
}

// A patch for a tone from outside: a .syx file (import, tone browser) or SysEx. A CZ tone has
// no place for Momentum's settings: it gets the effects of effectsFrom (the patch that was
// playing), and the defaults for the rest (controllers, velocity).
FLASHMEM PatchStruct pdTonePatch(const PDTone &tone, const char *name, const PatchStruct &effectsFrom)
{
    PatchStruct ps;
    pdPackTone(tone, ps.Tone);
    ps.ToneValid = true;
    strlcpy(ps.PatchName, name[0] ? name : "CZ Tone", sizeof(ps.PatchName));
    ps.EnsembleEffectAmt = effectsFrom.EnsembleEffectAmt;
    ps.EnsembleEffectMix = effectsFrom.EnsembleEffectMix;
    ps.EnsembleEffectDepth = effectsFrom.EnsembleEffectDepth;
    ps.EnsembleEffectDelay = effectsFrom.EnsembleEffectDelay;
    ps.ReverbEffectTime = effectsFrom.ReverbEffectTime;
    ps.ReverbEffectMix = effectsFrom.ReverbEffectMix;
    ps.ReverbEffectDamping = effectsFrom.ReverbEffectDamping;
    ps.ReverbEffectBassCut = effectsFrom.ReverbEffectBassCut;
    return ps;
}

// Reads SYX_FOLDER/name into buf (CZ_SYX_MAX_BYTES) and finds the tones in it (refs,
// CZ_MAX_TONES). Returns the number of tones, 0 if there are none, -1 if the file can't be
// opened, -2 if it's too big.
FLASHMEM int16_t syxReadFile(const String &name, uint8_t *buf, CZToneRef *refs)
{
    String path = String(SYX_FOLDER) + "/" + name;
    File file = SD.open(path.c_str());
    if (!file)
        return -1;
    uint32_t size = file.size();
    if (size > CZ_SYX_MAX_BYTES)
    {
        file.close();
        return -2;
    }
    uint32_t len = file.read(buf, size);
    file.close();
    return czFindTones(buf, len, refs, CZ_MAX_TONES);
}

// The name of tone index (of count) in a file: a CZ-1's own name, or the file's name, numbered
// when the file has more than one tone
FLASHMEM void czToneName(const uint8_t *buf, const CZToneRef &ref, const String &fileName, uint16_t index, uint16_t count,
                         PDTone &tone, char *name, size_t size)
{
    char own[CZ_NAME_LEN + 1];
    czReadTone(buf, ref, tone, own);
    if (own[0])
    {
        strlcpy(name, own, size);
        return;
    }
    String base = fileName.substring(0, fileName.length() - 4); // Without .syx
    if (count > 1)
        base += " " + String(index + 1);
    strlcpy(name, base.c_str(), size);
}

// Lists the .syx files in SYX_FOLDER
FLASHMEM void syxScanFiles()
{
    syxFiles.clear();
    if (!cardStatus)
        return;
    File dir = SD.open(SYX_FOLDER);
    if (!dir || !dir.isDirectory())
        return;
    while (syxFiles.size() < SYX_MAX_FILES)
    {
        File entry = dir.openNextFile();
        if (!entry)
            break;
        if (!entry.isDirectory() && syxIsSyxName(entry.name()))
            syxFiles.push_back(String(entry.name()));
        entry.close();
    }
    dir.close();
    std::sort(syxFiles.begin(), syxFiles.end(), [](const String &a, const String &b)
              { return strcasecmp(a.c_str(), b.c_str()) < 0; });
    if (syxFileIndex >= syxFiles.size())
        syxFileIndex = 0;
}

FLASHMEM void configureSyxPage()
{
    syxScanFiles();
    configureOff(&encMap[ENC_TL]);

    encMap[ENC_TR].active = true;
    encMap[ENC_TR].Parameter = cancel;
    encMap[ENC_TR].ShowValue = false;
    encMap[ENC_TR].Value = 0;
    encMap[ENC_TR].Range = 0;
    encMap[ENC_TR].ValueStr = "";
    encMap[ENC_TR].ParameterStr = ParameterStrMap[cancel];
    encMap[ENC_TR].Push = true;
    encMap[ENC_TR].PushAction = State::MAIN;

    encMap[ENC_BL].active = true;
    encMap[ENC_BL].Parameter = bankeditselect;
    encMap[ENC_BL].ShowValue = false;
    encMap[ENC_BL].Range = BANKS_LIMIT;
    encMap[ENC_BL].ParameterStr = ParameterStrMap[bankeditselect];
    encMap[ENC_BL].Push = true;
    encMap[ENC_BL].PushAction = State::SYXPAGE;

    encMap[ENC_BR].active = syxFiles.size() > 0;
    encMap[ENC_BR].Parameter = syxImport;
    encMap[ENC_BR].ShowValue = false;
    encMap[ENC_BR].Value = syxFileIndex;
    encMap[ENC_BR].Range = syxFiles.size() > 0 ? syxFiles.size() - 1 : 0;
    encMap[ENC_BR].Counter = 0;
    encMap[ENC_BR].ParameterStr = ParameterStrMap[syxImport];
    encMap[ENC_BR].Push = true;
    encMap[ENC_BR].PushAction = State::SYXPAGE;
}

// Encoder turned on the .syx page. Returns false if it isn't one of its parameters.
FLASHMEM bool syxEncoderTurn(EncoderMappingStruct *enc, int8_t newDelta)
{
    if (enc->Parameter != syxImport)
        return false;
    if (newDelta != 0)
        syxFileIndex = enc->Value;
    return true;
}

// Encoder pushed on the .syx page (or the Edit Banks CZ .syx entry). Returns false if not one of these.
FLASHMEM bool syxEncoderPush(EncoderMappingStruct *enc)
{
    switch (enc->Parameter)
    {
    case syxPage:
        syxStatus = "";
        return true;
    case syxImport:
        if (syxFiles.size() > 0)
        {
            syxStatus = F("Importing...");
            syxImportRequested = true;
        }
        return true;
    default:
        return false;
    }
}

// ---- Tone browser (Recall page > CZ Tones) ----
// Plays the tones of the .syx files in SYX_FOLDER as they're chosen, without importing them.
// Turning only selects; the file is read and the tone played from loop() once the encoder has
// been still for VB_PLAY_DELAY_MS (PDVoiceBrowser.h), as patch recall does.

#define VB_PLAY_DELAY_MS 100

DMAMEM uint8_t vbBuf[CZ_SYX_MAX_BYTES]; // The file being browsed (RAM2)
CZToneRef vbRefs[CZ_MAX_TONES];         // Its tones
int16_t vbLoadedFile = -1;              // syxFiles index of the file in vbBuf, -1 none
uint8_t vbCount = 0;                    // Tones in it
uint8_t vbVoiceIndex = 0;               // Selected tone
String vbStatus = "";                   // Why there are no tones, shown in place of the list
volatile bool vbPending = false;        // A tone to play (and maybe a file to read) from loop()
elapsedMillis vbTimer;
PatchStruct vbBasePatch; // The patch playing when the browser opened: its effects are kept

// Name of tone v of the browsed file
FLASHMEM void vbVoiceName(uint8_t v, char *name, size_t size)
{
    if (v >= vbCount || vbLoadedFile < 0 || vbLoadedFile >= (int16_t)syxFiles.size())
    {
        name[0] = 0;
        return;
    }
    PDTone tone;
    czToneName(vbBuf, vbRefs[v], syxFiles[vbLoadedFile], v, vbCount, tone, name, size);
}

// Recall page: CZ Tones opens the browser
FLASHMEM void configureVoiceBrowserOpen(EncoderMappingStruct *enc)
{
    enc->active = cardStatus;
    enc->Parameter = vbOpen;
    enc->ShowValue = false;
    enc->Value = 0;
    enc->Range = 0;
    enc->ValueStr = "";
    enc->ParameterStr = ParameterStrMap[vbOpen];
    enc->Push = true;
    enc->PushAction = State::VOICEBROWSER;
}

FLASHMEM void configureVoiceBrowserPage()
{
    encMap[ENC_TL].active = vbCount > 0;
    encMap[ENC_TL].Parameter = vbSave;
    encMap[ENC_TL].ShowValue = false;
    encMap[ENC_TL].Value = 0;
    encMap[ENC_TL].Range = 0;
    encMap[ENC_TL].ParameterStr = ParameterStrMap[vbSave];
    encMap[ENC_TL].Push = true;
    encMap[ENC_TL].PushAction = State::PATCHSAVING;

    encMap[ENC_TR].active = true; // Cancel: back to the patch that was playing
    encMap[ENC_TR].Parameter = cancel;
    encMap[ENC_TR].ShowValue = false;
    encMap[ENC_TR].Value = 0;
    encMap[ENC_TR].Range = 0;
    encMap[ENC_TR].ValueStr = "";
    encMap[ENC_TR].ParameterStr = ParameterStrMap[cancel];
    encMap[ENC_TR].Push = true;
    encMap[ENC_TR].PushAction = State::MAIN;

    encMap[ENC_BL].active = syxFiles.size() > 0;
    encMap[ENC_BL].Parameter = vbFile;
    encMap[ENC_BL].ShowValue = false;
    encMap[ENC_BL].Value = syxFileIndex;
    encMap[ENC_BL].Range = syxFiles.size() > 0 ? syxFiles.size() - 1 : 0;
    encMap[ENC_BL].Counter = 0;
    encMap[ENC_BL].ParameterStr = ParameterStrMap[vbFile];
    encMap[ENC_BL].Push = false;

    encMap[ENC_BR].active = vbCount > 0;
    encMap[ENC_BR].Parameter = vbVoice;
    encMap[ENC_BR].ShowValue = false;
    encMap[ENC_BR].Value = vbVoiceIndex;
    encMap[ENC_BR].Range = vbCount > 0 ? vbCount - 1 : 0;
    encMap[ENC_BR].Counter = 0;
    encMap[ENC_BR].ParameterStr = ParameterStrMap[vbVoice];
    encMap[ENC_BR].Push = true; // Keep the tone (unsaved)
    encMap[ENC_BR].PushAction = State::MAIN;
}

#endif
