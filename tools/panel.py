"""One ordered contract for Velvetz: the parameter list (order and ids are permanent once released), which page and
Q-Link column each parameter is on, and src/vz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/vz_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.2.0"
UID = "Vvtz"
DESCRIPTION = ("String machine in the spirit of the 1970s ensembles. One Register knob sweeps from violin through viola, "
               "cello, brass and organ to choir; every sound runs through a triple delay-line ensemble. Beside the strings: "
               "a choir of men and women that can sing words, a contrabass and cello section, a solo section from bass "
               "to electric piano to lead, and a sixteen-band voice that lets a microphone sing the chords (with the "
               "Velvetz Mic effect on the microphone's track). One-key soul chords, phaser, echo, reverb and old tape.")
root = pathlib.Path(__file__).resolve().parents[1]

REGS = ["Violin", "Viola", "Cello", "Brass", "Organ", "Choir"]
VOWELS = ["Oo", "Oh", "Ah", "Eh", "Ee"]
TONES = ["Bass", "E-Piano", "Clavi", "Synth", "Pluto"]
LSHAPES = ["Sine", "Triangle", "Saw", "Square", "Steps", "Drift"]
SYNC = ["Free", "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16"]
DIVS = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]
ENS = ["Off", "Triple", "Duo", "Chorus", "Trio + Ch"]
KEYING = ["Each Key", "Together"]
WORDS = ["Off", "Oo Ah", "Ah Oh", "Wah", "Yeah", "Doo Wah", "Hallelu", "Any"]
WSTEP = ["Chord", "1 Bar", "1/2", "1/4", "1/8"]
ZONES = ["Layer", "Low", "High"]
SMODES = ["Poly", "Mono", "Top Note"]
OFFON = ["Off", "On"]
CHORDS = ["Off", "Octaves", "Fifths", "Major", "Minor", "Maj 7", "Min 7", "Dom 9", "Maj 9", "Min 9", "Min 11", "6 / 9", "Sus 13",
          "Key 7th", "Key 9th"]
ROOTS = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]
CKEYS = [r + m for r in ROOTS for m in (" maj", " min")]
VOICINGS = ["Close", "Open", "Drop 2", "Wide"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


def whole(id, name, val, lo, hi, unit=""):
    add(id, name, val, lo, hi, unit, "int")


# Parameter 0 is the master volume: the MPC nudges parameter 0 on every load. It is drawn on the PLAY page (MASTER).
page("PLAY")
col("MASTER")
add("volume", "Volume", -8, -40, 6, "dB", dec=1)
master = slots

page("STAGE")
col("STRINGS")
add("reg", "Register", 20, unit="")                  # Violin > Viola > Cello > Brass > Organ > Choir, one smooth sweep
add("feet", "Feet", 0, -100, 100, "")                # 8' > both > 4'
add("atk", "Crescendo", 90, 2, 8000, "ms", "log")
add("rel", "Release", 700, 20, 12000, "ms", "log")
col("MIX")
add("strings", "Strings", 80)
add("choir", "Choir", 0)
add("solo", "Solo", 0)
add("bass", "Bass", 0)
col("ENSEMBLE")
choice("ens", "Ensemble", ENS, 1)
add("ensdepth", "Ensemble Depth", 60)
add("ensrate", "Ensemble Speed", 100, 25, 400, "%", "log", dec=0)
add("enstone", "Ensemble Tone", 60)                  # the bandwidth of the delay chips

page("STRINGS")
col("BOW")
add("bright", "Bright", 0, -100, 100)
add("players", "Players", 0)                         # a second bank of oscillators, detuned and on the other side
add("bow", "Bow Noise", 0)
add("drift", "Drift", 10)
col("ANIMATE")
add("anim", "Animate", 0, -100, 100)                 # an LFO moves the Register
add("arate", "Animate Rate", 0.3, 0.02, 20, "Hz", "log", dec=2)
choice("animsync", "Animate Sync", SYNC, 0)
choice("ashape", "Animate Shape", LSHAPES, 1)
col("KEYING")
choice("keying", "Keying", KEYING, 0)                # an envelope for every key, or one for all of them as on the originals
add("vellevel", "Velocity", 25)
add("scoop", "Scoop", 0)                             # notes slide up into pitch
add("stagger", "Stagger", 0)                         # the players do not all start at once
col("BASS SECTION")
add("contra", "Contrabass", 80)
add("cello", "Bass Cello", 60)
whole("bsplit", "Bass Split", 60, 24, 96)
add("brel", "Bass Release", 250, 20, 8000, "ms", "log")

page("CHOIR")
col("SINGERS")
add("mw", "Men / Women", 0, -100, 100, "")
add("vowel", "Vowel", 50, unit="")
add("cfeet", "Choir Feet", -40, -100, 100, "")
add("breath", "Breath", 12)
col("CHOIR SHAPE")
add("catk", "Choir Attack", 140, 2, 8000, "ms", "log")
add("crel", "Choir Release", 800, 20, 12000, "ms", "log")
add("csize", "Choir Size", 0, -12, 12, "st", dec=1)  # small heads or giants
add("cfocus", "Choir Focus", 50)
col("CHANT")
choice("words", "Words", WORDS, 0)
choice("wstep", "Words Step", WSTEP, 0)
add("wglide", "Words Glide", 120, 5, 3000, "ms", "log")
add("wamt", "Words Amount", 100)

page("VOICE")
col("VOICE")
add("voice", "Voice", 0)
add("vbody", "Voice Body", 60)                       # what sings: the string register, or a plain bright saw
add("vhiss", "Voice S", 40)                          # the s and t sounds
add("vgain", "Mic Gain", 0, -24, 24, "dB", dec=1)
col("THROAT")
add("vshift", "Voice Shift", 0, -12, 12, "st", dec=1)
add("vspeed", "Voice Smooth", 25)
choice("vhold", "Voice Hold", OFFON, 0)
add("vdry", "Mic Thru", 0)

page("SOLO")
col("TONE")
add("stone", "Tone", 25, unit="")                    # Bass > E-Piano > Clavi > Synth > Pluto
whole("soct", "Solo Octave", 0, -2, 2)
add("sbright", "Solo Bright", 50)
add("sclick", "Solo Click", 15)
col("SOLO SHAPE")
add("satk", "Solo Attack", 3, 1, 5000, "ms", "log")
add("sdec", "Solo Decay", 1200, 10, 12000, "ms", "log")
add("ssus", "Solo Sustain", 30)
add("srel", "Solo Release", 350, 10, 12000, "ms", "log")
col("TREMOLO")
add("trem", "Tremolo", 0)
add("trate", "Tremolo Rate", 4.5, 0.1, 20, "Hz", "log", dec=2)
add("tpan", "Tremolo Pan", 100)
add("svib", "Solo Vibrato", 0)
col("ZONE")
choice("szone", "Solo Zone", ZONES, 0)
whole("ssplit", "Solo Split", 60, 24, 96)
choice("smode", "Solo Keys", SMODES, 0)
add("sens", "Solo Ensemble", 30)

page("ROOM")
col("PHASER")
add("pmix", "Phaser", 0)
add("prate", "Phaser Rate", 0.25, 0.02, 8, "Hz", "log", dec=2)
add("pfb", "Phaser Feedback", 45)
add("pcol", "Phaser Colour", 45)
col("ECHO")
add("dmix", "Echo", 0)
choice("dtime", "Echo Time", DIVS, 3)
add("dfb", "Echo Repeat", 40, 0, 95)
add("dtone", "Echo Tone", 50)
col("REVERB")
add("rmix", "Reverb", 20)
add("rsize", "Reverb Size", 60)
add("rdamp", "Reverb Damp", 45)
add("rmod", "Reverb Mod", 30)
col("OLD TAPE")
add("wow", "Tape Wow", 0)
add("worn", "Tape Worn", 0)
add("hiss", "Tape Hiss", 0)
add("drive", "Tape Drive", 0)

page("PLAY")
col("CHORD KEYS")
choice("chord", "Chord", CHORDS, 0)                  # one key plays a whole chord
choice("ckey", "Chord Key", CKEYS, 0)                # for the two choices that stay in a key
choice("voicing", "Chord Voicing", VOICINGS, 0)
add("strum", "Chord Strum", 0, 0, 400, "ms")
col("VIBRATO")
add("vib", "Vibrato", 0)
add("vrate", "Vibrato Rate", 5.6, 0.1, 12, "Hz", "log", dec=2)
add("vdelay", "Vibrato Delay", 400, 0, 5000, "ms")
add("wheelvib", "Wheel Vibrato", 40)
col("KEYS")
whole("octave", "Octave", 0, -3, 3)
add("tune", "Fine Tune", 0, -100, 100, "ct")
whole("bend", "Bend", 2, 1, 24, "st")
add("press", "Press Swell", 0)
slots = master
add("low", "Low", 0, -12, 12, "dB", dec=1)
add("high", "High", 0, -12, 12, "dB", dec=1)
add("width", "Width", 100, 0, 200)
# on screen MASTER is the last column, with Volume at the bottom
pages["PLAY"] = pages["PLAY"][1:] + [("MASTER", master[1:] + master[:1])]

# Display parameters, appended after the sound. Not on a Q-Link, not automatable, no value text; the engine sets them
# (Velvetz.cpp, show()): how brightly each of the six players on the stage glows, where the ensemble's three delay
# lines are in their turn, the four section meters, the singing voice's eight bars and the microphone's lamp.
GLOWS, TURNS, METERS, BARS = 12, 24, 16, 12          # frames of each kind
page("LIVE")
col("LIVE")
for n, r in enumerate(REGS, 1):
    add("glow%d" % n, "Glow %d" % n, 0, 0, 1, "")
add("turn", "Turn", 0, 0, 1, "")
for n in range(1, 5):
    add("meter%d" % n, "Meter %d" % n, 0, 0, 1, "")
for n in range(1, 9):
    add("bar%d" % n, "Bar %d" % n, 0, 0, 1, "")
add("mic", "Mic Lamp", 0, 0, 1, "")

ID = {p[0]: i for i, p in enumerate(params)}
SOUND = ID["glow1"]      # number of sound parameters (programs set these)
TABS = [("STAGE", 0, 0), ("STRINGS", 1, 0), ("CHOIR", 2, 0), ("VOICE", 2, 1), ("SOLO", 3, 0), ("ROOM", 4, 0), ("PLAY", 5, 0)]


def generate():
    path = root / "plugin.json"
    p = json.loads(path.read_text())
    p.update(version=VERSION, uid=UID, url="https://greasy.wtf/cratez", description=DESCRIPTION)
    path.write_text(json.dumps(p, indent=2) + "\n")
    enum = ", ".join("k" + a[0] for a in params)
    counts = "constexpr int kSound = k%s, GLOWS = %d, TURNS = %d, METERS = %d, BARS = %d;" % (params[SOUND][0], GLOWS, TURNS, METERS, BARS)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace vz {", "enum Param { " + enum + ", Count };", counts,
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,""' % (lo, hi, v)                       # the unit is part of the value's text (unitOf), so no host shows it twice
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/vz_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}",
        "constexpr const char* unitOf[] = {" + ",".join('"%s"' % p[5] for p in params) + "};", "}"]) + "\n")
    print("panel: %d parameters (%d sound + %d display), %d pages" % (len(params), SOUND, len(params) - SOUND, len(TABS)))


if __name__ == "__main__":
    generate()
