// GreasyCratez Velvetz: a string machine.
//
// Signal flow (the engine is src/vz_engine.h, which explains each part):
//   MIDI -> Chord Keys (one key can play a whole chord) -> up to 16 string / choir notes
//     STRINGS (six registers, 8' + 4', one or two banks) -> the register's body filters --+
//     CHOIR (men and women through vowel filters; Words moves the vowel) -----------------+-> ENSEMBLE -> phaser --+
//     part of the BASS and the SOLO ------------------------------------------------------+                        |
//     BASS (the lowest key), SOLO (8 voices, tremolo), VOICE (the microphone opens the chord, 16 bands) -----------+
//   -> old tape (wow, hiss, drive, worn) -> low / high -> echo (in time with the MPC) -> reverb -> volume -> out.
//   The microphone arrives over src/vz_bus.h from the effect "Velvetz Mic": the MPC gives an instrument no audio input.
//
// Parameters (the list, order and ids live in tools/panel.py, which writes src/vz_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then the pages STAGE, STRINGS,
//   CHOIR, VOICE, SOLO, ROOM and PLAY. The last 20 are display parameters (the six players' glow, the ensemble's turn,
//   section meters, voice bars, mic lamp). They are worked out once a block on the audio thread and reported about ten
//   times a second, at most eight in a block, only when a picture would change, never in the two seconds after a load.
#include "vz_engine.h"
#include "vz_bus.h"
#include "vz_bank.h"
#include "gc_preset_report.h"

using namespace vz;

