// Velvetz engine probe: runs the real plugin class with no host. tools/run_probe.py runs its parts side by side.
// Checks the pitch of both feet, how clean high notes are, that the six registers differ and the sweep between them has
// no holes, the ensemble's width and mono sum, Together and Each Key, the bass, the solo, the chord keys, the words,
// the voice (through the real bus, standing in for Velvetz Mic), every factory program (finite, bounded, audible,
// balanced, ends after release), the live display's limits, a random stress run, and how fast it runs.
// Writes build/levels_<part>.txt; tools/run_probe.py joins them into build/levels.txt for tools/bank.py --level.
#define GC_PLUGIN_ENTRY(X)
#include "../src/Velvetz.cpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using E = mpc::MidiEvent;
using Clock = std::chrono::steady_clock;

static void check(bool ok, const char* label) {
    if (!ok) { std::fprintf(stderr, "FAIL %s\n", label); std::exit(1); }
}
static Velvetz* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0, bpm = 120, ppq = 0;
static bool playing = false;
static long rendered = 0;
static std::vector<float> tape;      // interleaved, when recording
static bool record = false;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n;
    c.midi = events.begin(); c.numMidiEvents = int(events.size());
    c.sampleRate = rate;
    c.transport.valid = true; c.transport.tempoValid = true; c.transport.bpm = bpm;
    c.transport.playing = playing; c.transport.ppqValid = playing; c.transport.ppqPos = ppq;
    auto start = Clock::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Clock::now() - start).count();
    rendered += n;
    if (playing) ppq += n * bpm / (60.0 * rate);
    for (int j = 0; j < n; j++) {
        check(std::isfinite(L[j]) && std::isfinite(R[j]), "finite");
        check(std::fabs(L[j]) <= 1.0f && std::fabs(R[j]) <= 1.0f, "bounded");
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void fresh(int program) {
    delete plugin;
    plugin = new Velvetz();
    plugin->prepare(rate, 512);
    plugin->setProgram(program);
    plugin->reset();
    playing = false; ppq = 0;
}
static void setp(int id, float v) { plugin->set(id, v); }
static void wav(const char* path) {
    FILE* f = std::fopen(path, "wb");
    check(f, "wav file");
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2);
    u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}
// Strings and nothing else: no effects, no movement.
static void bare(float reg = 0, float feet = -100) {
    fresh(0);
    for (int id : {kdrift, kplayers, kbow, kanim, kens, kbass, kchoir, ksolo, kvoice, krmix, kdmix, kpmix, kwow, kworn, khiss, kdrive, kvellevel, kscoop,
                   kstagger, kvib, kstrum, kchord})
        setp(id, 0);
    setp(kvolume, -8); setp(kreg, reg); setp(kfeet, feet); setp(katk, 2); setp(krel, 60); setp(kstrings, 80); setp(kkeying, 0); setp(kbright, 0);
}
static std::vector<double> capture(int N) {
    std::vector<double> x(N);
    for (int s = 0; s < N; s += 128) { block(128); for (int i = 0; i < 128; i++) x[s + i] = L[i]; }
    return x;
}
static double power(const std::vector<double>& x, double hz) {       // Blackman-Harris window, one DFT bin
    const double pi = 3.14159265358979323846;
    int N = int(x.size());
    double re = 0, im = 0, w = 2 * pi * hz / rate;
    for (int i = 0; i < N; i++) {
        double a = 2 * pi * i / N, v = x[i] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a));
        re += v * std::cos(w * i); im -= v * std::sin(w * i);
    }
    return re * re + im * im;
}

