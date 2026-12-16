"""Makes the Momentum-PD starter bank: the tones designed below, as the firmware saves patches.

Each tone becomes a patch file named by its UID (the RokkitHash of its JSON, as savePatch()
makes it), with Momentum's default settings for what a tone doesn't set, and the bank's
Patchindex lists them in order.

    python tools/make_bank.py SDCard/Bank1

Python 3 only, no packages. The tone is stored as pdPackTone() packs it (src/PDTone.h).
"""
import json
import os
import struct
import sys

# ---- Tone values, as src/PDTone.h ----
SAW, SQUARE, PULSE, DBL_SINE, SAW_PULSE, RESO_SAW, RESO_TRI, RESO_TRAP = range(1, 9)  # Front panel waves
L1, L2, L1_1P, L1_2P = range(4)  # Line select
MOD_OFF, MOD_NOISE, MOD_RING = 0, 3, 4
TRIANGLE, SAW_UP, SAW_DOWN, SQUARE_VIB = range(1, 5)  # Vibrato waves
VIBRATO, TIMBRE, TREMOLO = 1, 2, 4  # Controller targets
PACKED_VERSION = 1
STEPS = 8
NO_SUSTAIN = 0xFF


def wave(panel):
    """(code, window) of a front panel wave 1-8."""
    if panel >= 6:
        return 6, panel - 5
    return {1: 0, 2: 1, 3: 2, 4: 4, 5: 5}[panel], 0


def env(*steps, sustain=None):
    """Steps (rate, level), the last the end step (it goes to 0, its level is ignored).
    sustain: the step held while the key is down, 1 based as on a CZ."""
    assert 2 <= len(steps) <= STEPS
    rates = [r for r, _ in steps] + [50] * (STEPS - len(steps))
    levels = [lv for _, lv in steps] + [0] * (STEPS - len(steps))
    end = len(steps) - 1
    levels[end] = 0
    sus = NO_SUSTAIN if sustain is None else sustain - 1
    assert sus == NO_SUSTAIN or sus < end
    assert all(0 <= v <= 99 for v in rates + levels)
    return rates + levels + [sus, end]


def line(w1, w2=None, dca=None, dcw=None, dco=None, kf_dca=0, kf_dcw=0):
    c1, win1 = wave(w1)
    c2, win2 = wave(w2) if w2 else (0, 0)
    assert not (win1 and win2 and win1 != win2), "one window a line"
    window = win1 or win2
    dca = dca or env((99, 99), (60, 90), (50, 0), sustain=2)
    dcw = dcw or env((99, 60), (50, 50), (50, 0), sustain=2)
    dco = dco or env((99, 0), (99, 0))
    return [c1, c2, 1 if w2 else 0, window, kf_dca, kf_dcw] + dco + dcw + dca  # PDEnvKind order


def tone(lines, l1, l2=None, octave=0, detune=(0, 0, 0, 0), vib=(TRIANGLE, 0, 50, 0), mod=MOD_OFF, mute1=0):
    """detune: (down, octave, note, fine 0-60). vib: (wave, delay, rate, depth)."""
    head = [lines, octave + 1, *detune, *vib, mod, mute1]
    p = [PACKED_VERSION] + head + l1 + (l2 or l1)
    assert len(p) == 1 + 12 + 2 * (6 + 3 * (STEPS * 2 + 2))
    return bytes(p)


# ---- The tones ----
# Each: name, tone, patch settings that differ from the defaults

