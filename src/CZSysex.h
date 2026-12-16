/*
  Momentum-PD: CZ tones from USB MIDI (device and host ports) and from .syx files.

  - A CZ tone dump received (F0 44 00 00 7n 20 pp data F7 from a CZ-101/1000 or an editor,
    7n 21 from a CZ-1): becomes the current tone, keeping the current effects. Save it as a
    patch as usual. Only complete messages are taken: Momentum doesn't answer the CZ's
    handshake, so send from software that can send a tone in one message.
  - Import (CZ .syx page): the tones of a file are added to a bank as new patches.

  Messages are collected by the MIDI handlers and acted on from loop(), as importing writes
  many files to the SD card.
*/
#ifndef MOMENTUM_CZ_SYSEX_H
#define MOMENTUM_CZ_SYSEX_H

#define CZ_SYSEX_MAX 400 // One CZ-1 tone is 296 bytes
DMAMEM uint8_t czSysexBuf[CZ_SYSEX_MAX]; // RAM2: only needed while a dump arrives
volatile uint16_t czSysexLen = 0;
volatile bool czSysexReady = false; // A complete message is waiting for czServiceSysex()
bool czSysexOverflow = false;

// usbMIDI and USB host MIDI deliver long SysEx in pieces
void czSysexHandler(const uint8_t *data, uint16_t length, bool complete)
{
    if (czSysexReady)
        return; // Still busy with the last one
    if (czSysexLen + length > sizeof(czSysexBuf))
        czSysexOverflow = true;
    else
    {
        memcpy(&czSysexBuf[czSysexLen], data, length);
        czSysexLen += length;
    }
    if (complete)
    {
        if (czSysexOverflow)
            czSysexLen = 0;
        else
            czSysexReady = true;
        czSysexOverflow = false;
    }
}

// Makes tone the current patch, keeping the current effects (pdTonePatch())
FLASHMEM void czLoadToneAsPatch(const PDTone &tone, const char *name)
{
    currentPatch = pdTonePatch(tone, name, currentPatch);
    setCurrentPatchData();
}

// Adds a tone to bank as a new patch at the end. patches must hold the bank's patches (savePatch()
// loads them again after saving). Returns false if the bank is full or saving failed.
FLASHMEM bool czAppendTone(uint8_t bank, const PDTone &tone, const char *name)
{
    LockGuard lock(displayLock); // The display lists the bank's patches
    if (patches.size() >= PATCHES_LIMIT && patches[patches.size() - 1].patchUID != 0)
        return false; // Bank full
    if (patches[0].patchUID != 0) // Not an empty bank: add a slot at the end
        patches.push_back(PatchUIDAndName{0, EMPTYNAME});
    czLoadToneAsPatch(tone, name);
    return savePatch(bank, patches.size() - 1);
}

// ---- .syx files on the SD card (see CZSyx.h) ----

DMAMEM uint8_t syxFileBuf[CZ_SYX_MAX_BYTES]; // Separate from vbBuf: the browser keeps its file
CZToneRef syxFileRefs[CZ_MAX_TONES];

// Imports syxFiles[syxFileIndex] into the bank selected on the page (tempBankIndex)
FLASHMEM void syxImportFile()
{
    if (!cardStatus || syxFileIndex >= syxFiles.size())
        return;
    String fileName = syxFiles[syxFileIndex];
    int16_t tones = syxReadFile(fileName, syxFileBuf, syxFileRefs);
    if (tones == -1)
    {
        syxStatus = F("Can't open the file");
        return;
    }
    if (tones == -2)
    {
        syxStatus = F("The file is too big");
        return;
    }
    if (tones == 0)
    {
        syxStatus = F("No CZ tones in the file");
        return;
    }
    uint8_t bank = tempBankIndex;
    uint8_t added = 0;
    pdProgressStart("Importing .syx file", tones);
    {
        LockGuard lock(displayLock);
        loadPatchNamesFromBank(bank);
    }
    for (int16_t i = 0; i < tones; i++)
    {
        PDTone tone;
        char name[64];
        czToneName(syxFileBuf, syxFileRefs[i], fileName, i, tones, tone, name, sizeof(name));
        if (!czAppendTone(bank, tone, name))
            break;
        added++;
        pdProgressStep(added);
    }
    pdProgressEnd();
    {
        LockGuard lock(displayLock);
        loadPatchNamesFromBank(bank);
        syxStatus = String(added) + F(" of ") + String(tones) + F(" added");
        if (added < tones)
            syxStatus += F(": bank full");
        // Play the first new patch
        if (added > 0)
        {
            currentBankIndex = bank;
            currentPatchIndex = patches.size() - added;
            recallPatch(bank, patches[currentPatchIndex].patchUID);
        }
    }
}

// From loop()
FLASHMEM void czServiceSyxFiles()
{
    if (syxImportRequested)
    {
        syxImportRequested = false;
        syxImportFile();
    }
}

// From loop()
FLASHMEM void czServiceSysex()
{
    if (!czSysexReady)
        return;
    CZToneRef ref;
    if (czFindTones(czSysexBuf, czSysexLen, &ref, 1) == 1)
    {
        PDTone tone;
        char name[CZ_NAME_LEN + 1];
        czReadTone(czSysexBuf, ref, tone, name);
        czLoadToneAsPatch(tone, name[0] ? name : "CZ Tone");
        updatePatchnameAndIndex(currentPatch.PatchName, currentPatchIndex + 1, 0);
        showCurrentParameterOverlay(F("CZ Tone"), currentPatch.PatchName);
    }
    else if (DEBUG)
        Serial.printf("SysEx not used: %u bytes\n", czSysexLen);
    czSysexLen = 0;
    czSysexReady = false;
}

#endif