static double hz(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }
static std::vector<double> held(int note) {
    block(128, {E::noteOn(0, note, 100)});
    for (int i = 0; i < 80; i++) block(128);
    return capture(16384);
}
static double db(double p) { return 10 * std::log10(p + 1e-30); }
// power between the harmonics of f0, next to the power on them
static double between(const std::vector<double>& x, double f0) {
    const int N = int(x.size());
    double on = 0, off = 0;
    for (int bin = 8; bin < N / 2; bin++) {
        double f = bin * rate / N, nearest = std::round(f / f0) * f0;
        bool harmonic = std::fabs(f - nearest) < 8 * rate / N;
        if (!harmonic && (bin % 3)) continue;           // a third of the bins between harmonics is enough
        (harmonic ? on : off) += power(x, f) * (harmonic ? 1 : 3);
    }
    return db(off / on);
}


static double rms(int blocks, double* side = nullptr, double* mono = nullptr) {
    double e = 0, d = 0, m = 0;
    for (int b = 0; b < blocks; b++) { block(128); for (int i = 0; i < 128; i++) { e += L[i] * L[i] + R[i] * R[i]; d += (L[i] - R[i]) * (L[i] - R[i]) / 2; m += (L[i] + R[i]) * (L[i] + R[i]) / 2; } }
    if (side) *side = db(d / (e + 1e-30));
    if (mono) *mono = db(m / (e + 1e-30));
    return db(e / (2.0 * 128 * blocks) + 1e-30);
}
static void pitch() {
    bare();
    auto a = held(69);
    double best = 0, at = 0;
    for (double f = 436; f < 444; f += 0.1) { double p = power(a, f); if (p > best) { best = p; at = f; } }
    std::printf("pitch: A4 at 8' plays at %.1f Hz\n", at);
    check(std::fabs(at - 440) < 0.25, "A4 = 440 Hz");
    bare(0, 100);
    auto b = held(69);
    std::printf("feet: at 4', 880 Hz is %.1f dB next to 440 Hz\n", db(power(b, 880) / (power(b, 440) + 1e-30)));
    check(power(b, 880) > 1000 * power(b, 440), "4' plays an octave up");
    for (int note : {60, 84, 96}) for (float reg : {0.0f, 60.0f}) {
        bare(reg);
        double d = between(held(note), hz(note));
        std::printf("purity: note %d, register %.0f: power between the harmonics %.1f dB\n", note, reg, d);
        check(d < -50, "high notes stay on their harmonics");
    }
}
static void registers() {
    double lv[26];
    for (int i = 0; i <= 25; i++) {
        bare(i * 4.0f, 0);
        block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 60, 100), E::noteOn(0, 64, 100)});
        for (int k = 0; k < 40; k++) block(128);
        lv[i] = rms(200);
    }
    double lo = 0, hi = -99;
    for (double x : lv) { lo = std::min(lo, x); hi = std::max(hi, x); }
    std::printf("registers: loudness over the whole sweep %.1f to %.1f dB\n", lo, hi);
    for (int i = 0; i <= 25; i += 5) std::printf("  register %d: %.1f dB\n", i / 5, lv[i]);
    check(hi - lo < 9, "the register sweep has no holes");
}
static void ensembleTest() {
    const char* names[] = {"Off", "Triple", "Duo", "Chorus", "Trio + Ch"};
    for (int e = 0; e < 5; e++) {
        bare(4, 0); setp(kens, float(e)); setp(kensdepth, 60);
        block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 63, 100)});
        for (int k = 0; k < 60; k++) block(128);
        double side, mono, lv = rms(1000, &side, &mono);
        std::printf("ensemble %-9s: %.1f dB, side %.1f dB, summed to mono %.1f dB\n", names[e], lv, side, mono);
        if (e) check(side > -14 && side < 1, "the ensemble is wide");
        if (e) check(mono > -5, "the ensemble survives mono");
    }
}
static void keying() {
    bare(); setp(katk, 800); setp(kkeying, 1);
    block(128, {E::noteOn(0, 60, 100)});
    for (int k = 0; k < 400; k++) block(128);
    double one = rms(20);
    block(128, {E::noteOn(0, 67, 100)});
    double two = rms(20);
    bare(); setp(katk, 800);
    block(128, {E::noteOn(0, 60, 100)});
    for (int k = 0; k < 400; k++) block(128);
    block(128, {E::noteOn(0, 67, 100)});
    double each = rms(20);
    std::printf("keying: a second key adds %.1f dB at once in Together, %.1f dB in Each Key\n", two - one, each - one);
    check(two - one > 1.5 && each - one < 0.8, "Together joins the note already swelling, Each Key swells alone");
    // bass: the lowest key under the split, one octave down
    bare(); setp(kstrings, 0); setp(kbass, 100); setp(kbsplit, 60); setp(kcontra, 100); setp(kcello, 0);
    block(128, {E::noteOn(0, 57, 100), E::noteOn(0, 45, 100), E::noteOn(0, 72, 100)});
    for (int k = 0; k < 80; k++) block(128);
    auto b = capture(16384);
    std::printf("bass: 55 Hz %.1f dB, 110 Hz %.1f dB, 523 Hz %.1f dB\n", db(power(b, 55)), db(power(b, 110)), db(power(b, 523.25)));
    check(power(b, 55) > power(b, 110) && power(b, 55) > 100 * power(b, 523.25), "contrabass under the lowest key");
    // chords: one key, in a key
    bare(); setp(kchord, 9);
    auto c = held(57);                                      // A3 min 9: A C E G B
    for (int n : {57, 60, 64, 67, 71}) check(power(c, hz(n)) > 1e-3 * power(c, hz(57)), "Min 9 plays five notes");
    check(power(c, hz(61)) < 1e-3 * power(c, hz(57)), "Min 9 has no major third");
    bare(); setp(kchord, 13); setp(kckey, 0);
    auto d = held(62);                                      // D in C major: D F A C
    for (int n : {62, 65, 69, 72}) check(power(d, hz(n)) > 1e-3 * power(d, hz(62)), "Key 7th stays in the key");
    std::printf("chords: Min 9 and Key 7th play the right notes\n");
    // solo: Top Note follows the highest key only
    bare(); setp(kstrings, 0); setp(ksolo, 90); setp(kstone, 25); setp(ksbright, 0); setp(ksclick, 0); setp(ksmode, 2); setp(kssus, 100); setp(ksens, 0);
    block(128, {E::noteOn(0, 57, 100), E::noteOn(0, 69, 100), E::noteOn(0, 64, 100)});
    for (int k = 0; k < 80; k++) block(128);
    auto s = capture(16384);
    std::printf("solo: Top Note: A4 is %.1f dB over E4\n", db(power(s, 440) / (power(s, hz(64)) + 1e-30)));
    check(power(s, 440) > 1000 * power(s, hz(64)), "Top Note plays the top note");
}
static void vowels() {
    // the men's Oo and Ee put their second formant in different places (870 and 2290 Hz)
    double r[2];
    for (int k = 0; k < 2; k++) {
        bare(); setp(kstrings, 0); setp(kchoir, 100); setp(kmw, -100); setp(kcfeet, -100); setp(kbreath, 0); setp(kvowel, k ? 100 : 0); setp(kcatk, 5);
        auto x = held(45);
        double lo = 0, hi = 0;
        for (int h = 7; h <= 9; h++) lo += power(x, 110.0 * h);
        for (int h = 19; h <= 22; h++) hi += power(x, 110.0 * h);
        r[k] = db(hi / lo);
    }
    std::printf("vowels: 2.2 kHz over 0.9 kHz: %.1f dB in Oo, %.1f dB in Ee\n", r[0], r[1]);
    check(r[1] > r[0] + 12, "Oo and Ee are different vowels");
    // Words: the vowel moves from chord to chord
    bare(); setp(kstrings, 0); setp(kchoir, 100); setp(kwords, 1); setp(kwglide, 5); setp(kcatk, 5); setp(kcrel, 30); setp(kmw, -100); setp(kcfeet, -100);
    double f[2];
    for (int k = 0; k < 2; k++) {
        auto x = held(45); double a = 0, b = 0;
        for (int h = 6; h <= 10; h++) a += power(x, 110.0 * h);
        for (int h = 1; h <= 3; h++) b += power(x, 110.0 * h);
        f[k] = db(a / b);
        block(128, {E::noteOff(0, 45)}); for (int i = 0; i < 200; i++) block(128);
    }
    std::printf("words: Oo Ah: 0.9 kHz over the lows %.1f dB, then %.1f dB\n", f[0], f[1]);
    check(f[1] > f[0] + 4, "Words moves the vowel with every chord");
}
static void voice() {
    Bus bus; BusWriter w; std::vector<float> m(128);
    auto run = [&](bool talk, double formant, bool hold) {
        double e = 0; static double ph = 0;
        for (int k = 0; k < 500; k++) {
            for (int i = 0; i < 128; i++) { ph += formant / rate; m[size_t(i)] = talk ? 0.35f * float(std::sin(2 * 3.14159265 * ph)) : 0.0f; }
            if (!hold || talk) w.write(bus.bus(), m.data(), m.data(), 128);
            block(128);
            if (k >= 200) for (int i = 0; i < 128; i++) e += L[i] * L[i];
        }
        return db(e / (300 * 128) + 1e-30);
    };
    bare(); setp(kstrings, 0); setp(kvoice, 90); setp(kvbody, 100);
    block(128, {E::noteOn(0, 45, 100), E::noteOn(0, 57, 100)});
    double quiet = run(false, 500, false), loud = run(true, 900, false);
    auto spec = [&] { std::vector<double> x(16384); double ph = 0; for (int s = 0; s < 16384; s += 128) { for (int i = 0; i < 128; i++) { ph += 900 / rate; m[size_t(i)] = 0.35f * float(std::sin(2 * 3.14159265 * ph)); } w.write(bus.bus(), m.data(), m.data(), 128); block(128); for (int i = 0; i < 128; i++) x[size_t(s + i)] = L[i]; } return x; }();
    std::printf("voice: silence in %.1f dB, a 900 Hz tone in %.1f dB; the chord at 880 Hz is %.1f dB over 220 Hz\n", quiet, loud, db(power(spec, 880) / power(spec, 220)));
    check(quiet < -80 && loud > -50, "the voice opens the chord");
    check(power(spec, 880) > 10 * power(spec, 220), "the voice's band opens the same band of the chord");
    setp(kvhold, 1); block(128);
    double kept = run(false, 0, false);
    std::printf("voice: Hold keeps singing at %.1f dB with the mouth shut\n", kept);
    check(kept > loud - 6, "Hold freezes the word");
}