def bank():
    t = []
    # Brass: the timbre opens with the amp, a little behind it
    t.append(("PD Brass", tone(L1_1P,
              line(SAW, dca=env((80, 99), (55, 88), (60, 0), sustain=2),
                   dcw=env((70, 75), (45, 55), (55, 0), sustain=2), kf_dcw=3),
              detune=(0, 0, 0, 6), vib=(TRIANGLE, 40, 55, 5)),
              {"VelocityTimbre": 4}))
    t.append(("Reso Bass", tone(L1,
              line(RESO_SAW, dca=env((99, 99), (40, 70), (75, 0), sustain=2),
                   dcw=env((99, 85), (58, 20), (70, 0), sustain=2)),
              octave=-1), {"VelocityTimbre": 5, "VelocityAmp": 2}))
    t.append(("Square Lead", tone(L1,
              line(SQUARE, dca=env((90, 99), (50, 92), (65, 0), sustain=2),
                   dcw=env((85, 70), (40, 60), (60, 0), sustain=2)),
              vib=(TRIANGLE, 55, 52, 8)), {"MonophonicMode": 1, "PortamentoTime": 30}))
    t.append(("Strings", tone(L1_1P,
              line(SAW, dca=env((52, 99), (40, 92), (48, 0), sustain=2),
                   dcw=env((50, 45), (40, 38), (45, 0), sustain=2), kf_dcw=4),
              detune=(0, 0, 0, 10), vib=(TRIANGLE, 30, 48, 6)),
              {"EnsembleEffectMix": 60, "ReverbEffectMix": 40}))
    t.append(("PD Piano", tone(L1_2P,
              line(DBL_SINE, dca=env((99, 99), (48, 60), (42, 0), sustain=2), kf_dca=4,
                   dcw=env((99, 45), (55, 10), (60, 0), sustain=2)),
              line(SAW, dca=env((99, 80), (60, 30), (50, 0), sustain=2), kf_dca=6,
                   dcw=env((99, 50), (65, 0), (60, 0), sustain=2)),
              detune=(0, 1, 0, 3)), {"VelocityAmp": 4, "VelocityTimbre": 5}))
    t.append(("Pluck", tone(L1,
              line(PULSE, dca=env((99, 99), (45, 0), (60, 0)),
                   dcw=env((99, 80), (62, 0), (60, 0)), kf_dcw=5)),
              {"VelocityTimbre": 6, "ReverbEffectMix": 30}))
    t.append(("Ring Bell", tone(L1_2P,
              line(DBL_SINE, dca=env((99, 99), (35, 0), (40, 0)), kf_dca=5,
                   dcw=env((99, 30), (40, 0), (40, 0))),
              line(SAW, dca=env((99, 99), (38, 0), (40, 0)), kf_dca=5,
                   dcw=env((99, 40), (45, 0), (40, 0))),
              detune=(0, 1, 7, 4), mod=MOD_RING), {"ReverbEffectMix": 50, "ReverbEffectTime": 60}))
    t.append(("Organ", tone(L1_2P,
              line(DBL_SINE, dca=env((99, 95), (99, 95), (80, 0), sustain=2),
                   dcw=env((99, 25), (99, 25), (80, 0), sustain=2)),
              line(SAW_PULSE, dca=env((99, 70), (99, 70), (80, 0), sustain=2),
                   dcw=env((99, 20), (99, 20), (80, 0), sustain=2)),
              detune=(0, 1, 0, 1), vib=(TRIANGLE, 0, 60, 3)), {"ModWheelTarget": TREMOLO}))
    t.append(("Trap Pad", tone(L1_1P,
              line(RESO_TRAP, dca=env((45, 99), (35, 85), (40, 0), sustain=2),
                   dcw=env((38, 80), (30, 30), (35, 60), (40, 0), sustain=3)),
              detune=(0, 0, 0, 12), vib=(TRIANGLE, 50, 40, 5)),
              {"EnsembleEffectMix": 70, "ReverbEffectMix": 55, "ReverbEffectTime": 70}))
    t.append(("Noise Sweep", tone(L1,
              line(SAW, dca=env((62, 99), (30, 70), (35, 0), sustain=2),
                   dcw=env((45, 99), (25, 20), (35, 0), sustain=2)),
              mod=MOD_NOISE), {"ReverbEffectMix": 45}))
    t.append(("Reso Lead", tone(L1,
              line(RESO_TRI, dca=env((95, 99), (50, 90), (65, 0), sustain=2),
                   dcw=env((70, 90), (45, 50), (60, 0), sustain=2)),
              vib=(TRIANGLE, 45, 56, 9)), {"MonophonicMode": 1, "PortamentoTime": 20, "ModWheelTarget": VIBRATO | TIMBRE}))
    t.append(("Clav", tone(L1_2P,
              line(PULSE, dca=env((99, 99), (55, 40), (82, 0), sustain=2), kf_dca=3,
                   dcw=env((99, 90), (68, 35), (80, 0), sustain=2)),
              line(SQUARE, dca=env((99, 80), (60, 20), (82, 0), sustain=2), kf_dca=3,
                   dcw=env((99, 70), (70, 10), (80, 0), sustain=2)),
              detune=(0, 1, 0, 2)), {"VelocityTimbre": 6, "VelocityAmp": 3}))
    t.append(("Choir", tone(L1_1P,
              line(DBL_SINE, dca=env((48, 99), (38, 88), (42, 0), sustain=2),
                   dcw=env((45, 55), (35, 40), (40, 0), sustain=2)),
              detune=(0, 0, 0, 14), vib=(TRIANGLE, 35, 45, 7)),
              {"EnsembleEffectMix": 80, "ReverbEffectMix": 60, "ReverbEffectTime": 75}))
    t.append(("Zap Drop", tone(L1,
              line(SQUARE, dca=env((99, 99), (55, 0), (60, 0)),
                   dcw=env((99, 99), (60, 0), (60, 0)),
                   dco=env((99, 78), (62, 0)))), {}))
    t.append(("Sub Bass", tone(L1_2P,
              line(SQUARE, dca=env((99, 99), (50, 85), (78, 0), sustain=2),
                   dcw=env((99, 35), (55, 15), (75, 0), sustain=2)),
              line(SAW, dca=env((99, 70), (50, 55), (78, 0), sustain=2),
                   dcw=env((99, 60), (60, 10), (75, 0), sustain=2)),
              octave=-1, detune=(0, 1, 0, 2)), {"MonophonicMode": 1, "VelocityTimbre": 3}))
    t.append(("Brass Stack", tone(L1_2P,
              line(SAW, dca=env((85, 99), (55, 90), (62, 0), sustain=2),
                   dcw=env((75, 80), (45, 60), (58, 0), sustain=2), kf_dcw=3),
              line(SQUARE, dca=env((80, 85), (55, 80), (62, 0), sustain=2),
                   dcw=env((70, 70), (45, 50), (58, 0), sustain=2), kf_dcw=3),
              detune=(0, 1, 0, 5), vib=(TRIANGLE, 45, 54, 5)), {"VelocityTimbre": 4}))
    return t


