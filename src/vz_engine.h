// Velvetz engine: a string machine with a choir, a bass section, a solo section and a singing voice. No allocation,
// locks, files or logging anywhere in here; buffers are members sized in the constructor and the tables are built
// once, before any audio runs. Original code (MIT).
//
// How it works.
//   STRINGS  every note reads two band-limited waves at once, 8' and 4'. There are six waves (violin, viola, cello,
//            brass, organ, choir), all with the same harmonic phases, so the Register knob can slide from one to the
//            next without holes. The sum of all notes goes through the BODY of that register: a high-pass, a low-pass
//            and a lift of the top that slide along with it, as the fixed filters of the old machines did. No
//            resonances (only the Choir stop has them: they are what a vowel is). Brass opens its low-pass with the
//            attack of the chord, one filter for all keys.
//            Players adds a second, detuned bank of oscillators on the other side.
//   CHOIR    every note also reads a plain bright saw into two groups, men and women; each group sings through its
//            own four vowel resonances. Words moves the vowel, one step a chord or in time with the MPC.
//   BASS     one voice on the lowest key under Bass Split: contrabass (16') and cello (8').
//   SOLO     eight voices that slide through five tones, each a dull and a bright wave with an envelope between them.
//   VOICE    sixteen bands measure the microphone (which arrives from the Velvetz Mic effect) and open the same
//            sixteen bands of the chord.
//   ENSEMBLE three delay lines, each turned by a slow and a fast LFO, a third of a turn apart: left, middle, right.
//            Duo is two lines in opposite directions with the dry sound; Chorus is one slow pair.
//   Then phaser, old tape, tone, echo, reverb, volume.
#pragma once
#include "vz_params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace vz {
constexpr int TICK = 64, MAXV = 16, MAXS = 8, TN = 2048, NLEV = 17, NREG = 6, NTONE = 5, NBAND = 16;
constexpr int W_RAW = NREG, W_SOLO = NREG + 1, NWAVE = W_SOLO + 2 * NTONE;
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
typedef std::array<float, Count> Patch;

inline float clampf(float x, float lo, float hi) { return x < hi ? (x > lo ? x : lo) : hi; } // NaN comes out as hi
inline float sat(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + t * (b - a); }
inline float softClip(float x) {
    x = clampf(x, -1.5f, 1.5f);
    return x - (4.0f / 27.0f) * x * x * x; // reaches 1.0 at 1.5, slope 1 at 0
}
inline float fastSin(float phase01) { // sin(2 pi phase), parabolic, within about 0.1 %
    float x = phase01 - std::floor(phase01);
    x = 2.0f * x - 1.0f;
    float y = 4.0f * x * (1.0f - std::fabs(x));
    return -(0.225f * (y * std::fabs(y) - y) + y);
}
inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float hashBi(uint32_t x) { return float(hash32(x) >> 8) * (2.0f / 16777216.0f) - 1.0f; }   // -1..1
inline float envCoef(float ms, float sr) { return 1.0f - std::exp(-float(TICK) / (sr * 0.001f * ms * 0.35f)); }
inline float polar(uint32_t& r) { r = r * 1664525u + 1013904223u; return float(r >> 8) * (2.0f / 16777216.0f) - 1.0f; }

// ---- the waves: one turn each, seventeen versions with fewer and fewer harmonics (half an octave apart) --------------
inline float harmonic(int w, int n) {
    const float x = float(n);
    auto pulse = [&](float d) { return std::fabs(std::sin(kPi * x * d)) / x; };
    auto pick = [&](std::initializer_list<std::pair<int, float>> l) { for (auto& p : l) if (p.first == n) return p.second; return 0.0f; };
    switch (w) {
    // the strings are plain bright saws, as a divider and one transistor make them: what tells them apart is the simple
    // filter after them (body), never a resonance. A fixed resonance in the middle is what makes a sound a vowel.
    case 0: return (n == 1 ? 0.7f : 1.0f) / x;                                                                   // violin
    case 1: return ((n & 1) ? 1.0f : 0.8f) / x / std::sqrt(1 + (x / 28) * (x / 28));                             // viola
    case 2: return std::pow(x, -1.25f);                                                                          // cello
    case 3: return 1 / x;                                                                                        // brass
    case 4: return pick({{1, 1.0f}, {2, 0.8f}, {3, 0.5f}, {4, 0.55f}, {6, 0.28f}, {8, 0.36f}, {12, 0.10f}, {16, 0.12f}});   // organ
    case 5: return std::pow(x, -1.15f);                                                                          // choir
    case W_RAW: return 1 / x;
    // solo: dull, bright
    case W_SOLO + 0: return std::pow(x, -2.3f);
    case W_SOLO + 1: return 1 / x * ((n & 1) ? 1.0f : 0.7f);
    case W_SOLO + 2: return pick({{1, 1.0f}, {2, 0.10f}, {3, 0.03f}});
    case W_SOLO + 3: return pick({{1, 0.9f}, {2, 0.35f}, {3, 0.22f}, {4, 0.10f}, {5, 0.06f}, {9, 0.08f}, {13, 0.13f}, {14, 0.20f}, {15, 0.11f}});
    case W_SOLO + 4: return pulse(0.11f) / (1 + (x / 5) * (x / 5));
    case W_SOLO + 5: return pulse(0.11f) * std::pow(x, 0.25f);
    case W_SOLO + 6: return 1 / x / (1 + (x / 4) * (x / 4));
    case W_SOLO + 7: return 1 / x;
    case W_SOLO + 8: return pick({{1, 1.0f}, {3, 0.05f}});
    default: return pick({{1, 1.0f}, {2, 0.30f}, {3, 0.45f}, {4, 0.05f}, {5, 0.20f}, {7, 0.08f}, {9, 0.06f}});
    }
}
struct Tables {
    std::vector<float> data;                 // [wave][level][TN + 1]
    const float* at(int w, int lev) const { return data.data() + (size_t(w) * NLEV + size_t(lev)) * (TN + 1); }
    static int harmonics(int lev) { return std::max(1, int(256.0f * std::exp2(-0.5f * lev) + 0.5f)); }
    static int level(float inc) { return std::min(NLEV - 1, std::max(0, int(std::ceil(2.0f * std::log2(std::max(1e-6f, 256.0f * inc / 0.45f)))))); }
    Tables() : data(size_t(NWAVE) * NLEV * (TN + 1), 0.0f) {
        std::vector<float> s(TN);
        for (int i = 0; i < TN; i++) s[i] = float(std::sin(2 * 3.14159265358979323846 * i / TN));
        for (int w = 0; w < NWAVE; w++) {
            float amp[257], power = 0;
            for (int n = 1; n <= 256; n++) { amp[n] = harmonic(w, n); if (n <= 32) power += amp[n] * amp[n]; }
            const float g = 0.5f / std::sqrt(power);
            // from the fewest harmonics up: each level adds to the one before it
            std::vector<float> sum(TN, 0.0f);
            int have = 0;
            for (int lev = NLEV - 1; lev >= 0; lev--) {
                for (int n = have + 1, last = harmonics(lev); n <= last; n++) {
                    have = n;
                    if (amp[n] == 0) continue;
                    const float a = amp[n] * g;
                    for (int i = 0; i < TN; i++) sum[size_t(i)] += a * s[size_t((i * n) & (TN - 1))];
                }
                float* out = data.data() + (size_t(w) * NLEV + size_t(lev)) * (TN + 1);
                std::copy(sum.begin(), sum.end(), out);
                out[TN] = out[0];
            }
        }
    }
};
inline const Tables& tables() { static const Tables t; return t; }

// ---- filters -----------------------------------------------------------------------------------------------------------
struct Coef { float g = 0.1f, k = 1, d = 1; };
inline Coef coef(float hz, float q, float sr) {
    Coef c;
    c.g = std::tan(kPi * clampf(hz, 15.0f, 0.45f * sr) / sr);
    c.k = 1.0f / q;
    c.d = 1.0f / (1.0f + c.g * (c.g + c.k));
    return c;
}
struct Svf {
    float a = 0, b = 0;
    inline void run(const Coef& c, float x, float& lp, float& bp, float& hp) {
        hp = (x - (c.g + c.k) * a - b) * c.d;
        float v = c.g * hp;
        bp = v + a; a = v + bp;
        v = c.g * bp;
        lp = v + b; b = v + lp;
    }
    inline float low(const Coef& c, float x) { float l, m, h; run(c, x, l, m, h); return l; }
    inline float high(const Coef& c, float x) { float l, m, h; run(c, x, l, m, h); return h; }
    inline float band(const Coef& c, float x) { float l, m, h; run(c, x, l, m, h); return m * c.k; }     // 1 at the centre
};