static void programs(bool wavs, int part, int parts) {        // one of `parts` shares of the bank: the shares run side by side
    FILE* levels = std::fopen(("build/levels_" + std::to_string(part) + ".txt").c_str(), "w");
    check(levels, "build/levels file");
    int count = plugin->numPrograms();
    for (int index = part; index < count; index += parts) {
        fresh(index);
        std::string name = plugin->programName(index);
        bool mono = false;
        double eL = 0, eR = 0, tail = 0; float peak = 0;
        const int hold = int(3.0 * rate), total = int(5.0 * rate);
        record = wavs; tape.clear();
        // programs with a Voice are levelled while somebody sings: a 130 Hz buzz with three vowel peaks, four syllables a second
        const bool sung = plugin->get(kvoice) > 0;
        Bus bus; BusWriter w; double vp = 0;
        for (int s = 0; s < total; s += 128) {
            if (sung) {
                float m[128];
                for (int i = 0; i < 128; i++) {
                    double t = (s + i) / rate, y = 0, am = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * 4 * t);
                    vp += 130 / rate; vp -= std::floor(vp);
                    for (int h = 1; h <= 30; h++) {
                        double f = 130.0 * h, g = std::exp(-std::pow((f - 650) / 220, 2)) + 0.6 * std::exp(-std::pow((f - 1200) / 260, 2)) + 0.3 * std::exp(-std::pow((f - 2600) / 350, 2)) + 0.05;
                        y += g * std::sin(2 * 3.14159265358979 * h * vp + h * h);
                    }
                    m[i] = s < hold ? float(0.10 * am * y) : 0.0f;
                }
                w.write(bus.bus(), m, m, 128);
            }
            if (s == 0 && mono) block(128, {E::noteOn(0, 36, 100)});
            else if (s == 0) block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 60, 100), E::noteOn(0, 64, 100)});
            else if (mono && s / 128 == hold / 256) block(128, {E::noteOn(0, 41, 100), E::noteOff(0, 36)});
            else if (s / 128 == hold / 128) block(128, {E::noteOff(0, 41), E::noteOff(0, 36), E::noteOff(0, 48), E::noteOff(0, 55), E::noteOff(0, 60), E::noteOff(0, 64)});
            else block(128);
            if (s < hold)
                for (int i = 0; i < 128; i++) {
                    eL += L[i] * L[i]; eR += R[i] * R[i];
                    peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
                }
        }
        if (wavs) { wav(("build/demo/" + name + ".wav").c_str()); }
        record = false;
        for (int s = 0; s < int(40 * rate); s += 512) block(512);
        for (int i = 0; i < 512; i++) tail = std::max(tail, double(std::fabs(L[i]) + std::fabs(R[i])));
        double rms = 10 * std::log10((eL + eR) / (2.0 * hold) + 1e-20), bal = 10 * std::log10((eL + 1e-20) / (eR + 1e-20));
        std::printf("%-18s RMS %6.1f dB  peak %5.2f  L-R %+4.1f dB  rest %.1e\n", name.c_str(), rms, peak, bal, tail);
        std::fprintf(levels, "LEVEL\t%s\t%.2f\t%.3f\t%.2f\n", name.c_str(), rms, peak, bal);
        check(rms > -45, "audible");
        check(peak < 0.98f, "under full scale");
        check(std::fabs(bal) < 3.0, "balanced left and right");
        check(tail < 2e-3, "silent 40 s after release");
    }
    std::fclose(levels);
}