class Velvetz : public mpc::Plugin {
    Engine eng;
    Fx fx;
    Bus bus;
    BusReader reader;
    static constexpr int kMaxBlock = 4096;
    std::vector<float> micL, micR;
    std::atomic<bool> clear{true};
    float sr = 44100, volume = 0;
    static constexpr int kShow = Count - kSound;
    int shown[kShow], liveClock = 0, liveQuiet = 0, liveNext = 0;
    float lamp[kShow]{};

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Velvetz";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('V', 'v', 't', 'z');
        i.version = 2000;                               // 0.1.0 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 441000;
        return i;
    }
    void bank() {
        Patch seedPatch{};
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kSound) d.automatable = false;
            addParam(d);
            seedPatch[j] = d.def;
        }
        for (const auto& program : factoryBank) {
            Patch p = seedPatch;
            for (int j = 0; j < program.count; j++) p[program.values[j].id] = program.values[j].value;
            addProgram(program.name, std::vector<float>(p.begin(), p.end()));
        }
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static int whole(float x) { return int(std::floor(x + 0.5f)); }
    static float level(float x) { x *= 0.01f; return x * x; }

    // ---- parameters -> engine settings, once a block ------------------------------------------------------
    void derive(const Patch& p, const mpc::ProcessContext& ctx) {
        Ctl& c = eng.c;
        static const float beats[] = {0, 32, 16, 8, 4, 2, 1, 0.5f, 0.25f};
        c.sr = sr;
        c.bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(c.bpm >= 20 && c.bpm <= 400)) c.bpm = 120;
        auto feet = [](float x, float& a, float& b) {      // both feet at the middle, one of them at each end
            x *= 0.01f;
            a = x > 0 ? 1 - x : 1.0f; b = x < 0 ? 1 + x : 1.0f;
            float n = 1 / std::sqrt(a * a + b * b); a *= n; b *= n;
        };
        c.reg = p[kreg] * 0.05f; feet(p[kfeet], c.g8, c.g4);
        c.atk = envCoef(p[katk], sr); c.rel = envCoef(p[krel], sr); c.fastRel = envCoef(90, sr);
        c.strings = level(p[kstrings]) * 1.2f; c.choir = level(p[kchoir]) * 1.6f; c.solo = level(p[ksolo]) * 3.2f; c.bass = level(p[kbass]) * 1.5f;
        c.ens = pick(p[kens], 5); c.eDepth = p[kensdepth] * 0.01f; c.eRate = p[kensrate] * 0.01f;
        c.eTone = 3000.0f * std::exp2(p[kenstone] * 0.03f);          // 60 % = 10 kHz: the lines keep the sizzle
        c.bright = p[kbright] * 0.01f; c.players = p[kplayers] * 0.01f; c.bow = p[kbow] * 0.01f; c.drift = p[kdrift] * 0.01f;
        int sync = pick(p[kanimsync], 9);
        c.anim = p[kanim] * 0.01f; c.animInc = (sync ? c.bpm / (60.0f * beats[sync]) : p[karate]) / sr; c.animShape = pick(p[kashape], 6);
        c.together = pick(p[kkeying], 2) == 1; c.vel = p[kvellevel] * 0.01f; c.scoop = p[kscoop] * 0.01f; c.stagger = p[kstagger] * 0.01f;
        c.contra = p[kcontra] * 0.01f; c.cello = p[kcello] * 0.01f; c.bSplit = whole(p[kbsplit]); c.bRel = envCoef(p[kbrel], sr);
        c.mw = p[kmw] * 0.01f; c.vowel = p[kvowel] * 0.01f; feet(p[kcfeet], c.c8, c.c4); c.breath = p[kbreath] * 0.01f;
        c.cAtk = envCoef(p[kcatk], sr); c.cRel = envCoef(p[kcrel], sr); c.cSize = std::exp2(p[kcsize] / 12.0f); c.cFocus = std::exp2((p[kcfocus] - 50) * 0.024f);
        c.words = pick(p[kwords], 8); c.wstep = pick(p[kwstep], 5); c.wGlide = p[kwglide] * 0.001f * 0.4f; c.wAmt = p[kwamt] * 0.01f;
        c.voice = level(p[kvoice]); c.vBody = p[kvbody] * 0.01f; c.vHiss = p[kvhiss] * 0.01f; c.vGain = std::pow(10.0f, p[kvgain] / 20.0f);
        c.vShift = std::exp2(p[kvshift] / 12.0f); c.vHold = pick(p[kvhold], 2) == 1; c.vDry = level(p[kvdry]);
        c.vRel = 1 - std::exp(-1.0f / (sr * 0.012f * std::exp2(p[kvspeed] * 0.055f)));
        c.tone = p[kstone] * 0.04f; c.sOct = whole(p[ksoct]); c.sBright = p[ksbright] * 0.01f; c.sClick = p[ksclick] * 0.01f;
        c.sAtk = envCoef(p[ksatk], sr); c.sDec = envCoef(p[ksdec], sr); c.sSus = p[kssus] * 0.01f; c.sRel = envCoef(p[ksrel], sr);
        c.trem = p[ktrem] * 0.01f; c.tInc = p[ktrate] / sr; c.tPan = p[ktpan] * 0.01f; c.sVib = p[ksvib] * 0.01f;
        c.sZone = pick(p[kszone], 3); c.sSplit = whole(p[kssplit]); c.sMode = pick(p[ksmode], 3); c.sEns = p[ksens] * 0.01f;
        c.chord = pick(p[kchord], 15); c.chordKey = pick(p[kckey], 24); c.voicing = pick(p[kvoicing], 4); c.strum = p[kstrum] * 0.001f * sr;
        c.vib = 0.6f * p[kvib] * 0.01f; c.vInc = p[kvrate] / sr; c.vDelay = p[kvdelay] * 0.001f; c.wheelVib = 0.6f * p[kwheelvib] * 0.01f;
        c.octave = float(whole(p[koctave])); c.fine = p[ktune] * 0.01f; c.bendRange = p[kbend]; c.press = p[kpress] * 0.01f;
        // Words in time: a step on every bar or beat, from the MPC's position when it plays
        if (c.wstep && c.words) {
            static const float len[] = {0, 4, 2, 1, 0.5f};
            if (ctx.transport.playing && ctx.transport.ppqValid) eng.wordClock = ctx.transport.ppqPos;
            else eng.wordClock += double(ctx.numFrames) * c.bpm / (60.0 * sr);
            long step = long(std::floor(eng.wordClock / len[c.wstep] + 1e-6));
            if (step != eng.lastStep) { eng.lastStep = step; eng.nextWord(); }
        }
    }
    Fx::Set effects(const Patch& p) const {
        Fx::Set s;
        static const float beats[] = {0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
        s.pMix = p[kpmix] * 0.01f; s.pRate = p[kprate]; s.pFb = p[kpfb] * 0.0085f; s.pCol = p[kpcol] * 0.01f;
        s.wow = p[kwow] * 0.01f; s.worn = p[kworn] * 0.01f; s.hiss = p[khiss] * 0.01f; s.drive = p[kdrive] * 0.01f;
        s.width = p[kwidth] * 0.01f;
        s.dMix = p[kdmix] * 0.01f;
        s.dSamples = clampf(beats[pick(p[kdtime], 7)] * 60.0f / eng.c.bpm * sr, 64.0f, Fx::kDl - 4.0f);
        s.dFb = p[kdfb] * 0.01f; s.dTone = p[kdtone] * 0.01f;
        s.rMix = p[krmix] * 0.01f * 0.9f; s.rSize = p[krsize] * 0.01f; s.rDamp = p[krdamp] * 0.01f; s.rMod = p[krmod] * 0.01f;
        s.low = std::pow(10.0f, p[klow] / 20.0f) - 1.0f; s.high = std::pow(10.0f, p[khigh] / 20.0f) - 1.0f;
        s.volume = std::pow(10.0f, p[kvolume] / 20.0f);
        return s;
    }

    void midi(const mpc::MidiEvent& e) {
        int ch = e.channel();
        Controls& k = eng.ctrl[ch];
        if (e.isNoteOn()) { eng.noteOn(ch, e.note(), e.velocity()); return; }
        if (e.isNoteOff()) { eng.noteOff(ch, e.note()); return; }
        if (e.isPitchBend()) k.bend = e.pitchBend() / 8192.0f;
        if (e.isAftertouch()) k.pressure = e.data[1] / 127.0f;
        if (e.isController()) {
            int cc = e.controller();
            float x = e.controllerValue() / 127.0f;
            if (cc == 1) k.wheel = x;
            if (cc == 64) { bool was = k.pedal; k.pedal = x >= 0.5f; if (was && !k.pedal) eng.pedalUp(ch); }
            if (cc == 121) { bool was = k.pedal; k = Controls{}; if (was) eng.pedalUp(ch); }
            if (cc == 123 || cc == 120) eng.allOff(ch, cc == 120);
        }
    }

    // ---- the live picture: audio thread, once a block, bounded ---------------------------------------------
    void show(int frames) {
        const Ctl& c = eng.c;
        float now[kShow] = {0};
        const float str = eng.glowEnv * std::min(1.0f, 1.3f * std::sqrt(c.strings)), cho = eng.choirEnv * std::min(1.0f, 1.2f * std::sqrt(c.choir));
        const float bas = eng.bassEnv * std::min(1.0f, 1.2f * std::sqrt(c.bass)), sol = eng.soloEnv * std::min(1.0f, 1.2f * std::sqrt(c.solo));
        for (int i = 0; i < NREG; i++) now[i] = str * sat(1 - std::fabs(eng.reg - i));
        now[2] = std::max(now[2], bas); now[5] = std::max(now[5], cho);
        const float any = std::max(std::max(str, cho), std::max(bas, sol));
        int o = kmeter1 - kSound;
        now[o] = str; now[o + 1] = cho; now[o + 2] = sol; now[o + 3] = bas;
        o = kbar1 - kSound;
        for (int i = 0; i < 8; i++) now[o + i] = c.voice > 0 ? sat(1.2f + 0.36f * std::log10(1e-6f + eng.vEnv[2 * i] + eng.vEnv[2 * i + 1])) : 0.0f;
        now[kmic - kSound] = sat(3 * eng.micLevel);
        const float rate = std::min(1.0f, frames / (0.05f * sr));
        for (int j = 0; j < kShow; j++) lamp[j] += rate * (now[j] - lamp[j]);
        if (liveQuiet > 0) { liveQuiet -= frames; return; }
        if (liveNext == 0) { if ((liveClock -= frames) > 0) return; liveClock = int(sr / 10); }
        int sent = 0;
        for (; liveNext < kShow && sent < 8; liveNext++) {
            const int j = liveNext, id = kSound + j;
            int n = id < kturn ? GLOWS : id == kturn ? TURNS : id < kbar1 ? METERS : id < kmic ? BARS : METERS;
            int want = int(sat(lamp[j]) * (n - 1) + 0.5f);
            if (id == kturn) want = any > 0.01f && c.ens ? int(eng.eSlow * TURNS) % TURNS : std::max(0, shown[j]);      // rests where it is in silence
            if (want == shown[j]) continue;
            shown[j] = want;
            set(id, want / float(n - 1));
            notifyHostParameterChanged(id);
            sent++;
        }
        if (liveNext >= kShow) liveNext = 0;
    }

  public:
    Velvetz() : mpc::Plugin(infoForHost()), micL(kMaxBlock, 0.0f), micR(kMaxBlock, 0.0f) {
        tables();                                      // build the wave tables now, not in process()
        bank();
        std::fill(shown, shown + kShow, -1);
    }
    bool formatValue(int index, float value, std::string& out) override {
        if (index >= kSound) { out.clear(); return true; }               // pictures: no text
        char b[24];
        auto between = [&](float x, int n, const char* const* names) {   // "Violin", or "Violin +40" on the way to the next
            int i = std::min(n - 1, std::max(0, int(x + 1e-3f))), q = i < n - 1 ? int((x - i) * 100 + 0.5f) : 0;
            if (q >= 100) { q = 0; i++; }
            if (q < 1) std::snprintf(b, sizeof(b), "%s", names[i]); else std::snprintf(b, sizeof(b), "%s +%d", names[i], q);
            out = b;
        };
        static const char* const regs[] = {"Violin", "Viola", "Cello", "Brass", "Organ", "Choir"};
        static const char* const vowels[] = {"Oo", "Oh", "Ah", "Eh", "Ee"};
        static const char* const tones[] = {"Bass", "E-Piano", "Clavi", "Synth", "Pluto"};
        static const char* const names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        switch (index) {
        case kreg: between(value * 0.05f, 6, regs); return true;
        case kvowel: between(value * 0.04f, 5, vowels); return true;
        case kstone: between(value * 0.04f, 5, tones); return true;
        case kfeet: case kcfeet: {
            int v = whole(value);
            if (v <= -100) out = "8'"; else if (v >= 100) out = "4'"; else if (v == 0) out = "8' + 4'";
            else { std::snprintf(b, sizeof(b), v < 0 ? "8' > %d" : "4' > %d", 100 - std::abs(v)); out = b; }
            return true;
        }
        case kmw: {
            int v = whole(value);
            if (v == 0) out = "Both"; else if (v == -100) out = "Men"; else if (v == 100) out = "Women";
            else { std::snprintf(b, sizeof(b), "%s %d", v < 0 ? "Men" : "Women", std::abs(v)); out = b; }
            return true;
        }
        case kbsplit: case kssplit: {
            int v = whole(value);
            std::snprintf(b, sizeof(b), "%s%d", names[v % 12], v / 12 - 2);       // the MPC calls note 60 C3
            out = b; return true;
        }
        case koctave: case ksoct: {
            if (whole(value) == 0) out = "0"; else { std::snprintf(b, sizeof(b), "%+d", whole(value)); out = b; }
            return true;
        }
        default: break;
        }
        // the MPC shows only this text, never the unit beside it: so the unit goes in the text
        const std::string u = unitOf[index];
        if (u.empty()) return false;
        if (u == "ms" && value >= 999.5f) { std::snprintf(b, sizeof(b), value >= 9999.5f ? "%.1f s" : "%.2f s", value * 0.001); out = b; return true; }
        out = param(index).display(value) + " " + u;
        return true;
    }
    void prepare(double, int) override { reset(); }
    void reset() override { clear.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1 || ctx.numFrames < 1) return;
        Patch p;
        for (int j = 0; j < Count; j++) {
            float x = get(j);
            p[j] = std::isfinite(x) ? x : param(j).def;
        }
        float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100;
        const bool wipe = clear.exchange(false, std::memory_order_acq_rel) || sr != rate;
        if (wipe) sr = rate;
        derive(p, ctx);
        if (wipe) {
            fx.sr = sr;
            fx.clear();
            eng.clear();
            volume = 0;
            std::fill(shown, shown + kShow, -1);
            std::fill(lamp, lamp + kShow, 0.0f);
            liveQuiet = int(2 * sr); liveNext = 0;
        }
        Fx::Set set = effects(p);
        const float volumeTarget = set.volume;
        if (volume <= 0) volume = volumeTarget;
        const int heard = std::min(ctx.numFrames, kMaxBlock);
        reader.read(bus.bus(), micL.data(), micR.data(), heard);
        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[TICK], r[TICK], dl[TICK], dr[TICK], m[TICK] = {0};
            for (int i = 0; i < n; i++) m[i] = done + i < heard ? 0.5f * (micL[size_t(done + i)] + micR[size_t(done + i)]) : 0.0f;
            for (float& x : m) if (!std::isfinite(x)) x = 0;
            eng.process(m, l, r, dl, dr, n);
            fx.phaser(l, r, n, set);
            for (int i = 0; i < n; i++) { l[i] += dl[i]; r[i] += dr[i]; }
            volume += (volumeTarget - volume) * std::min(1.0f, n / (0.01f * sr));
            set.volume = volume;
            fx.process(l, r, n, set);
            for (int i = 0; i < n; i++) {
                ctx.outputs[0][done + i] = l[i];
                if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = r[i];
            }
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames);
    }
};
GC_PLUGIN_ENTRY(Velvetz)