struct Env {
    float lv = 0; int st = 0;              // 0 idle, 1 attack, 2 decay / sustain, 3 release
    void step(float atk, float dec, float sus, float rel) {
        if (st == 1) { lv += atk * (1.3f - lv); if (lv >= 1) { lv = 1; st = 2; } }
        else if (st == 2) lv += dec * (sus - lv);
        else if (st == 3) { lv += rel * (0 - lv); if (lv < 1e-3f) { lv = 0; st = 0; } }
    }
};

struct FreeLfo {
    float phase = 0, a = 0, b = 0; uint32_t n = 1;
    float step(float inc, int shape) {
        phase += inc;
        if (phase >= 1) { phase -= std::floor(phase); a = b; b = hashBi(n++ * 2654435761u); }
        const float p = phase;
        switch (shape) {
        case 0: return fastSin(p);
        case 1: return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
        case 2: return 1 - 2 * p;
        case 3: return p < 0.5f ? 1.0f : -1.0f;
        case 4: return b;
        default: { float t = p * p * (3 - 2 * p); return lerp(a, b, t); }
        }
    }
};

// Everything the sound needs, worked out from the parameters once a block.
struct Ctl {
    float sr = 44100, bpm = 120;
    float reg = 0, g8 = 1, g4 = 1, atk = 0.1f, rel = 0.1f, fastRel = 0.1f;
    float strings = 0, choir = 0, solo = 0, bass = 0;
    int ens = 1; float eDepth = 1, eRate = 1, eTone = 8000;
    float bright = 0, players = 0, bow = 0, drift = 0;
    float anim = 0, animInc = 0; int animShape = 0;
    bool together = false; float vel = 0, scoop = 0, stagger = 0;
    float contra = 0, cello = 0, bRel = 0.1f; int bSplit = 60;
    float mw = 0, vowel = 0.5f, c8 = 1, c4 = 1, breath = 0, cAtk = 0.1f, cRel = 0.1f, cSize = 1, cFocus = 1;
    int words = 0, wstep = 0; float wGlide = 0.1f, wAmt = 1;
    float voice = 0, vBody = 0, vHiss = 0, vGain = 1, vShift = 1, vRel = 0.01f, vDry = 0; bool vHold = false;
    float tone = 1; int sOct = 0; float sBright = 0.5f, sClick = 0, sAtk = 0.5f, sDec = 0.1f, sSus = 0, sRel = 0.1f;
    float trem = 0, tInc = 0, tPan = 1, sVib = 0; int sZone = 0, sSplit = 60, sMode = 0; float sEns = 0;
    int chord = 0, chordKey = 0, voicing = 0; float strum = 0;
    float vib = 0, vInc = 0, vDelay = 0, wheelVib = 0, octave = 0, fine = 0, bendRange = 2, press = 0;
};
struct Controls { float bend = 0, wheel = 0, pressure = 0; bool pedal = false; };

// ---- a string / choir note ---------------------------------------------------------------------------------------------
struct Voice {
    int key = -1, note = -1, ch = 0, wait = 0, left = 0, lev8 = 0, lev4 = 0;
    bool down = false, held = false, fast = false, fresh = true;
    unsigned stamp = 0;
    float vel = 1, ph = 0, ph2 = 0, inc = 0.01f, inc2 = 0.01f, age = 0, speed = 1, driftTo = 0, driftNow = 0;
    float aNow = 0, aTo = 0, cNow = 0, cTo = 0, vNow = 0, vTo = 0, men = 1, women = 1;
    uint32_t rng = 1;
    Env s, c;
    bool active() const { return s.st != 0 || c.st != 0 || wait > 0; }
    bool sounding() const { return active() || left > 0; }
    void kill() { s = c = Env{}; aNow = aTo = cNow = cTo = vNow = vTo = 0; key = note = -1; down = held = fast = false; left = wait = 0; fresh = true; }
    void off(bool pedal, bool quick) {
        down = false;
        if (pedal) { held = true; return; }
        held = false;
        if (wait > 0) { wait = 0; if (!s.st && !c.st) { key = -1; return; } }
        fast = quick;
        if (s.st) s.st = 3;
        if (c.st) c.st = 3;
    }
};
struct Solo {
    int key = -1, note = -1, ch = 0, left = 0, lev = 0;
    bool down = false, held = false; unsigned stamp = 0;
    float vel = 1, ph = 0, ph2 = 0, inc = 0.01f, inc2 = 0.01f, age = 0, pitch = 60, bLv = 0, aNow = 0, aTo = 0, brNow = 0, brTo = 0, click = 0;
    uint32_t rng = 7; Env e;
    bool active() const { return e.st != 0; }
    bool sounding() const { return active() || left > 0; }
    void kill() { e = Env{}; aNow = aTo = 0; key = note = -1; down = held = false; left = 0; click = 0; bLv = 0; }
    void off(bool pedal) { down = false; if (pedal) { held = true; return; } held = false; if (e.st) e.st = 3; }
};

// ---- the bodies of the six registers and the vowels -----------------------------------------------------------------
struct Body { float f[3], q[3], g[3], lp, hp, dry, air, lpq, sweep; };
inline const Body& body(int r) {
    static const Body b[NREG] = {
        {{470, 1150, 2900}, {1, 1, 1}, {0, 0, 0}, 15000, 330, 1.0f, 1.1f, 0.7f, 0},         // violin: thin and bright
        {{350, 880, 1950}, {1, 1, 1}, {0, 0, 0}, 5200, 150, 1.0f, 0.25f, 0.7f, 0},          // viola: darker, fuller
        {{170, 420, 1150}, {1, 1, 1}, {0, 0, 0}, 2300, 45, 1.0f, 0, 0.7f, 0},               // cello: round
        {{520, 1150, 2300}, {1, 1, 1}, {0, 0, 0}, 3600, 90, 1.0f, 0, 1.7f, 2.7f},           // brass: the filter opens with the attack
        {{300, 900, 2700}, {1, 1, 1}, {0, 0, 0}, 9000, 40, 1.0f, 0, 0.7f, 0},               // organ
        {{700, 1150, 2700}, {5.0f, 6.0f, 7.0f}, {1.9f, 1.5f, 0.8f}, 5000, 120, 0.22f, 0, 0.7f, 0}};   // choir (its three follow the vowel)
    return b[r];
}
// Average formants of men and women (published phonetics averages), Oo Oh Ah Eh Ee.
inline void formants(bool women, float v, float* f) {
    static const float M[5][4] = {{300, 870, 2240, 3300}, {500, 840, 2410, 3350}, {730, 1090, 2440, 3400}, {530, 1840, 2480, 3500}, {270, 2290, 3010, 3600}};
    static const float F[5][4] = {{370, 950, 2670, 4000}, {560, 920, 2710, 4050}, {850, 1220, 2810, 4100}, {610, 2330, 2990, 4200}, {310, 2790, 3310, 4300}};
    v = sat(v) * 4;
    int i = std::min(3, int(v));
    float t = v - i;
    for (int k = 0; k < 4; k++) f[k] = women ? lerp(F[i][k], F[i + 1][k], t) : lerp(M[i][k], M[i + 1][k], t);
}
constexpr float kFormGain[4] = {1.0f, 0.62f, 0.34f, 0.22f};

struct WordStep { float from, to; };
struct Word { int n; WordStep s[4]; };
inline const Word& word(int i) {        // vowels: 0 Oo, 0.25 Oh, 0.5 Ah, 0.75 Eh, 1 Ee; from < 0 = glide from where it is
    static const Word w[8] = {{0, {}}, {2, {{-1, 0}, {-1, 0.5f}}}, {2, {{-1, 0.5f}, {-1, 0.25f}}}, {1, {{0, 0.5f}}}, {1, {{1, 0.62f}}},
                              {2, {{-1, 0}, {0, 0.5f}}}, {4, {{-1, 0.5f}, {-1, 0.75f}, {-1, 0}, {1, 0.5f}}}, {0, {}}};
    return w[i];
}