static void display() {
    fresh(0);
    float last[Count];
    auto snap = [&] { for (int j = kSound; j < Count; j++) last[j] = plugin->get(j); };
    auto changed = [&] { int n = 0; for (int j = kSound; j < Count; j++) n += plugin->get(j) != last[j]; return n; };
    snap();
    block(128, {E::noteOn(0, 60, 100), E::noteOn(0, 67, 100)});
    for (int s = 0; s < int(1.9 * rate); s += 128) block(128);
    check(changed() == 0, "display quiet for 2 s after a load");
    int most = 0, total = 0;
    for (int s = 0; s < int(4 * rate); s += 128) {
        if (s / 128 == 300) block(128, {E::noteOn(0, 72, 110)});
        snap(); block(128); int n = changed(); most = std::max(most, n); total += n;
        for (int q = 0; q < 2; q++) {
            float f = plugin->get(kglow1 + q) * (GLOWS - 1), m = plugin->get(kmeter1 + q) * (METERS - 1);
            check(std::fabs(f - std::round(f)) < 1e-3f && std::fabs(m - std::round(m)) < 1e-3f, "display values sit on film-strip frames");
        }
    }
    std::printf("display: %d reports in 4 s of playing, at most %d in a block\n", total, most);
    check(total >= 2, "display moves while notes play");
    check(most <= 8 && total <= 4 * 90, "display stays inside its budget");
    block(128, {E::noteOff(0, 60), E::noteOff(0, 67), E::noteOff(0, 72)});
    for (int s = 0; s < int(30 * rate); s += 512) block(512);
    for (int q = 0; q < 4; q++) check(plugin->get(kmeter1 + q) == 0.0f, "meters are dark in silence");
}

