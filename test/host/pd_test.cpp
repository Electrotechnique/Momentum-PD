/*
  Momentum-PD engine tests on a computer: renders WAV files to listen to and checks the
  engine and the CZ SysEx decoder. Build and run with test/host/run.sh.

    pd_test shapes <out.csv>          one cycle of each wave at DCW 0, 0.5 and 1
    pd_test sweep <out.wav>           waves 1-8 in turn, DCW rising from 0 to 99 on each
    pd_test syx <file.syx> <out.wav>  each tone in the file: decoded values, then played
    pd_test check <file.syx>...       decoder and engine checks (exit code 1 on a failure)
    pd_test bench                     render time of 16 two line notes
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <string>
#include <chrono>
#include "../../src/PDEngine.h"
#include "../../src/CZParse.h"

static const float FS = 44100.0f;
static const uint16_t BLOCK = 64;

static void writeWav(const char *path, const std::vector<float> &s, float gain)
{
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        fprintf(stderr, "Can't write %s\n", path);
        exit(1);
    }
    uint32_t dataBytes = s.size() * 2, rate = FS, byteRate = FS * 2;
    uint16_t fmt[] = {1, 1};
    uint16_t align[] = {2, 16};
    uint32_t fmtLen = 16, riffLen = 36 + dataBytes;
    fwrite("RIFF", 1, 4, f);
    fwrite(&riffLen, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmtLen, 4, 1, f);
    fwrite(fmt, 2, 2, f);
    fwrite(&rate, 4, 1, f);
    fwrite(&byteRate, 4, 1, f);
    fwrite(align, 2, 2, f);
    fwrite("data", 1, 4, f);
    fwrite(&dataBytes, 4, 1, f);
    for (float x : s)
    {
        float v = x * gain * 32767.0f;
        int16_t i = v > 32767 ? 32767 : (v < -32768 ? -32768 : (int16_t)v);
        fwrite(&i, 2, 1, f);
    }
    fclose(f);
}

static void renderSeconds(PDEngine &e, std::vector<float> &out, float seconds)
{
    float buf[BLOCK];
    uint32_t blocks = seconds * FS / BLOCK;
    for (uint32_t b = 0; b < blocks; b++)
    {
        e.render(buf, BLOCK);
        out.insert(out.end(), buf, buf + BLOCK);
    }
}

static std::vector<uint8_t> readFile(const char *path)
{
    std::vector<uint8_t> data;
    FILE *f = fopen(path, "rb");
    if (!f)
        return data;
    uint8_t buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        data.insert(data.end(), buf, buf + n);
    fclose(f);
    return data;
}

static void printEnv(const char *label, const PDEnv &e)
{
    printf("    %s end %u sus %s:", label, e.end + 1, e.sustain == PD_NO_SUSTAIN ? "-" : std::to_string(e.sustain + 1).c_str());
    for (uint8_t s = 0; s <= e.end; s++)
        printf(" %u/%u", e.rate[s], e.level[s]);
    printf("\n");
}

static void printTone(const PDTone &t)
{
    static const char *ls[] = {"1", "2", "1+1'", "1+2'"};
    printf("  line %s octave %+d detune %c oct %u note %u fine %u, vibrato wave %u delay %u rate %u depth %u, mod %u%s\n",
           ls[t.lineSelect], t.octave, t.detuneDown ? '-' : '+', t.detuneOct, t.detuneNote, t.detuneFine,
           t.vibWave, t.vibDelay, t.vibRate, t.vibDepth, t.modulation, t.muteLine1 ? " (line 1 muted)" : "");
    for (uint8_t l = 0; l < 2; l++)
    {
        if (!pdLineUsed(t.lineSelect, l))
            continue;
        const PDLine &ln = t.line[l];
        printf("   Line %u: wave %u", l + 1, pdPanelWave(ln.wave1, ln.window));
        if (ln.wave2On)
            printf("+%u", pdPanelWave(ln.wave2, ln.window));
        printf(" (codes %u %u%s window %u), key follow DCA %u DCW %u\n", ln.wave1, ln.wave2, ln.wave2On ? "" : " off", ln.window,
               ln.keyFollowDCA, ln.keyFollowDCW);
        printEnv("DCA", ln.env[PDENV_DCA]);
        printEnv("DCW", ln.env[PDENV_DCW]);
        printEnv("DCO", ln.env[PDENV_DCO]);
    }
}

// A tone with one line, a wave, full DCA, and DCW rising slowly from 0 to 99
static PDTone sweepTone(uint8_t panelWave)
{
    PDTone t;
    pdInitTone(t);
    PDLine &ln = t.line[0];
    ln.wave1 = pdWaveCode(panelWave);
    ln.window = pdWaveWindow(panelWave);
    PDEnv &w = ln.env[PDENV_DCW];
    w.rate[0] = 40; // About 2 s for 0-99
    w.level[0] = 99;
    w.sustain = 0;
    w.end = 1;
    w.rate[1] = 99;
    return t;
}

static int cmdShapes(const char *path)
{
    FILE *f = fopen(path, "w");
    fprintf(f, "wave,d,x,y\n");
    const float ds[] = {0.0f, 0.5f, 1.0f};
    for (uint8_t wave = 1; wave <= 8; wave++)
        for (float d : ds)
            for (int i = 0; i < 400; i++)
            {
                float x = i / 400.0f;
                fprintf(f, "%u,%.2f,%.4f,%.5f\n", wave, d, x, PDEngine::shape(pdWaveCode(wave), pdWaveWindow(wave), x, d));
            }
    fclose(f);
    return 0;
}

static int cmdSweep(const char *path)
{
    PDEngine e(FS);
    std::vector<float> out;
    for (uint8_t wave = 1; wave <= 8; wave++)
    {
        e.setTone(sweepTone(wave));
        e.noteOn(48, 100);
        renderSeconds(e, out, 2.5f);
        e.noteOff(48);
        renderSeconds(e, out, 0.6f);
    }
    writeWav(path, out, 0.5f);
    return 0;
}

// A phrase: a held chord, then a short run of notes
static void playPhrase(PDEngine &e, std::vector<float> &out)
{
    const uint8_t chord[] = {48, 55, 60, 64};
    for (uint8_t n : chord)
        e.noteOn(n, 100);
    renderSeconds(e, out, 1.5f);
    for (uint8_t n : chord)
        e.noteOff(n);
    renderSeconds(e, out, 0.8f);
    const uint8_t run[] = {36, 43, 48, 55, 60, 67, 72, 79};
    for (uint8_t n : run)
    {
        e.noteOn(n, 100);
        renderSeconds(e, out, 0.2f);
        e.noteOff(n);
    }
    renderSeconds(e, out, 1.5f);
}

static int cmdSyx(const char *path, const char *wavPath)
{
    std::vector<uint8_t> data = readFile(path);
    CZToneRef refs[64];
    uint16_t n = czFindTones(data.data(), data.size(), refs, 64);
    printf("%s: %u tone%s\n", path, n, n == 1 ? "" : "s");
    PDEngine e(FS);
    std::vector<float> out;
    for (uint16_t i = 0; i < n; i++)
    {
        PDTone t;
        char name[CZ_NAME_LEN + 1];
        czReadTone(data.data(), refs[i], t, name);
        printf(" Tone %u %s\n", i + 1, name);
        printTone(t);
        e.setTone(t);
        playPhrase(e, out);
    }
    if (wavPath)
        writeWav(wavPath, out, 0.35f);
    return 0;
}

static int failures = 0;
#define CHECK(cond, ...)                \
    do                                  \
    {                                   \
        if (!(cond))                    \
        {                               \
            printf("FAIL: " __VA_ARGS__); \
            printf("\n");               \
            failures++;                 \
        }                               \
    } while (0)

// Renders seconds of audio: checks for NaN and returns the peak
static float renderPeak(PDEngine &e, float seconds)
{
    std::vector<float> out;
    renderSeconds(e, out, seconds);
    float peak = 0.0f;
    for (float x : out)
    {
        if (!(x == x))
            return NAN;
        peak = fabsf(x) > peak ? fabsf(x) : peak;
    }
    return peak;
}

static int cmdCheck(int argc, char **argv)
{
    // Every wave at DCW 0 is a sine (but null and pulse 2), at full DCW something else, and stays in -1..1
    for (uint8_t wave = 1; wave <= 8; wave++)
    {
        float maxDiff0 = 0.0f, maxDiff1 = 0.0f, peak = 0.0f;
        for (int i = 0; i < 1000; i++)
        {
            float x = i / 1000.0f;
            float sine = -cosf(2.0f * PD_PI * x);
            float s0 = PDEngine::shape(pdWaveCode(wave), PDWIN_NONE, x, 0.0f);
            float s1 = PDEngine::shape(pdWaveCode(wave), pdWaveWindow(wave), x, 1.0f);
            maxDiff0 = fmaxf(maxDiff0, fabsf(s0 - sine));
            maxDiff1 = fmaxf(maxDiff1, fabsf(s1 - sine));
            peak = fmaxf(peak, fabsf(s1));
        }
        CHECK(maxDiff0 < 0.01f, "wave %u at DCW 0 isn't a sine (%.3f)", wave, maxDiff0);
        CHECK(maxDiff1 > 0.2f, "wave %u at DCW 99 is still a sine", wave);
        CHECK(peak <= 1.0001f, "wave %u goes past full scale (%.3f)", wave, peak);
    }

    // Panel wave numbers and codes
    for (uint8_t wave = 1; wave <= 8; wave++)
        CHECK(pdPanelWave(pdWaveCode(wave), pdWaveWindow(wave)) == wave, "panel wave %u doesn't map back", wave);

    // Packing a tone for a patch and back
    PDTone t, u;
    pdInitTone(t);
    t.lineSelect = PDLS_1_2P;
    t.octave = -1;
    t.detuneFine = 33;
    t.line[1].env[PDENV_DCO].rate[5] = 77;
    t.line[1].env[PDENV_DCW].sustain = 4;
    uint8_t packed[PD_PACKED_SIZE];
    pdPackTone(t, packed);
    CHECK(pdUnpackTone(packed, u) && memcmp(&t, &u, sizeof(t)) == 0, "a packed tone doesn't unpack the same");

    // A note is silent and its voice free once released
    PDEngine e(FS);
    e.setTone(t);
    e.noteOn(60, 127);
    float peak = renderPeak(e, 0.5f);
    CHECK(peak > 0.1f && peak <= 1.2f, "init tone note peak %.3f", peak);
    e.noteOff(60);
    renderPeak(e, 10.0f);
    CHECK(e.notesPlaying() == 0, "init tone note still playing after release");

    // Sustain pedal holds a released note, releasing the pedal ends it
    e.setSustain(true);
    e.noteOn(60, 127);
    renderPeak(e, 0.2f);
    e.noteOff(60);
    renderPeak(e, 3.0f);
    CHECK(e.notesPlaying() == 1, "sustain pedal didn't hold the note");
    e.setSustain(false);
    renderPeak(e, 10.0f);
    CHECK(e.notesPlaying() == 0, "note still playing after the pedal");

    // 16 voices at most; a 17th note takes the oldest
    for (uint8_t n = 0; n < 17; n++)
        e.noteOn(40 + n, 100);
    CHECK(e.notesPlaying() == PD_MAX_VOICES, "%u voices playing", e.notesPlaying());
    peak = renderPeak(e, 0.5f);
    CHECK(peak == peak && peak < 16.0f, "16 voices peak %.3f", peak);
    e.panic();
    CHECK(e.notesPlaying() == 0, "panic left notes");

    // Mono: one voice, back to the held note
    e.setMono(true);
    e.noteOn(60, 100);
    e.noteOn(64, 100);
    CHECK(e.notesPlaying() == 1 && e.voiceNote(0) == 64, "mono: second note");
    e.noteOff(64);
    CHECK(e.voiceHeld(0) && e.voiceNote(0) == 60, "mono: back to the first note");
    e.noteOff(60);
    renderPeak(e, 10.0f);
    CHECK(e.notesPlaying() == 0, "mono note still playing");
    e.setMono(false);

    // The CZ files: every tone decodes in range, plays and ends
    uint16_t tones = 0;
    for (int a = 0; a < argc; a++)
    {
        std::vector<uint8_t> data = readFile(argv[a]);
        CZToneRef refs[64];
        uint16_t n = czFindTones(data.data(), data.size(), refs, 64);
        CHECK(n > 0, "no tone found in %s", argv[a]);
        for (uint16_t i = 0; i < n; i++)
        {
            PDTone ct;
            char name[CZ_NAME_LEN + 1];
            czReadTone(data.data(), refs[i], ct, name);
            tones++;
            for (uint8_t l = 0; l < 2; l++)
                for (uint8_t k = 0; k < 3; k++)
                {
                    const PDEnv &env = ct.line[l].env[k];
                    for (uint8_t s = 0; s < PD_STEPS; s++)
                        CHECK(env.rate[s] <= 99 && env.level[s] <= 99, "%s: envelope out of range", argv[a]);
                }
            e.setTone(ct);
            e.noteOn(60, 100);
            float p = renderPeak(e, 1.0f);
            CHECK(p == p && p <= 2.0f, "%s: peak %.3f", argv[a], p);
            e.noteOff(60);
            renderPeak(e, 30.0f);
            CHECK(e.notesPlaying() == 0, "%s: note still playing 30 s after release", argv[a]);
            e.panic();
        }
    }
    printf("%u CZ tones checked, %d failure%s\n", tones, failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

// The value of "key":"..." in a patch file's JSON, empty if there's none
static std::string jsonString(const std::string &doc, const char *key)
{
    std::string k = std::string("\"") + key + "\":\"";
    size_t i = doc.find(k);
    if (i == std::string::npos)
        return "";
    i += k.size();
    size_t j = doc.find('"', i);
    return j == std::string::npos ? "" : doc.substr(i, j - i);
}

// A bank folder (tools/make_bank.py): every patch's tone unpacks, plays and ends.
// wavPath: each played in turn, to listen to.
static int cmdBank(const char *dir, const char *wavPath)
{
    std::vector<uint8_t> idx = readFile((std::string(dir) + "/Patchindex").c_str());
    std::string index(idx.begin(), idx.end());
    PDEngine e(FS);
    std::vector<float> out;
    int patches = 0;
    for (size_t i = index.find(':'); i != std::string::npos; i = index.find(':', i + 1))
    {
        std::string uid = std::to_string(strtoul(index.c_str() + i + 1, nullptr, 10));
        std::vector<uint8_t> f = readFile((std::string(dir) + "/" + uid).c_str());
        std::string doc(f.begin(), f.end());
        std::string name = jsonString(doc, "PatchName");
        std::string hex = jsonString(doc, "Tone");
        uint8_t packed[PD_PACKED_SIZE] = {};
        CHECK(hex.size() == PD_PACKED_SIZE * 2, "%s: tone is %u hex digits", name.c_str(), (unsigned)hex.size());
        for (size_t b = 0; b < PD_PACKED_SIZE && b * 2 + 1 < hex.size(); b++)
            packed[b] = (uint8_t)strtoul(hex.substr(b * 2, 2).c_str(), nullptr, 16);
        PDTone t;
        CHECK(pdUnpackTone(packed, t), "%s: not a packed tone", name.c_str());
        printf("%2d %s\n", ++patches, name.c_str());
        printTone(t);
        e.setTone(t);
        e.noteOn(60, 100);
        float p = renderPeak(e, 1.0f);
        printf("   peak %.2f\n", p);
        CHECK(p == p && p > 0.05f && p <= 1.5f, "%s: peak %.3f", name.c_str(), p);
        e.noteOff(60);
        renderPeak(e, 30.0f);
        CHECK(e.notesPlaying() == 0, "%s: note still playing 30 s after release", name.c_str());
        e.panic();
        if (wavPath)
            playPhrase(e, out);
    }
    CHECK(patches > 0, "no patches in %s", dir);
    if (wavPath)
        writeWav(wavPath, out, 0.35f);
    printf("%d patches checked, %d failure%s\n", patches, failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

static int cmdBench()
{
    PDEngine e(FS);
    PDTone t;
    pdInitTone(t);
    t.lineSelect = PDLS_1_2P;
    t.line[1].wave1 = PDW_MULTI_SINE;
    t.line[1].window = PDWIN_TRIANGLE;
    e.setTone(t);
    for (uint8_t n = 0; n < 16; n++)
        e.noteOn(40 + n * 2, 100);
    float buf[BLOCK];
    const int blocks = 20000;
    auto t0 = std::chrono::high_resolution_clock::now();
    for (int b = 0; b < blocks; b++)
        e.render(buf, BLOCK);
    auto t1 = std::chrono::high_resolution_clock::now();
    double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / blocks;
    printf("16 two line notes: %.2f us a block of %u (%.1f%% of real time on this computer)\n", us, BLOCK, us / (BLOCK / FS * 1e6) * 100.0);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "shapes"))
        return cmdShapes(argv[2]);
    if (argc >= 3 && !strcmp(argv[1], "sweep"))
        return cmdSweep(argv[2]);
    if (argc >= 3 && !strcmp(argv[1], "syx"))
        return cmdSyx(argv[2], argc >= 4 ? argv[3] : nullptr);
    if (argc >= 2 && !strcmp(argv[1], "check"))
        return cmdCheck(argc - 2, argv + 2);
    if (argc >= 3 && !strcmp(argv[1], "bank"))
        return cmdBank(argv[2], argc >= 4 ? argv[3] : nullptr);
    if (argc >= 2 && !strcmp(argv[1], "bench"))
        return cmdBench();
    fprintf(stderr, "pd_test shapes|sweep|syx|check|bank|bench ...\n");
    return 2;
}
