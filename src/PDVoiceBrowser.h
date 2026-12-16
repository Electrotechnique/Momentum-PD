/*
  Momentum-PD: tone browser. From the Recall page (TL: CZ Tones), plays the tones of the
  .syx files in the SD card's SYX folder without importing them.

  - File (BL): the .syx file. Tone (BR): the tone, played once the encoder stops; push to keep it
  - Save (TL), or the Save button: save the tone as a patch (bank, slot and name as usual)
  - Cancel (TR): back to the patch that was playing

  The tone plays with the effects of the patch that was playing when the browser opened, and
  the defaults for the rest, as an imported tone (pdTonePatch()). Data and encoders are in CZSyx.h.
*/
#ifndef MOMENTUM_PD_VOICE_BROWSER_H
#define MOMENTUM_PD_VOICE_BROWSER_H

// Plays the selected tone now (reading the file first if it isn't the one in vbBuf)
FLASHMEM void vbPlaySelected()
{
    vbPending = false;
    if (!cardStatus || syxFiles.size() == 0)
        return;
    LockGuard lock(displayLock); // The display lists the tones from vbBuf
    if (vbLoadedFile != syxFileIndex)
    {
        int16_t n = syxReadFile(syxFiles[syxFileIndex], vbBuf, vbRefs);
        vbLoadedFile = syxFileIndex;
        vbCount = n > 0 ? n : 0;
        if (vbVoiceIndex >= vbCount)
            vbVoiceIndex = 0;
        vbStatus = n == -1 ? F("Can't open the file") : (n == -2 ? F("The file is too big") : (n == 0 ? F("No CZ tones in the file") : F("")));
        setEncodersState(state); // Tone range, Save
    }
    if (vbCount == 0)
        return;
    PDTone tone;
    char name[64];
    czToneName(vbBuf, vbRefs[vbVoiceIndex], syxFiles[vbLoadedFile], vbVoiceIndex, vbCount, tone, name, sizeof(name));
    silence(); // As a patch recall: no notes hanging on with the old tone
    currentPatch = pdTonePatch(tone, name, vbBasePatch); // As an import: the effects of that patch
    setCurrentPatchData();
}

// From loop(): plays the chosen tone once the encoder has been still
FLASHMEM void pdServiceVoiceBrowser()
{
    if (!vbPending || vbTimer < VB_PLAY_DELAY_MS)
        return;
    if (state != State::VOICEBROWSER)
    {
        vbPending = false; // Left the page meanwhile (Cancel)
        return;
    }
    vbPlaySelected();
}

FLASHMEM void vbSchedulePlay()
{
    vbPending = true;
    vbTimer = 0;
}

FLASHMEM void vbOpenBrowser()
{
    syxScanFiles();
    vbBasePatch = currentPatch;
    vbLoadedFile = -1; // Read again: the card or the file may have changed
    vbCount = 0;
    vbVoiceIndex = 0;
    vbStatus = "";
    if (syxFiles.size() > 0)
    {
        vbPending = true;
        vbTimer = VB_PLAY_DELAY_MS; // Play the first tone straight away
    }
}

// Encoder turned on the tone browser. Returns false if it isn't one of its parameters.
FLASHMEM bool vbEncoderTurn(EncoderMappingStruct *enc, int8_t newDelta)
{
    switch (enc->Parameter)
    {
    case vbFile:
        if (newDelta != 0 && enc->Value != syxFileIndex)
        {
            syxFileIndex = enc->Value;
            vbVoiceIndex = 0;
            vbLoadedFile = -1; // The list is empty until the file has been read
            vbCount = 0;
            vbStatus = "";
            encMap[ENC_BR].active = false;
            encMap[ENC_TL].active = false;
            vbSchedulePlay();
        }
        return true;
    case vbVoice:
        if (newDelta != 0 && enc->Value != vbVoiceIndex)
        {
            vbVoiceIndex = enc->Value;
            vbSchedulePlay();
        }
        return true;
    case vbOpen:
    case vbSave:
        return true;
    default:
        return false;
    }
}

// Encoder pushed on the Recall page (CZ Tones) or the tone browser. Returns false if not one
// of these; the caller then goes to enc->PushAction.
FLASHMEM bool vbEncoderPush(EncoderMappingStruct *enc)
{
    switch (enc->Parameter)
    {
    case vbOpen:
        vbOpenBrowser();
        return true;
    case vbVoice: // Keep the tone
        if (vbPending)
            vbPlaySelected();
        ledsOff();
        return true;
    case vbSave:
        if (vbPending)
            vbPlaySelected();
        if (!startPatchSaving()) // Lights Save's LED in place of Recall's
        {
            showCurrentParameterOverlay(F("Save"), F("The bank is full"));
            singleLED(ledColour::RED, 8);
        }
        enc->PushAction = state; // PATCHSAVING, or still the browser
        return true;
    default:
        return false;
    }
}

#endif