static void stress(double sr) {
    uint32_t r = 22222;
    auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) * (1.0f / 16777216.0f); };
    {
        rate = sr;
        fresh(0);
        int held[8] = {0};
        for (long s = 0; s < long(12 * sr);) {
            int n = 1 + int(rnd() * rnd() * 511);
            for (int k = 0; k < 6; k++) {
                int j = int(rnd() * kSound);
                const auto& d = plugin->param(j);
                setp(j, d.min + rnd() * (d.max - d.min));
            }
            if (rnd() < 0.02f) plugin->setProgram(int(rnd() * plugin->numPrograms()));
            if (rnd() < 0.004f) plugin->reset();
            if (rnd() < 0.01f) { playing = !playing; ppq = rnd() * 64; }
            if (rnd() < 0.01f) bpm = 30 + rnd() * 300;
            int slot = int(rnd() * 8), note = 12 + int(rnd() * 108);
            if (rnd() < 0.5f) {
                if (held[slot]) block(n, {E::noteOff(0, held[slot])});
                else block(n, {E::noteOn(0, note, 1 + int(rnd() * 126), int(rnd() * n)), E::cc(0, 1, int(rnd() * 127)), E::cc(0, 64, rnd() < 0.3f ? 127 : 0)});
                held[slot] = held[slot] ? 0 : note;
            } else block(n);
            s += n;
        }
    }
    rate = 44100; bpm = 120; playing = false;
    std::printf("stress: random parameters, programs, resets, tempo, transport and notes at %.0f Hz passed\n", sr);
}

