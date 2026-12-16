/*
  Momentum-PD: finding CZ tones in SysEx (a .syx file, or a message from USB MIDI).

  A CZ tone dump is  F0 44 00 00 7n cc [pp] data F7  where n is the MIDI channel, cc the
  command (0x20 a CZ-101/1000 tone, 0x21 a CZ-1 timbre), pp the program number, and data the
  tone sent as nibbles, low nibble first: 256 of them (128 bytes) from a CZ-101/1000/3000/5000,
  288 (128 bytes and a 16 character name) from a CZ-1. A file can hold several dumps.
*/
#ifndef MOMENTUM_CZ_PARSE_H
#define MOMENTUM_CZ_PARSE_H

#include <stdint.h>
#include <string.h>
#include "PDTone.h"

#define CZ_NIBBLES 256
#define CZ1_NIBBLES 288
#define CZ_NAME_LEN 16

struct CZToneRef
{
    uint32_t offset; // First nibble
    bool hasName;    // CZ-1: a 16 character name follows the tone
};

inline bool czAllNibbles(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if (p[i] > 0x0F)
            return false;
    return true;
}

// The tone dumps in buf: up to max of them in refs. Returns how many.
inline uint16_t czFindTones(const uint8_t *buf, uint32_t len, CZToneRef *refs, uint16_t max)
{
    uint16_t count = 0;
    uint32_t i = 0;
    while (i + 6 < len && count < max)
    {
        if (buf[i] != 0xF0 || buf[i + 1] != 0x44 || (buf[i + 4] & 0xF0) != 0x70)
        {
            i++;
            continue;
        }
        uint32_t start = i + 6; // After the command
        uint32_t end = start;
        while (end < len && buf[end] != 0xF7 && !(buf[end] == 0xF0 && end > start))
            end++;
        // The data runs to F7, after a program number or not
        for (uint8_t skip = 0; skip <= 1; skip++)
        {
            uint32_t from = start + skip;
            if (from > end)
                break;
            uint32_t n = end - from;
            if ((n == CZ_NIBBLES || n == CZ1_NIBBLES) && czAllNibbles(&buf[from], n))
            {
                refs[count].offset = from;
                refs[count].hasName = n == CZ1_NIBBLES;
                count++;
                break;
            }
        }
        i = end > i ? end : i + 1;
    }
    return count;
}

// Joins nibbles (low first) into bytes
inline void czJoinNibbles(const uint8_t *nibbles, uint8_t *bytes, uint16_t count)
{
    for (uint16_t i = 0; i < count; i++)
        bytes[i] = (nibbles[2 * i] & 0x0F) | ((nibbles[2 * i + 1] & 0x0F) << 4);
}

// The tone at ref, and its name (a CZ-1's, trailing spaces removed) or "" if it has none
// or the name is "init" (as saved by some editors). name holds CZ_NAME_LEN + 1.
inline void czReadTone(const uint8_t *buf, const CZToneRef &ref, PDTone &tone, char *name)
{
    uint8_t data[CZ_TONE_BYTES + CZ_NAME_LEN];
    czJoinNibbles(&buf[ref.offset], data, ref.hasName ? CZ_TONE_BYTES + CZ_NAME_LEN : CZ_TONE_BYTES);
    pdDecodeCZ(data, tone);
    name[0] = 0;
    if (!ref.hasName)
        return;
    uint8_t n = 0;
    for (uint8_t i = 0; i < CZ_NAME_LEN; i++)
    {
        char c = data[CZ_TONE_BYTES + i];
        name[n++] = (c >= 32 && c < 127) ? c : ' ';
    }
    while (n > 0 && name[n - 1] == ' ')
        n--;
    name[n] = 0;
    if (strcmp(name, "init") == 0 || strcmp(name, "INIT") == 0)
        name[0] = 0;
}

#endif