// ---- the engine --------------------------------------------------------------------------------------------------------
struct Engine {
    Ctl c;
    Voice v[MAXV];
    Solo so[MAXS];
    Controls ctrl[16]{};
    unsigned seq = 0;
    uint32_t rng = 22222;
    float vibPh = 0, tremPh = 0, vibVal = 0;
    FreeLfo animLfo;
    float reg = 0, mix0 = 0, mix1 = 0; int ra = 0;                   // the register now: wave ra, and how far to ra + 1
    float glowEnv = 0, choirEnv = 0, soloEnv = 0, bassEnv = 0;      // for the display
    // held keys, lowest wins for the bass, highest or last for a one-note solo
    int keys[32]{}, keyCh[32]{}, keyVel[32]{}, nKeys = 0;
    // bodies and vowels
    Coef cb[3], clp, chp, cf[2][4], cBassLp;
    float bGain[3] = {0, 0, 0}, bDry = 1, focus = 1, air = 0, airC = 0.3f, airZ[2] = {0, 0}, lead = 1, leadTo = 1;
    Svf fb[2][3], flp[2], fhp[2], ff[2][4], fBass, fBreath;
    // words
    int wordPos = -1; long sinceNote = 1 << 30; float vowelNow = 0.5f, vowelTo = 0.5f, vowelOut = 0.5f, dip = 1; double wordClock = 0; long lastStep = -1;
    // bass
    float bPh = 0, bPitch = 40, bInc = 0; Env bEnv; int bLev = 0; float bA = 0, bB = 0; bool bDown = false;
    // vocoder
    Coef va[NBAND], vc[NBAND]; Svf vA[NBAND][2], vC[NBAND][2], vHp, vHpN; float vEnv[NBAND]{}, vHissEnv = 0, vShiftNow = -1, micLevel = 0;
    // ensemble
    static constexpr int kEn = 4096;
    std::vector<float> en[3];
    int enW = 0; float eSlow = 0, eFast = 0, eCh = 0, dNow[5] = {0, 0, 0, 0, 0}, wNow[4] = {0, 1, 0, 0};
    Coef eLp; Svf eIn[3], eOut[5];
    // smoothed levels
    float gS = 0, gC = 0, gO = 0, gB = 0, gV = 0, gDry = 0;
    float swell = 1;

