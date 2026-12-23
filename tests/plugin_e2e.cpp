// End-to-end check of the REAL Velvetz and Velvetz Mic libraries, driven through the VST2 interface the way the MPC
// drives them: two separate libraries in one process, joined only by the shared-memory ring of src/vz_bus.h.
//   * Mic Thru carries a 1 kHz tone from the effect to the instrument at the right level, with no click or gap, whichever
//     of the two runs first in a block and for block sizes 32 .. 512,
//   * a held chord is silent until somebody sings, then sounds, and stops again when Send goes off,
//   * the page's bars move, and the instrument on its own (no effect loaded) runs in silence.
//   g++ -std=c++17 -O2 -I<sdk>/framework -Isrc tests/plugin_e2e.cpp -ldl -o plugin_e2e
//   ./plugin_e2e <velvetz.so> <velvetz-mic.so>
#include "mpc_vst2_abi.h"
#include "vz_params.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <vector>

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == 1 ? 2400 : 0; }
typedef AEffect* (*Main)(audioMasterCallback);
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { std::printf("%s ", (c) ? "  ok  " : "  FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (c) ++passes; else ++fails; } while (0)

static AEffect *synth = nullptr, *mic = nullptr;
static double phase = 0;
static float amp = 0;
static float il[512], ir[512], ol[512], orr[512];
static std::vector<float> tape;

static AEffect* load(const char* path)
{
    void* h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) { std::printf("dlopen: %s\n", dlerror()); std::exit(1); }
    Main m = (Main)dlsym(h, "VSTPluginMain");
    if (!m) { std::printf("no VSTPluginMain in %s\n", path); std::exit(1); }
    AEffect* e = m(host);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
    e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
    e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    return e;
}
static void runMic(int n)
{
    for (int i = 0; i < n; ++i) { il[i] = ir[i] = amp * (float)std::sin(phase); phase += 2 * M_PI * 1000.0 / 44100.0; }
    float* io[2] = {il, ir};
    mic->processReplacing(mic, io, io, n);
}
static void block(int n, bool micFirst = true)
{
    if (mic && micFirst) runMic(n);
    float* out[2] = {ol, orr};
    float* none[2] = {nullptr, nullptr};
    synth->processReplacing(synth, none, out, n);
    if (mic && !micFirst) runMic(n);
    tape.insert(tape.end(), ol, ol + n);
}
static void run(int frames, int n = 128, bool micFirst = true) { for (int k = 0; k < frames; k += n) block(n, micFirst); }
static double rms(size_t from = 0) { double s = 0; for (size_t i = from; i < tape.size(); ++i) s += tape[i] * tape[i]; return tape.size() > from ? std::sqrt(s / (tape.size() - from)) : 0; }
static void note(int status, int key, int vel)
{
    static VstMidiEvent ev;
    static struct { VstInt32 numEvents; VstIntPtr reserved; VstEvent* events[2]; } list;
    std::memset(&ev, 0, sizeof ev);
    ev.type = kVstMidiType; ev.byteSize = sizeof(VstMidiEvent);
    ev.midiData[0] = (char)status; ev.midiData[1] = (char)key; ev.midiData[2] = (char)vel;
    list.numEvents = 1; list.events[0] = (VstEvent*)&ev;
    synth->dispatcher(synth, effProcessEvents, 0, 0, &list, 0);
}
static void set(int i, float v) { synth->setParameter(synth, i, v); }

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    synth = load(argv[1]);
    for (int i : {vz::kstrings, vz::kchoir, vz::ksolo, vz::kbass, vz::krmix}) set(i, 0);
    set(vz::kvoice, 1);
    tape.clear(); note(0x90, 60, 100); run(44100);
    CHECK(rms() < 1e-4, "no effect loaded: the voice is silent (%.6f)", rms());
    note(0x80, 60, 0); run(44100);

    mic = load(argv[2]);
    set(vz::kvoice, 0); set(vz::kvdry, 1);
    amp = 0.25f;
    for (bool first : {true, false})
        for (int n : {32, 64, 128, 256, 512})
        {
            run(22050, n, first); tape.clear(); run(44100, n, first);
            // a pure 1 kHz tone obeys x[i+1] = 2 cos(w) x[i] - x[i-1]: any gap, repeat or jump breaks it
            const double c = 2 * std::cos(2 * M_PI * 1000.0 / 44100.0), level = rms() * std::sqrt(2.0);
            double worst = 0;
            for (size_t i = 1; i + 1 < tape.size(); ++i) worst = std::fmax(worst, std::fabs(tape[i + 1] - c * tape[i] + tape[i - 1]));
            CHECK(level > 0.02 && worst < 0.01 * level, "block %3d, %s first: tone peak %.3f, worst break %.5f", n, first ? "effect" : "instrument", level, worst);
        }
    set(vz::kvdry, 0); set(vz::kvoice, 1);
    note(0x90, 48, 100); note(0x90, 55, 100); note(0x90, 60, 100);
    amp = 0; run(44100); tape.clear(); run(22050);
    const double quiet = rms();
    amp = 0.25f; run(11025); tape.clear(); run(22050);
    const double sung = rms();
    CHECK(quiet < 1e-4 && sung > 0.003, "a chord waits (%.6f) until somebody sings (%.4f)", quiet, sung);
    float bars = 0;
    for (int k = 0; k < 8; ++k) bars = std::fmax(bars, synth->getParameter(synth, vz::kbar1 + k));
    CHECK(bars > 0.2f, "the bars on VOICE move (%.2f)", bars);
    mic->setParameter(mic, 2, 0); run(88200); tape.clear(); run(22050);
    CHECK(rms() < 1e-3, "Send off: silent again (%.6f)", rms());
    for (AEffect* e : {mic, synth}) { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    std::printf("%d passed, %d failed\n", passes, fails);
    return fails ? 1 : 0;
}