static void retrigger() {
    fresh(0);
    float worst = 0, prev = 0, peak = 0;
    for (int hit = 0; hit < 12; hit++) {
        block(128, {E::noteOn(0, 57, 120)});
        for (int k = 0; k < 20; k++) {
            if (k) block(128);
            for (int i = 0; i < 128; i++) { worst = std::max(worst, std::fabs(L[i] - prev)); peak = std::max(peak, std::fabs(L[i])); prev = L[i]; }
        }
    }
    std::printf("played again: largest step %.4f against a peak of %.3f\n", worst, peak);
    check(worst < 0.5f * peak + 0.02f, "notes played again do not pop");
}

static void speed() {
    struct Case { const char* what; int notes; bool all; };
    for (const Case& c : {Case{"four notes, strings only", 4, false}, Case{"16 notes, two banks, choir, bass, solo, voice, phaser, tape", 16, true}}) {
        fresh(0);
        setp(kplayers, 0); setp(kchoir, 0); setp(kbass, 0); setp(ksolo, 0); setp(krel, 12000);
        if (c.all) { setp(kplayers, 60); setp(kchoir, 80); setp(kbass, 80); setp(ksolo, 80); setp(kstone, 75); setp(kssus, 100); setp(kvoice, 80); setp(kpmix, 60); setp(kwow, 40); setp(kworn, 40); setp(khiss, 20); setp(kens, 4); setp(kreg, 50); setp(kanim, 40); }
        block(128);
        for (int i = 0; i < c.notes; i++) block(128, {E::noteOn(0, 36 + 4 * i, 100)});
        spent = 0; rendered = 0;
        for (int s = 0; s < int(8 * rate); s += 128) block(128);
        std::printf("speed: %s: %.2f %% of one core of this computer (%.0f x real time)\n", c.what,
                    100 * spent / (rendered / rate), rendered / rate / spent);
    }
}

// probe core | programs <part> <parts> [--wav] | stress <rate> | speed
int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    plugin = new Velvetz();
    if (what == "core") { pitch(); registers(); ensembleTest(); keying(); vowels(); voice(); display(); retrigger(); }
    else if (what == "programs" && argc > 3) programs(argc > 4 && !std::strcmp(argv[4], "--wav"), std::atoi(argv[2]), std::atoi(argv[3]));
    else if (what == "stress" && argc > 2) stress(std::atof(argv[2]));
    else if (what == "speed") speed();
    else { std::fprintf(stderr, "probe: core | programs part parts [--wav] | stress rate | speed\n"); return 2; }
    std::printf("probe %s: all checks passed\n", what.c_str());
    return 0;
}