    Engine() { for (auto& b : en) b.assign(kEn, 0.0f); }
    void clear() {
        for (auto& x : v) x.kill();
        for (auto& x : so) x.kill();
        for (auto& k : ctrl) k = Controls{};
        for (auto& b : en) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& a : fb) for (auto& f : a) f = Svf{};
        for (auto& a : ff) for (auto& f : a) f = Svf{};
        for (auto& f : flp) f = Svf{};
        airZ[0] = airZ[1] = 0; lead = leadTo = 1;
        for (auto& f : fhp) f = Svf{};
        for (auto& a : vA) for (auto& f : a) f = Svf{};
        for (auto& a : vC) for (auto& f : a) f = Svf{};
        for (auto& f : eIn) f = Svf{};
        for (auto& f : eOut) f = Svf{};
        for (auto& e : vEnv) e = 0;
        fBass = fBreath = vHp = vHpN = Svf{};
        vHissEnv = micLevel = 0; vShiftNow = -1;
        nKeys = 0; seq = 0; bEnv = Env{}; bA = bB = 0; bDown = false;
        reg = c.reg; wordPos = -1; sinceNote = 1 << 30; vowelNow = vowelTo = vowelOut = c.vowel; dip = 1; wordClock = 0; lastStep = -1;
        glowEnv = choirEnv = soloEnv = bassEnv = 0;
        gS = c.strings; gC = c.choir; gO = c.solo; gB = c.bass; gV = c.voice; gDry = c.vDry; swell = 1;
        for (auto& d : dNow) d = 0;
        for (int i = 0; i < 4; i++) wNow[i] = i == mode() ? 1.0f : 0.0f;
    }
    int mode() const { return c.ens == 4 ? 1 : c.ens; }

    // ---- notes -------------------------------------------------------------------------------------------------------
    static int chordTones(const Ctl& c, int key, int* out) {
        static const int shapes[13][6] = {{1, 0}, {2, 0, 12}, {3, 0, 7, 12}, {4, 0, 4, 7, 12}, {4, 0, 3, 7, 12}, {4, 0, 4, 7, 11}, {4, 0, 3, 7, 10},
            {5, 0, 4, 7, 10, 14}, {5, 0, 4, 7, 11, 14}, {5, 0, 3, 7, 10, 14}, {5, 0, 3, 10, 14, 17}, {5, 0, 4, 7, 9, 14}, {5, 0, 5, 10, 14, 21}};
        int n = 0;
        if (c.chord < 13) { n = shapes[c.chord][0]; for (int i = 0; i < n; i++) out[i] = key + shapes[c.chord][i + 1]; }
        else {
            static const int scales[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
            const int* s = scales[c.chordKey & 1];
            int rel = key - c.chordKey / 2, oct = int(std::floor(rel / 12.0f)), pc = rel - 12 * oct, deg = 0;
            for (int i = 0; i < 7; i++) if (s[i] <= pc) deg = i;              // a key outside the scale plays the one below
            n = c.chord == 13 ? 4 : 5;
            for (int i = 0; i < n; i++) { int d = deg + 2 * i; out[i] = c.chordKey / 2 + 12 * (oct + d / 7) + s[d % 7]; }
        }
        if (n >= 3) {
            if (c.voicing == 1) out[1] += 12;
            if (c.voicing == 2) out[n - 2] -= 12;
            if (c.voicing == 3) { out[1] += 12; if (n > 3) out[3] += 12; }
        }
        return n;
    }
    void startString(int key, int note, int ch, int vel, int wait, float together) {
        Voice* p = nullptr;
        for (auto& x : v) if (x.active() && x.key == key && x.note == note && x.ch == ch) { p = &x; break; }
        if (!p) for (auto& x : v) if (!x.sounding()) { p = &x; break; }
        if (!p) {
            p = &v[0];
            for (auto& x : v) {
                bool xr = !x.down && !x.held, pr = !p->down && !p->held;
                if (xr != pr ? xr : xr ? std::max(x.s.lv, x.c.lv) < std::max(p->s.lv, p->c.lv) : x.stamp < p->stamp) p = &x;
            }
        }
        const bool was = p->s.st || p->c.st;
        p->key = key; p->note = note; p->ch = ch; p->stamp = ++seq; p->down = true; p->held = false; p->fast = false;
        p->vel = vel / 127.0f; p->age = 0;
        p->rng = hash32(seq * 2246822519u + uint32_t(note)) | 1u;
        p->speed = 1;
        if (c.stagger > 0) {
            wait += int(c.stagger * 0.12f * c.sr * (0.5f + 0.5f * polar(p->rng)));
            p->speed = std::exp2(0.8f * c.stagger * polar(p->rng));
        }
        p->wait = was ? 0 : wait;                  // a note that still sounds is taken over at once: no gap, no click
        if (!was) {
            p->ph = 0.5f + 0.5f * polar(p->rng); p->ph2 = 0.5f + 0.5f * polar(p->rng);
            p->s.lv = p->c.lv = 0; p->driftNow = p->driftTo = 0; p->left = 0; p->fresh = true;
        }
        if (together > 0) { p->s.lv = std::max(p->s.lv, together); p->c.lv = std::max(p->c.lv, together); }
        p->s.st = p->c.st = 1;
    }
    void startSolo(int key, int ch, int vel, bool tie) {
        Solo* p = nullptr;
        const int limit = c.sMode ? 1 : MAXS;
        if (c.sMode) p = &so[0];
        for (int i = 0; i < limit && !p; i++) if (so[i].active() && so[i].key == key && so[i].ch == ch) p = &so[i];
        for (int i = 0; i < limit && !p; i++) if (!so[i].sounding()) p = &so[i];
        if (!p) { p = &so[0]; for (auto& x : so) { bool xr = !x.down, pr = !p->down; if (xr != pr ? xr : x.stamp < p->stamp) p = &x; } }
        const bool was = p->active();
        if (!was) { p->ph = 0; p->ph2 = 0.37f; p->pitch = float(key); p->left = 0; p->aNow = p->aTo = 0; }
        p->key = p->note = key; p->ch = ch; p->stamp = ++seq; p->down = true; p->held = false; p->vel = vel / 127.0f;
        if (!c.sMode) p->pitch = float(key);
        if (tie && was) return;
        p->age = 0; p->e.st = 1; p->bLv = 1; p->click = 1;
    }
    bool inZone(int n) const { return c.sZone == 0 || (c.sZone == 1 ? n < c.sSplit : n >= c.sSplit); }
    void soloOne() {                               // Mono (the last key) or Top Note (the highest) in the solo's zone
        int best = -1;
        for (int i = 0; i < nKeys; i++) if (inZone(keys[i]) && (best < 0 || c.sMode == 1 || keys[i] > keys[best])) best = i;
        if (best < 0) { so[0].off(so[0].ch >= 0 && ctrl[so[0].ch].pedal); return; }
        if (so[0].active() && so[0].down && so[0].key == keys[best]) return;
        startSolo(keys[best], keyCh[best], keyVel[best], false);
    }
    void nextWord() {
        dip = c.wstep ? 0.35f : 1.0f;
        if (c.words == 0) return;
        if (c.words == 7) { vowelTo = 0.5f + 0.5f * polar(rng); return; }
        const Word& w = word(c.words);
        wordPos = (wordPos + 1) % w.n;
        const WordStep& s = w.s[wordPos];
        if (s.from >= 0) vowelNow = s.from;
        vowelTo = s.to;
    }
    void noteOn(int ch, int n, int vel) {
        if (c.wstep == 0 && sinceNote > long(0.06f * c.sr)) nextWord();
        sinceNote = 0;
        float together = 0;
        if (c.together) {
            bool any = false;
            for (auto& x : v) if (x.active() && (x.down || x.held)) { any = true; together = std::max(together, x.s.lv); }
            if (!any) { together = 0; for (auto& x : v) if (x.active()) x.fast = true; }      // the tail closes for the new chord
        }
        for (int i = 0; i < nKeys; i++) if (keys[i] == n && keyCh[i] == ch) { removeKey(i); break; }
        if (nKeys < 32) { keys[nKeys] = n; keyCh[nKeys] = ch; keyVel[nKeys++] = vel; }
        int tone[6], count = chordTones(c, n, tone);
        std::sort(tone, tone + count);
        for (int i = 0; i < count; i++)
            if (tone[i] >= 0 && tone[i] <= 127) startString(n, tone[i], ch, vel, int(c.strum * i / std::max(1, count - 1)), together);
        if (c.sMode) soloOne(); else if (inZone(n)) startSolo(n, ch, vel, false);
        bassKey();
    }
    void removeKey(int i) { for (nKeys--; i < nKeys; i++) { keys[i] = keys[i + 1]; keyCh[i] = keyCh[i + 1]; keyVel[i] = keyVel[i + 1]; } }
    void noteOff(int ch, int n) {
        for (int i = 0; i < nKeys; i++) if (keys[i] == n && keyCh[i] == ch) { removeKey(i); break; }
        const bool pedal = ctrl[ch].pedal, quick = c.together && nKeys > 0;
        for (auto& x : v) if (x.active() && x.down && x.key == n && x.ch == ch) x.off(pedal, quick);
        if (c.sMode) soloOne();
        else for (auto& x : so) if (x.active() && x.down && x.key == n && x.ch == ch) x.off(pedal);
        bassKey();
    }
    void bassKey() {
        int low = 999, ch = 0;
        for (int i = 0; i < nKeys; i++) if (keys[i] < c.bSplit && keys[i] < low) { low = keys[i]; ch = keyCh[i]; }
        if (low == 999) { bDown = false; bool p = false; for (auto& k : ctrl) p = p || k.pedal; if (!p && bEnv.st) bEnv.st = 3; return; }
        (void)ch;
        if (bEnv.st == 0 || bEnv.st == 3) { if (bEnv.st == 0) bPh = 0; bEnv.st = 1; bPitchNow = bEnv.lv > 0.05f ? bPitchNow : float(low); }
        bPitch = float(low); bDown = true;
    }
    float bPitchNow = 40;
    void pedalUp(int ch) {
        for (auto& x : v) if (x.active() && x.held && x.ch == ch) x.off(false, false);
        for (auto& x : so) if (x.active() && x.held && x.ch == ch) x.off(false);
        if (!bDown && bEnv.st) bEnv.st = 3;
    }
    void allOff(int ch, bool now) {
        for (int i = nKeys - 1; i >= 0; i--) if (keyCh[i] == ch) removeKey(i);
        for (auto& x : v) if (x.sounding() && x.ch == ch) { if (now) x.kill(); else x.off(false, false); }
        for (auto& x : so) if (x.sounding() && x.ch == ch) { if (now) x.kill(); else x.off(false); }
        bDown = false; if (bEnv.st) bEnv.st = 3;
        if (now) { bEnv = Env{}; }
    }

    // ---- once a tick: what all the notes share --------------------------------------------------------------------------
    float drv(int ch) const { return 1 - c.press + c.press * ctrl[ch].pressure; }
    void shared(int n) {
        const float dt = float(n) / c.sr;
        // register, with its LFO
        float a = animLfo.step(c.animInc * n, c.animShape);
        float want = clampf(c.reg + 2.5f * c.anim * a, 0.0f, 5.0f);
        reg += (want - reg) * (1 - std::exp(-dt / 0.012f));
        int i = std::min(NREG - 2, int(reg));
        float t = reg - i;
        t = t * t * (3 - 2 * t);
        mix0 = i == ra ? mix1 : t; mix1 = t; ra = i;
        // words
        sinceNote = std::min(sinceNote + n, long(1) << 30);
        vowelNow += (vowelTo - vowelNow) * (1 - std::exp(-dt / c.wGlide));
        float target = c.words ? lerp(c.vowel, vowelNow, c.wAmt) : c.vowel;
        vowelOut += (target - vowelOut) * (1 - std::exp(-dt / 0.008f));
        dip += (1 - dip) * (1 - std::exp(-dt / 0.05f));
        // bodies: slide the resonances in octaves
        const Body& A = body(i);
        const Body& B = body(i + 1);
        float vf[2][4];
        formants(false, vowelOut, vf[0]); formants(true, vowelOut, vf[1]);
        for (int k = 0; k < 3; k++) {
            float fa = A.f[k], fbq = i + 1 == NREG - 1 ? 0.5f * (vf[0][k] + vf[1][k]) : B.f[k];
            cb[k] = coef(fa * std::exp2(t * std::log2(fbq / fa)), lerp(A.q[k], B.q[k], t), c.sr);
            bGain[k] = lerp(A.g[k], B.g[k], t) * (k == 2 ? std::exp2(c.bright) : 1.0f);
        }
        bDry = lerp(A.dry, B.dry, t);
        air = lerp(A.air, B.air, t);
        air = c.bright > 0 ? air + 1.4f * c.bright : air * (1 + c.bright);
        airC = 1 - std::exp(-kTwoPi * 3200.0f / c.sr);
        lead += (leadTo - lead) * (1 - std::exp(-dt / 0.006f));
        const float sweep = lerp(A.sweep, B.sweep, t) * (1 - lead);
        clp = coef(std::min(16000.0f, A.lp * std::exp2(t * std::log2(B.lp / A.lp) + (c.bright > 0 ? 1.0f : 2.2f) * c.bright - sweep)), lerp(A.lpq, B.lpq, t), c.sr);
        chp = coef(A.hp * std::exp2(t * std::log2(B.hp / A.hp) + (c.bright > 0 ? 0.6f * c.bright : 0.0f)), 0.7f, c.sr);
        for (int s = 0; s < 2; s++)
            for (int k = 0; k < 4; k++) cf[s][k] = coef(vf[s][k] * c.cSize, (3.0f + 1.6f * k) * c.cFocus, c.sr);
        focus = std::sqrt(c.cFocus);
        // vibrato
        vibPh += c.vInc * n; vibPh -= std::floor(vibPh);
        vibVal = fastSin(vibPh);
        // levels
        float q = 1 - std::exp(-dt / 0.012f);
        gS += q * (c.strings - gS); gC += q * (c.choir - gC); gO += q * (c.solo - gO); gB += q * (c.bass - gB); gV += q * (c.voice - gV); gDry += q * (c.vDry - gDry);
    }
    // one string note's pitch, envelopes and gains, once every TICK of its own samples
    void tick(Voice& x) {
        const Controls& k = ctrl[x.ch];
        const float dt = TICK / c.sr;
        if (((unsigned(x.age / dt)) & 127) == 0) x.driftTo = polar(x.rng);
        x.age += dt;
        x.driftNow += 0.03f * (x.driftTo - x.driftNow);
        const float rel = x.fast ? c.fastRel : c.rel, crel = x.fast ? c.fastRel : c.cRel;
        x.s.step(std::min(1.0f, c.atk * x.speed), 1, 1, rel);
        x.c.step(std::min(1.0f, c.cAtk * x.speed), 1, 1, crel);
        float fade = c.vDelay > 0 ? sat((x.age - 0.5f * c.vDelay) / (0.5f * c.vDelay)) : 1.0f;
        float p = x.note + 12 * c.octave + c.fine + k.bend * c.bendRange + 0.09f * c.drift * x.driftNow +
                  (c.vib * fade + c.wheelVib * k.wheel) * vibVal - 1.6f * c.scoop * std::exp(-x.age / 0.07f);
        float det = c.players > 0 ? 0.02f + 0.16f * c.players * c.players : 0.0f;
        x.inc = clampf(440.0f * std::exp2((p - 0.5f * det - 69) / 12) / c.sr, 1e-6f, 0.45f);
        x.inc2 = clampf(440.0f * std::exp2((p + 0.5f * det - 69) / 12) / c.sr, 1e-6f, 0.45f);
        x.lev8 = Tables::level(x.inc2); x.lev4 = Tables::level(std::min(0.49f, 2 * x.inc2));
        const float g = (1 - c.vel + c.vel * x.vel * x.vel) * drv(x.ch) * 0.30f;
        x.aTo = x.s.lv * x.s.lv * g;
        x.cTo = x.c.lv * x.c.lv * g * dip;
        x.vTo = x.s.lv * x.s.lv * 0.30f;
        // who sings this note: in the middle of Men / Women the men take the low notes and the women the high ones
        float w = sat((p - 53) / 14); w = w * w * (3 - 2 * w);
        float edge = std::fabs(c.mw);
        x.men = lerp(1 - 0.85f * w, c.mw < 0 ? 1.0f : 0.0f, edge);
        x.women = lerp(0.15f + 0.85f * w, c.mw > 0 ? 1.0f : 0.0f, edge);
    }
    void tick(Solo& x) {
        const Controls& k = ctrl[x.ch];
        const float dt = TICK / c.sr;
        x.age += dt;
        x.pitch += (c.sMode ? 1 - std::exp(-dt / 0.012f) : 1.0f) * (x.note - x.pitch);
        x.e.step(c.sAtk, c.sDec, c.sSus, c.sRel);
        x.bLv += std::min(1.0f, 1.7f * c.sDec) * (0.25f * c.sSus - x.bLv);
        float pluto = sat(c.tone - 3), fade = sat((x.age - 0.15f) / 0.3f);
        float p = x.pitch + 12.0f * (c.octave + c.sOct - (c.tone < 0.5f ? 1 : 0)) + c.fine + k.bend * c.bendRange +
                  (0.7f * c.sVib * fade + 0.3f * pluto * fade + c.wheelVib * k.wheel) * vibVal;
        float syn = sat(1 - std::fabs(c.tone - 3)) + 0.25f * pluto;
        x.inc = clampf(440.0f * std::exp2((p - 0.06f * syn - 69) / 12) / c.sr, 1e-6f, 0.45f);
        x.inc2 = clampf(440.0f * std::exp2((p + 0.06f * syn - 69) / 12) / c.sr, 1e-6f, 0.45f);
        x.lev = Tables::level(x.inc2);
        x.aTo = x.e.lv * x.e.lv * (0.25f + 0.75f * x.vel * x.vel) * drv(x.ch) * 0.42f;
        x.brTo = sat(1.5f * c.sBright * (0.30f + 0.70f * x.bLv) * (0.45f + 0.55f * x.vel) * (0.5f + c.sBright));
    }

    static inline float rd(const float* t, int i, float f) { return t[i] + f * (t[i + 1] - t[i]); }

    // Adds a string note to the buses: A and B (the two banks), men, women, and the raw saw the voice sings with.
    void render(Voice& x, float* A, float* B, float* M, float* W, float* V, int n) {
        const Tables& T = tables();
        const bool two = c.players > 0, sing = c.choir > 0 || gC > 1e-4f, talk = c.voice > 0 || gV > 1e-4f;
        int done = 0;
        if (x.wait > 0) { int w = std::min(x.wait, n); x.wait -= w; done = w; }
        while (done < n) {
            if (x.left == 0) {
                x.aNow = x.aTo; x.cNow = x.cTo; x.vNow = x.vTo;
                if (!x.s.st && !x.c.st) { if (x.aNow <= 0 && x.cNow <= 0) { x.key = -1; return; } }
                tick(x);
                x.left = TICK;
            }
            const int m = std::min(n - done, x.left);
            float t = float(TICK - x.left) / TICK;
            const float inv = 1.0f / TICK;
            const float *a8 = T.at(ra, x.lev8), *b8 = T.at(ra + 1, x.lev8), *a4 = T.at(ra, x.lev4), *b4 = T.at(ra + 1, x.lev4);
            const float *r8 = T.at(W_RAW, x.lev8), *r4 = T.at(W_RAW, x.lev4);
            const float g8 = c.g8, g4 = c.g4 * (x.inc < 0.22f ? 1.0f : 0.0f), c8 = c.c8, c4 = c.c4 * (x.inc < 0.22f ? 1.0f : 0.0f);
            const float dm = (mix1 - mix0) / n;
            float mx = mix0 + dm * done;
            const float da = (x.aTo - x.aNow) * inv, dc = (x.cTo - x.cNow) * inv, dv = (x.vTo - x.vNow) * inv;
            float amp = x.aNow + t * (x.aTo - x.aNow), camp = x.cNow + t * (x.cTo - x.cNow), vamp = x.vNow + t * (x.vTo - x.vNow);
            const float bank = two ? 0.8f : 0.707f;
            for (int i = done; i < done + m; i++) {
                x.ph += x.inc; if (x.ph >= 1) x.ph -= 1;
                float f = x.ph * TN; int k = int(f); f -= k; if (k >= TN) k = 0;
                float f4 = 2 * f; int k4 = 2 * k; if (f4 >= 1) { f4 -= 1; k4++; } k4 &= TN - 1;
                float ya = g8 * rd(a8, k, f) + g4 * rd(a4, k4, f4), yb = g8 * rd(b8, k, f) + g4 * rd(b4, k4, f4);
                float y = (ya + mx * (yb - ya)) * amp * bank;
                A[i] += y;
                if (two) {
                    x.ph2 += x.inc2; if (x.ph2 >= 1) x.ph2 -= 1;
                    float h = x.ph2 * TN; int j = int(h); h -= j; if (j >= TN) j = 0;
                    float h4 = 2 * h; int j4 = 2 * j; if (h4 >= 1) { h4 -= 1; j4++; } j4 &= TN - 1;
                    float za = g8 * rd(a8, j, h) + g4 * rd(a4, j4, h4), zb = g8 * rd(b8, j, h) + g4 * rd(b4, j4, h4);
                    B[i] += (za + mx * (zb - za)) * amp * bank;
                } else B[i] += y;
                if (sing || talk) {
                    float r = rd(r8, k, f), q = rd(r4, k4, f4);
                    if (sing) { float s = (c8 * r + c4 * q) * camp; M[i] += s * x.men; W[i] += s * x.women; }
                    if (talk) V[i] += (r + 0.5f * q) * vamp;
                }
                amp += da; camp += dc; vamp += dv; mx += dm;
            }
            x.left -= m; done += m;
        }
    }
    void render(Solo& x, float* out, int n) {
        const Tables& T = tables();
        int ta = std::min(NTONE - 2, int(c.tone));
        const float tm = c.tone - ta;
        int done = 0;
        while (done < n) {
            if (x.left == 0) {
                x.aNow = x.aTo; x.brNow = x.brTo;
                if (!x.active() && x.aNow <= 0) { x.key = -1; return; }
                bool first = x.aNow <= 0;
                tick(x);
                if (first) x.brNow = x.brTo;
                x.left = TICK;
            }
            const int m = std::min(n - done, x.left);
            float t = float(TICK - x.left) / TICK;
            const float inv = 1.0f / TICK;
            const float *da = T.at(W_SOLO + 2 * ta, x.lev), *ba = T.at(W_SOLO + 2 * ta + 1, x.lev);
            const float *db = T.at(W_SOLO + 2 * ta + 2, x.lev), *bb = T.at(W_SOLO + 2 * ta + 3, x.lev);
            const float syn = 0.7f * sat(1 - std::fabs(c.tone - 3)) + 0.2f * sat(c.tone - 3), one = 1 / (1 + 0.4f * syn);
            const float ck = std::exp(-1.0f / (0.004f * c.sr)), cg = 0.9f * c.sClick * (0.3f + 0.7f * x.vel);
            for (int i = done; i < done + m; i++, t += inv) {
                float br = x.brNow + t * (x.brTo - x.brNow);
                auto osc = [&](float ph) {
                    float f = ph * TN; int k = int(f); f -= k; if (k >= TN) k = 0;
                    float p = rd(da, k, f), q = rd(db, k, f);
                    p += br * (rd(ba, k, f) - p); q += br * (rd(bb, k, f) - q);
                    return p + tm * (q - p);
                };
                x.ph += x.inc; if (x.ph >= 1) x.ph -= 1;
                float y = osc(x.ph);
                if (syn > 0) { x.ph2 += x.inc2; if (x.ph2 >= 1) x.ph2 -= 1; y += syn * osc(x.ph2); }
                y *= one;
                if (x.click > 1e-3f) { y += cg * x.click * polar(x.rng); x.click *= ck; }
                out[i] += y * (x.aNow + t * (x.aTo - x.aNow));
            }
            x.left -= m; done += m;
        }
    }

    // One chunk of at most TICK samples. mic: the voice from Velvetz Mic (or silence). Writes the wet mix to L and R
    // and what must stay out of the phaser (bass, solo, voice) to DL and DR.
    void process(const float* mic, float* L, float* R, float* DL, float* DR, int n) {
        const Tables& T = tables();
        shared(n);
        float A[TICK], B[TICK], M[TICK], W[TICK], V[TICK], S[TICK];
        for (int i = 0; i < n; i++) A[i] = B[i] = M[i] = W[i] = V[i] = S[i] = 0;
        float envSum = 0, bite = 0, choirSum = 0, newest = 2, loudest = 0;
        for (auto& x : v)
            if (x.sounding()) {
                render(x, A, B, M, W, V, n);
                if (x.active()) { envSum += x.s.lv * x.s.lv; choirSum += x.c.lv * x.c.lv; bite += x.wait ? 0 : x.s.lv * x.s.lv * std::exp(-x.age / 0.09f); }
                if (x.s.st == 1 || x.s.st == 2) newest = std::min(newest, x.wait ? 0.0f : x.s.lv);
                loudest = std::max(loudest, x.s.lv);
            }
        leadTo = std::min(1.0f, newest > 1.5f ? loudest : newest);      // the brass filter follows the newest key, then the fade
        float soloSum = 0;
        if (c.solo > 0 || gO > 1e-4f) for (auto& x : so) { if (x.sounding()) { render(x, S, n); soloSum = std::max(soloSum, x.e.lv * x.e.lv); } }
        else for (auto& x : so) if (x.sounding()) x.kill();
        glowEnv = std::min(1.0f, envSum); choirEnv = std::min(1.0f, choirSum); soloEnv = soloSum;

        // bass section
        float bs[TICK];
        const bool bassOn = (c.bass > 0 || gB > 1e-4f) && (bEnv.st || bB > 0);
        bPitchNow += (1 - std::exp(-n / (0.010f * c.sr))) * (bPitch - bPitchNow);
        bEnv.step(1 - std::exp(-n / (0.006f * c.sr)), 1, 1, 1 - std::pow(1 - c.bRel, n / float(TICK)));
        bA = bB; bB = bEnv.lv * bEnv.lv * 0.40f;
        bassEnv = bEnv.lv * bEnv.lv;
        if (bassOn) {
            float bp = bPitchNow + 12 * c.octave + c.fine;
            bInc = clampf(440.0f * std::exp2((bp - 12 - 69) / 12) / c.sr, 1e-6f, 0.2f);          // 16'
            cBassLp = coef(clampf(700 + 6000 * bInc * 20, 500, 2600), 0.8f, c.sr);
            const float *t16 = T.at(2, Tables::level(bInc)), *t8 = T.at(2, Tables::level(2 * bInc));
            for (int i = 0; i < n; i++) {
                bPh += bInc; if (bPh >= 1) bPh -= 1;
                float f = bPh * TN; int k = int(f); f -= k; if (k >= TN) k = 0;
                float f2 = 2 * f; int k2 = 2 * k; if (f2 >= 1) { f2 -= 1; k2++; } k2 &= TN - 1;
                float y = (1.15f * c.contra * rd(t16, k, f) + c.cello * rd(t8, k2, f2)) * lerp(bA, bB, float(i) / n);
                bs[i] = fBass.low(cBassLp, y);
            }
        } else for (int i = 0; i < n; i++) bs[i] = 0;

        // bodies, choir, voice
        const float bowAmp = 0.35f * c.bow * c.bow * std::sqrt(std::min(envSum, 6.0f)) * (0.35f + 0.65f * std::min(1.0f, bite)) + 0.5f * c.bow * std::min(1.0f, bite) * 0.25f;
        const float breathAmp = 0.10f * c.breath * std::sqrt(std::min(choirSum, 6.0f));
        const bool sing = c.choir > 0 || gC > 1e-4f, talk = c.voice > 0 || gV > 1e-4f || gDry > 1e-4f;
        const float apart = 0.28f * (1 - std::fabs(c.mw));          // men a little left, women a little right; one group alone stands in the middle
        const bool vowels = bGain[0] + bGain[1] + bGain[2] > 1e-4f;
        float ens[3][TICK], voc[2][TICK];
        for (int i = 0; i < n; i++) {
            float in[2] = {A[i], B[i]};
            if (bowAmp > 1e-6f) { in[0] += bowAmp * polar(rng); in[1] += bowAmp * polar(rng); }
            float out[2];
            for (int s = 0; s < 2; s++) {
                float y = bDry * in[s];
                if (vowels) for (int k = 0; k < 3; k++) y += bGain[k] * fb[s][k].band(cb[k], in[s]);
                airZ[s] += airC * (in[s] - airZ[s]);
                y += air * (in[s] - airZ[s]);
                y = flp[s].low(clp, y);
                out[s] = fhp[s].high(chp, y);
            }
            float men = 0, women = 0;
            if (sing) {
                float nz = breathAmp * polar(rng);
                float a = M[i] + nz * 0.6f, b = W[i] + nz;
                for (int k = 0; k < 4; k++) { men += kFormGain[k] * ff[0][k].band(cf[0][k], a); women += kFormGain[k] * ff[1][k].band(cf[1][k], b); }
                men = gC * focus * (1.5f * men + 0.05f * a); women = gC * focus * (1.7f * women + 0.05f * b);
            }
            float l = gS * out[0], r = gS * out[1], so1 = gO * S[i] * c.sEns;
            float low = 0.35f * gB * bs[i];
            ens[0][i] = l + (0.9f + apart) * men + (0.9f - apart) * women + so1 + low;
            ens[1][i] = 0.5f * (l + r) + 0.9f * (men + women) + so1 + low;
            ens[2][i] = r + (0.9f - apart) * men + (0.9f + apart) * women + so1 + low;
            V[i] = lerp(V[i], 1.6f * 0.5f * (out[0] + out[1]) + 0.25f * V[i], 1 - c.vBody);
        }
        if (talk) vocoder(mic, V, voc[0], voc[1], n);
        ensemble(ens, L, R, n);

        // solo with its tremolo, bass, voice: past the phaser
        for (int i = 0; i < n; i++) {
            tremPh += c.tInc; if (tremPh >= 1) tremPh -= 1;
            float y = gO * S[i] * (1 - c.sEns), tl = 1, tr = 1;
            if (c.trem > 0) {
                float s = fastSin(tremPh);
                tl = 1 - c.trem * (0.5f + 0.5f * s); tr = 1 - c.trem * (0.5f + 0.5f * lerp(s, -s, c.tPan));
            }
            float b = 0.8f * gB * bs[i];
            DL[i] = y * tl + b + (talk ? voc[0][i] : 0);
            DR[i] = y * tr + b + (talk ? voc[1][i] : 0);
        }
    }

    void vocoder(const float* mic, const float* car, float* L, float* R, int n) {
        if (vShiftNow != c.vShift) {
            vShiftNow = c.vShift;
            for (int b = 0; b < NBAND; b++) {
                float hz = 170.0f * std::pow(7400.0f / 170.0f, b / float(NBAND - 1));
                va[b] = coef(hz, 3.3f, c.sr); vc[b] = coef(hz * c.vShift, 3.3f, c.sr);
            }
        }
        const Coef hp = coef(5200, 0.7f, c.sr);
        const float up = 1 - std::exp(-1.0f / (0.0015f * c.sr)), dn = c.vRel;
        for (int i = 0; i < n; i++) {
            float m = mic ? clampf(mic[i] * c.vGain, -4.0f, 4.0f) : 0.0f;
            micLevel += (std::fabs(m) > micLevel ? 0.02f : 0.0004f) * (std::fabs(m) - micLevel);
            float l = 0, r = 0;
            for (int b = 0; b < NBAND; b++) {
                if (!c.vHold) {
                    float y = std::fabs(vA[b][1].band(va[b], vA[b][0].band(va[b], m)));
                    vEnv[b] += (y > vEnv[b] ? up : dn) * (y - vEnv[b]);
                }
                float y = vC[b][1].band(vc[b], vC[b][0].band(vc[b], car[i])) * vEnv[b];
                l += y * ((b & 1) ? 1.25f : 0.75f); r += y * ((b & 1) ? 0.75f : 1.25f);
            }
            float s = std::fabs(vHp.high(hp, m));
            if (!c.vHold) vHissEnv += (s > vHissEnv ? up : 4 * dn) * (s - vHissEnv);
            float nz = 0.9f * c.vHiss * vHissEnv * vHpN.high(hp, polar(rng)) * std::min(1.0f, glowEnv);
            float g = 26.0f * gV;
            L[i] = g * l + 3 * gV * nz + gDry * m; R[i] = g * r + 3 * gV * nz + gDry * m;
        }
    }

    static inline float tapAt(const std::vector<float>& b, int w, float d) {
        int i = int(d); float f = d - i;
        float a = b[size_t((w - i) & (kEn - 1))], q = b[size_t((w - i - 1) & (kEn - 1))];
        return a + f * (q - a);
    }
    void ensemble(float in[3][TICK], float* L, float* R, int n) {
        const float ms = 0.001f * c.sr, inc = c.eRate * n / c.sr;
        eSlow += 0.62f * inc; eSlow -= std::floor(eSlow);
        eFast += 5.9f * inc; eFast -= std::floor(eFast);
        eCh += 0.45f * inc; eCh -= std::floor(eCh);
        const float dep = c.eDepth / 0.6f;               // Depth 60 % is the classic amount
        float to[5];
        const bool duo = c.ens == 2;
        for (int k = 0; k < 3; k++) {
            float s = duo ? (k == 1 ? 0.0f : (k ? -1.0f : 1.0f) * fastSin(eSlow * 1.0f)) : fastSin(eSlow + k / 3.0f);
            float f = duo ? (k == 1 ? 0.0f : (k ? -1.0f : 1.0f) * fastSin(eFast)) : fastSin(eFast + k / 3.0f);
            to[k] = ms * clampf(5.6f + dep * (1.75f * s + 0.17f * f), 0.4f, 40.0f);
        }
        to[3] = ms * clampf(8.5f + dep * 1.7f * fastSin(eCh), 0.4f, 40.0f);
        to[4] = ms * clampf(8.5f - dep * 1.7f * fastSin(eCh), 0.4f, 40.0f);
        if (dNow[0] <= 0) for (int k = 0; k < 5; k++) dNow[k] = to[k];
        eLp = coef(c.eTone, 0.75f, c.sr);
        const float q = 1 - std::exp(-n / (0.02f * c.sr));
        float wt[4];
        for (int k = 0; k < 4; k++) wt[k] = c.ens == 4 ? (k == 1 ? 0.72f : k == 3 ? 0.55f : 0.0f) : k == c.ens ? 1.0f : 0.0f;
        float w0[4], w1[4];
        for (int k = 0; k < 4; k++) { w0[k] = wNow[k]; wNow[k] += q * (wt[k] - wNow[k]); w1[k] = wNow[k]; }
        const bool useCh = w0[3] + w1[3] > 1e-4f, useTri = w0[1] + w1[1] + w0[2] + w1[2] > 1e-4f;
        for (int i = 0; i < n; i++) {
            const float t = float(i + 1) / n;
            for (int k = 0; k < 3; k++) en[k][size_t(enW)] = eIn[k].low(eLp, in[k][i]) + 1e-20f;
            float d[5] = {0, 0, 0, 0, 0};
            if (useTri) for (int k = 0; k < 3; k++) d[k] = eOut[k].low(eLp, tapAt(en[k], enW, lerp(dNow[k], to[k], t)));
            if (useCh) { d[3] = eOut[3].low(eLp, tapAt(en[0], enW, lerp(dNow[3], to[3], t))); d[4] = eOut[4].low(eLp, tapAt(en[2], enW, lerp(dNow[4], to[4], t))); }
            enW = (enW + 1) & (kEn - 1);
            const float x0 = in[0][i], x2 = in[2][i];
            const float off = lerp(w0[0], w1[0], t), tri = lerp(w0[1], w1[1], t), du = lerp(w0[2], w1[2], t), ch = lerp(w0[3], w1[3], t);
            L[i] = off * x0 + tri * (0.95f * d[0] + 0.62f * d[1] + 0.12f * d[2]) + du * (0.55f * x0 + 0.80f * d[0] - 0.35f * d[2]) + ch * (0.72f * x0 + 0.72f * d[3]);
            R[i] = off * x2 + tri * (0.95f * d[2] + 0.62f * d[1] + 0.12f * d[0]) + du * (0.55f * x2 + 0.80f * d[2] - 0.35f * d[0]) + ch * (0.72f * x2 + 0.72f * d[4]);
        }
        for (int k = 0; k < 5; k++) dNow[k] = to[k];
    }
};