# ---- Patch files ----

def rokkit(data: bytes) -> int:
    """RokkitHash (Paul Hsieh's SuperFastHash), as the firmware's getHash()."""
    M = 0xFFFFFFFF
    n = len(data)
    if n == 0:
        return 0
    h = n & M
    rem = n & 3
    i = 0
    for _ in range(n >> 2):
        h = (h + struct.unpack_from("<H", data, i)[0]) & M
        tmp = ((struct.unpack_from("<H", data, i + 2)[0] << 11) ^ h) & M
        h = ((h << 16) ^ tmp) & M
        i += 4
        h = (h + (h >> 11)) & M
    signed = lambda b: b - 256 if b > 127 else b
    if rem == 3:
        h = (h + struct.unpack_from("<H", data, i)[0]) & M
        h ^= (h << 16) & M
        h ^= (signed(data[i + 2]) << 18) & M
        h = (h + (h >> 11)) & M
    elif rem == 2:
        h = (h + struct.unpack_from("<H", data, i)[0]) & M
        h ^= (h << 11) & M
        h = (h + (h >> 17)) & M
    elif rem == 1:
        h = (h + signed(data[i])) & M
        h ^= (h << 10) & M
        h = (h + (h >> 1)) & M
    h ^= (h << 3) & M
    h = (h + (h >> 5)) & M
    h ^= (h << 4) & M
    h = (h + (h >> 17)) & M
    h ^= (h << 25) & M
    h = (h + (h >> 6)) & M
    return h


DEFAULTS = {  # PatchStruct's defaults, in savePatch()'s order after the tone
    "VelocityAmp": 0, "VelocityTimbre": 0, "PitchBend": 2, "ModWheelRange": 50, "ModWheelTarget": VIBRATO,
    "AftertouchRange": 0, "AftertouchTarget": 0, "MonophonicMode": 0, "PortamentoTime": 0,
    "EnsembleEffectAmt": 8, "EnsembleEffectMix": 0, "ReverbEffectTime": 8, "ReverbEffectMix": 0,
    "EnsembleEffectDepth": 64, "EnsembleEffectDelay": 64, "ReverbEffectDamping": 64, "ReverbEffectBassCut": 26,
}


def patch_json(name: str, packed: bytes, settings: dict) -> dict:
    """The keys of savePatch(), in the same order."""
    doc = {"PatchName": name, "Engine": "PD", "Tone": packed.hex().upper()}
    for k, v in DEFAULTS.items():
        doc[k] = settings.get(k, v)
    assert set(settings) <= set(DEFAULTS), set(settings) - set(DEFAULTS)
    return doc


def main(bank_dir):
    os.makedirs(bank_dir, exist_ok=True)
    for f in os.listdir(bank_dir):  # The bank is made afresh
        os.remove(os.path.join(bank_dir, f))
    index = {}
    for n, (name, packed, settings) in enumerate(bank(), 1):
        doc = patch_json(name, packed, settings)
        compact = json.dumps(doc, separators=(",", ":"), ensure_ascii=False)
        uid = rokkit(compact.encode("utf-8"))
        doc["UID"] = uid
        with open(os.path.join(bank_dir, str(uid)), "w", newline="") as f:
            f.write(json.dumps(doc, separators=(",", ":"), ensure_ascii=False))
        index[str(n)] = uid
        print(f"{n:3} {name:<12} -> {uid}")
    with open(os.path.join(bank_dir, "Patchindex"), "w", newline="") as f:
        f.write(json.dumps(index, separators=(",", ":")))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