// ---- phaser, old tape, tone, echo, reverb -------------------------------------------------------------------------------
struct Fx {
    static constexpr int kDl = 1 << 18, kRv = 16384, kTp = 4096;
    std::vector<float> dl[2], rv[8], ap[4], tp[2];
    int dlW = 0, rvW = 0, apW = 0, tpW = 0;
    float dlLp[2] = {0, 0}, rvLp[8] = {0}, rvPh = 0, lowS[2] = {0, 0}, highS[2] = {0, 0}, dlTime = 0, dc[2] = {0, 0};
    float phPh = 0, phZ[2][6] = {{0}, {0}}, phFb[2] = {0, 0}, phG[2] = {0, 0};
    float wowPh = 0, flPh = 0, wowD = 0, wowA = 0, wowB = 0, hissEnv = 0; uint32_t rng = 777;
    Svf wLp[2], wHp[2], hLp[2];
    float sr = 44100;
    Fx() {
        for (auto& b : dl) b.assign(kDl, 0.0f);
        for (auto& b : rv) b.assign(kRv, 0.0f);
        for (auto& b : ap) b.assign(2048, 0.0f);
        for (auto& b : tp) b.assign(kTp, 0.0f);
    }
    void clear() {
        for (auto& b : dl) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : rv) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : ap) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : tp) std::fill(b.begin(), b.end(), 0.0f);
        dlLp[0] = dlLp[1] = lowS[0] = lowS[1] = highS[0] = highS[1] = dc[0] = dc[1] = 0;
        for (float& v : rvLp) v = 0;
        for (auto& a : phZ) for (float& z : a) z = 0;
        phFb[0] = phFb[1] = 0; dlTime = 0; wowD = 0; hissEnv = 0;
        for (int i = 0; i < 2; i++) wLp[i] = wHp[i] = hLp[i] = Svf{};
    }
    static float tap(const std::vector<float>& b, int w, float d, int mask) {
        int i = int(d);
        float f = d - i;
        float a = b[size_t((w - i) & mask)], c = b[size_t((w - i - 1) & mask)];
        return a + f * (c - a);
    }
    struct Set {
        float pMix, pRate, pFb, pCol, wow, worn, hiss, drive, width, dMix, dSamples, dFb, dTone, rMix, rSize, rDamp, rMod, low, high, volume;
    };
    // The phaser works on the strings and the choir only.
    void phaser(float* L, float* R, int n, const Set& s) {
        phPh += s.pRate * n / sr; phPh -= std::floor(phPh);
        float* ch[2] = {L, R};
        for (int q = 0; q < 2; q++) {
            float lfo = fastSin(phPh + 0.18f * q);
            float hz = 260.0f * std::exp2(3.6f * s.pCol + 1.35f * lfo);
            float w = std::tan(kPi * clampf(hz, 60.0f, 0.4f * sr) / sr), to = (w - 1) / (w + 1);
            if (s.pMix <= 0) { phG[q] = to; continue; }
            for (int i = 0; i < n; i++) {
                float g = lerp(phG[q], to, float(i + 1) / n), x = ch[q][i], y = x + s.pFb * phFb[q];
                for (int k = 0; k < 6; k++) { float o = g * y + phZ[q][k]; phZ[q][k] = y - g * o; y = o; }
                phFb[q] = softClip(y);
                ch[q][i] = x * (1 - 0.35f * s.pMix) + 0.85f * s.pMix * y;
            }
            phG[q] = to;
        }
    }
    void process(float* L, float* R, int n, const Set& s) {
        const float k = sr / 44100.0f;
        static const float len[8] = {1423, 1637, 1877, 2141, 2399, 2687, 2957, 3251};
        static const float apLen[4] = {347, 113, 397, 131};
        float scale = (0.45f + 0.75f * s.rSize) * k;
        float t60 = 0.5f * std::pow(24.0f, s.rSize);
        float fb[8];
        for (int i = 0; i < 8; i++) fb[i] = std::pow(10.0f, -3.0f * len[i] * scale / (sr * t60));
        float damp = 0.08f + 0.8f * (1 - s.rDamp) * (1 - s.rDamp);
        damp = 1.0f - std::exp(-damp * 3.0f * 44100.0f / sr);
        float dCoef = 1.0f - std::exp(-kTwoPi * (300.0f * std::pow(40.0f, s.dTone)) / sr);
        float lowC = 1.0f - std::exp(-kTwoPi * 180.0f / sr), highC = 1.0f - std::exp(-kTwoPi * 4200.0f / sr);
        float dcC = 1.0f - std::exp(-kTwoPi * 12.0f / sr);
        float drv = 1.0f + 5.0f * s.drive * s.drive, comp = 1.0f / (1.0f + 1.6f * s.drive * s.drive);
        // old tape: a slow uneven wow, a faster flutter, the top and bottom gone, hiss that breathes with the music
        wowPh += 0.55f * n / sr;
        if (wowPh >= 1) { wowPh -= 1; wowA = wowB; wowB = hashBi(rng += 7919u); }
        flPh += 6.7f * n / sr; flPh -= std::floor(flPh);
        float e = wowPh * wowPh * (3 - 2 * wowPh);
        float wowTo = 0.001f * sr * (0.6f + s.wow * s.wow * (5.5f + 3.2f * lerp(wowA, wowB, e) + 1.7f * fastSin(wowPh) + 0.10f * fastSin(flPh)));
        if (wowD <= 0) wowD = wowTo;
        const bool tape = s.worn > 0;
        const Coef cL = coef(15000.0f * std::exp2(-2.5f * s.worn), 0.8f, sr), cH = coef(20.0f * std::exp2(3.6f * s.worn), 0.7f, sr), cN = coef(5200, 0.6f, sr);
        if (dlTime <= 0) dlTime = s.dSamples;
        const float wow0 = wowD;
        for (int i = 0; i < n; i++) {
            float l = L[i], r = R[i];
            dc[0] += dcC * (l - dc[0]); dc[1] += dcC * (r - dc[1]);
            l -= dc[0]; r -= dc[1];
            tp[0][size_t(tpW)] = l; tp[1][size_t(tpW)] = r;
            if (s.wow > 0) { float d = lerp(wow0, wowTo, float(i + 1) / n); l = tap(tp[0], tpW, d, kTp - 1); r = tap(tp[1], tpW, d, kTp - 1); }
            tpW = (tpW + 1) & (kTp - 1);
            float mid = 0.5f * (l + r), side = 0.5f * (l - r) * s.width;
            hissEnv += (std::fabs(mid) > hissEnv ? 0.002f : 0.00004f) * (std::fabs(mid) - hissEnv);
            l = mid + side; r = mid - side;
            if (s.hiss > 0) {
                float h = 0.16f * s.hiss * s.hiss * std::min(0.35f, hissEnv);
                l += h * hLp[0].low(cN, polar(rng)); r += h * hLp[1].low(cN, polar(rng));
            }
            if (s.drive > 0) { l = softClip(l * drv) * comp; r = softClip(r * drv) * comp; }
            if (tape) { l = wHp[0].high(cH, wLp[0].low(cL, l)); r = wHp[1].high(cH, wLp[1].low(cL, r)); }
            lowS[0] += lowC * (l - lowS[0]); lowS[1] += lowC * (r - lowS[1]);
            highS[0] += highC * (l - highS[0]); highS[1] += highC * (r - highS[1]);
            l += s.low * lowS[0] + s.high * (l - highS[0]);
            r += s.low * lowS[1] + s.high * (r - highS[1]);
            dlTime += (s.dSamples - dlTime) * 0.0005f;
            float dL = tap(dl[0], dlW, dlTime, kDl - 1), dR = tap(dl[1], dlW, dlTime, kDl - 1);
            dlLp[0] += dCoef * (dL - dlLp[0]); dlLp[1] += dCoef * (dR - dlLp[1]);
            dl[0][size_t(dlW)] = (l + r) * 0.5f * (s.dMix > 0 ? 1.0f : 0.0f) + s.dFb * dlLp[1] + 1e-20f;
            dl[1][size_t(dlW)] = s.dFb * dlLp[0] + 1e-20f;
            dlW = (dlW + 1) & (kDl - 1);
            l += s.dMix * dlLp[0]; r += s.dMix * dlLp[1];
            {
                float in[2] = {l, r};
                for (int q = 0; q < 4; q++) {
                    float d = apLen[q] * k;
                    float o = tap(ap[q], apW, d, 2047);
                    float v = in[q & 1] - 0.6f * o;
                    ap[q][size_t(apW)] = v + 1e-20f;
                    in[q & 1] = o + 0.6f * v;
                }
                rvPh += 0.31f / sr;
                if (rvPh > 1) rvPh -= 1;
                float o[8];
                for (int q = 0; q < 8; q++) {
                    float d = len[q] * scale + s.rMod * 9.0f * k * (1.0f + fastSin(rvPh + q * 0.125f));
                    float v = tap(rv[q], rvW, d, kRv - 1);
                    rvLp[q] += damp * (v - rvLp[q]);
                    o[q] = rvLp[q];
                }
                float wl = 0.5f * (o[0] - o[2] + o[4] - o[6]), wr = 0.5f * (o[1] - o[3] + o[5] - o[7]);
                for (int step = 1; step < 8; step <<= 1)
                    for (int a = 0; a < 8; a += step << 1)
                        for (int b = a; b < a + step; b++) {
                            float u = o[b], v = o[b + step];
                            o[b] = u + v; o[b + step] = u - v;
                        }
                for (int q = 0; q < 8; q++) rv[q][size_t(rvW)] = in[q & 1] * 0.5f + o[q] * 0.35355339f * fb[q] + 1e-20f;
                l += s.rMix * wl; r += s.rMix * wr;
            }
            apW = (apW + 1) & 2047;
            rvW = (rvW + 1) & (kRv - 1);
            L[i] = softClip(l * s.volume);
            R[i] = softClip(r * s.volume);
        }
        wowD = wowTo;
    }
};
} // namespace vz
