"""Velvetz factory programs: the source of truth. Writes src/vz_bank.h.

    python tools/bank.py            write the header (uses tools/bank_levels.json when it is there)
    python tools/bank.py --level    read build/levels.txt (written by the probe) and store a Volume for every program
                                    so they all play at about the same loudness, then write the header

A program is a name plus the parameters that differ from the defaults (ids from tools/panel.py; a choice may be given
by its name). Names are moods and plain words, never brands or artists.
"""
import json, sys, pathlib
import panel

root = pathlib.Path(__file__).resolve().parents[1]
TARGET_DB = -19.0       # RMS of the probe's four-note chord (or its one bass note) over three seconds
PEAK_MAX = 0.62         # ... but never a peak above this


def prog(name, **kw):
    v = {}
    for k, x in kw.items():
        assert k in panel.ID, (name, k)
        p = panel.params[panel.ID[k]]
        if isinstance(x, str):
            assert p[6] == "choice" and x in p[7], (name, k, x)
            x = p[7].index(x)
        v[k] = x
    return name, v


P = prog
WARM = dict(rmix=26, rsize=62, rdamp=50)
HALL = dict(rmix=40, rsize=82, rdamp=38)
DRY = dict(rmix=0)
TAPE = dict(wow=38, worn=42, hiss=22, drive=22)
DUST = dict(wow=55, worn=62, hiss=40, drive=32)
PHASE = dict(pmix=70, prate=0.18, pfb=50, pcol=45)
SLOW = dict(atk=900, rel=1800)
SOFTKEY = dict(solo=78, stone=25, satk=2, sdec=2200, ssus=12, srel=500, sbright=42, sclick=10)


def V(x):
    """The Register position of a named sound (violin 0 ... choir 100)."""
    return {"violin": 0, "viola": 20, "cello": 40, "brass": 60, "organ": 80, "choir": 100}[x]


PROGRAMS = [
    # Every program must differ from its neighbours in something you hear at once: where the Register stands, the feet,
    # the octave, how it starts and ends, which ensemble, which other section plays. tools/tone_check.py measures it.
    # ---- 1-16: the string machines ----
    P("Velvet Ensemble", reg=5, feet=10, atk=110, rel=900, bass=40, **WARM),
    P("Violins 4'", reg=0, feet=100, bright=20, atk=60, rel=600, rmix=22, rsize=55),
    P("Viola 8'", reg=20, feet=-100, bright=-15, atk=130, rel=800, **WARM),
    P("Cello Section", reg=40, feet=-100, octave=-1, atk=170, rel=900, players=30, bow=18, stagger=20, bass=45, **WARM),
    P("All Tabs Down", reg=12, feet=0, atk=25, rel=420, keying="Together", bass=60, rmix=12),
    P("Brass Swell", reg=60, feet=-100, atk=260, rel=320, keying="Together", rmix=18),
    P("Brass Stabs", reg=60, feet=-30, atk=22, rel=170, ens="Chorus", ensdepth=40, bright=15, rmix=16, dmix=10),
    P("Disco Strings", reg=0, feet=60, octave=1, atk=14, rel=300, bright=25, scoop=20, players=25, rmix=20, dmix=8),
    P("Slow Curtain", reg=24, feet=-40, atk=2400, rel=4000, players=35, bright=-10, **HALL),
    P("Space Violins", reg=2, feet=30, atk=900, rel=4200, pmix=85, prate=0.11, pfb=62, pcol=50, **HALL),
    P("Two Lines Wide", reg=14, ens="Duo", ensdepth=85, feet=-30, atk=300, rel=1200, width=140, **WARM),
    P("Dry Tabs", reg=8, ens="Off", feet=0, atk=4, rel=60, drift=0, **DRY),
    P("Full Orchestra", reg=16, feet=-10, atk=380, rel=1600, players=70, stagger=45, bow=22, bass=65, solo=40, stone=75, satk=300, ssus=80, sbright=35, sens=100, **HALL),
    P("Glass Octaves", reg=0, feet=100, octave=1, bright=45, atk=500, rel=2600, ensrate=210, ensdepth=40, **HALL),
    P("Dark Bed", reg=40, feet=-100, bright=-55, atk=1500, rel=3200, ensdepth=85, ensrate=60, bass=50, rmix=34, rsize=75),
    P("Chamber Four", reg=14, feet=-60, players=15, bow=40, vib=30, vrate=5.4, vdelay=350, ens="Chorus", ensdepth=30, atk=70, rel=380, rmix=32, rsize=45),

    # ---- 17-30: soul and lo-fi ----
    P("Soul Chord Min 9", reg=10, feet=-20, atk=120, rel=900, chord="Min 9", voicing="Open", strum=45, bass=60, bsplit=96, **TAPE, rmix=20),
    P("Soul Chord Maj 9", reg=26, feet=-70, atk=200, rel=1200, bright=-20, chord="Maj 9", voicing="Open", strum=70, bass=55, bsplit=96, **TAPE, rmix=24),
    P("Sample Me", reg=4, feet=40, atk=50, rel=600, players=30, bass=50, **DUST, rmix=16),
    P("Dusty 45", reg=22, feet=-25, atk=30, rel=380, bright=-25, **DUST, rmix=10, low=3, width=40),
    P("Rainy Window", reg=36, feet=-80, atk=800, rel=2600, bright=-45, **TAPE, **HALL),
    P("Quiet Storm", reg=8, feet=20, atk=500, rel=1800, strings=60, **SOFTKEY, pmix=55, prate=0.15, pfb=40, pcol=40, bass=45, **WARM),
    P("Keys And Strings", reg=4, feet=30, strings=55, atk=700, rel=1500, **SOFTKEY, trem=40, bass=0, **WARM),
    P("Blunted Cellos", reg=42, feet=-100, octave=-1, atk=80, rel=600, bright=-35, bass=65, wow=48, worn=55, drive=45, hiss=25, rmix=12),
    P("Philly Sweep", reg=0, feet=70, atk=20, rel=700, scoop=45, players=40, bright=30, stagger=12, **WARM),
    P("Attic Strings", reg=12, feet=20, atk=220, rel=900, wow=75, worn=80, hiss=55, drive=25, rmix=18, width=50),
    P("Slow Jam In C", reg=20, feet=-50, atk=300, rel=1300, chord="Key 9th", ckey="C maj", voicing="Drop 2", strum=70, **SOFTKEY, bass=55, bsplit=96, **WARM),
    P("Midnight In A Minor", reg=34, feet=-70, atk=500, rel=1800, bright=-25, chord="Key 7th", ckey="A min", voicing="Wide", strum=90, bass=60, bsplit=96, **TAPE, **HALL),
    P("Stab And Dust", reg=58, feet=-20, atk=3, rel=130, bright=25, chord="Min 11", drive=50, worn=45, wow=25, rmix=14, dmix=14),
    P("Warped Matinee", reg=6, feet=10, atk=150, rel=1200, wow=95, worn=35, anim=20, arate=0.12, **WARM),

    # ---- 31-42: the solo section ----
    P("Suitcase Ballad", strings=0, **SOFTKEY, trem=55, trate=4.2, **WARM),
    P("Top Line Lead", reg=20, feet=-60, bright=-15, strings=62, atk=350, rel=1100, solo=75, stone=78, smode="Top Note", satk=25, ssus=80, sdec=900, srel=350, svib=40, sclick=0, sens=45, dmix=18, **WARM),
    P("Pluto Whistle", reg=30, feet=-100, bright=-30, atk=1000, rel=2500, strings=55, solo=72, stone=100, smode="Mono", satk=70, ssus=95, srel=700, sclick=0, svib=20, sens=30, dmix=26, **HALL),
    P("Clavi And Strings", reg=2, feet=60, strings=58, atk=250, rel=700, solo=80, stone=50, sbright=65, sdec=650, ssus=0, srel=90, sclick=35, bass=0, rmix=14),
    P("Bass And Strings", reg=6, feet=30, atk=250, rel=900, solo=88, stone=0, szone="Low", ssplit=55, smode="Mono", sbright=45, sdec=900, ssus=45, srel=160, sens=0, sclick=20, **WARM),
    P("Lovers Interlude", reg=0, feet=60, atk=280, rel=1500, strings=62, solo=65, stone=96, smode="Top Note", satk=60, ssus=90, sdec=1500, srel=600, sclick=0, sens=60, **TAPE, **HALL),
    P("Bell Curtain", reg=4, feet=40, atk=1400, rel=3500, strings=60, solo=75, stone=30, sbright=85, sdec=2600, ssus=0, srel=1500, soct=1, sclick=5, dmix=22, dtime="1/4 D", **HALL),
    P("Synth Brass Stack", reg=60, feet=-60, atk=45, rel=450, players=35, bright=15, solo=65, stone=75, satk=40, ssus=70, sbright=55, sens=70, **WARM),
    P("Harpsi Quartet", reg=14, feet=0, atk=120, rel=500, strings=62, solo=78, stone=55, soct=1, sbright=80, sdec=900, ssus=0, srel=250, sclick=45, ens="Duo", rmix=26),
    P("Tremolo Keys", strings=40, reg=28, feet=-80, bright=-20, atk=700, rel=1600, solo=82, stone=32, sdec=1900, ssus=20, trem=80, trate=5.5, sens=20, **TAPE, rmix=20),
    P("Basement Room", strings=50, reg=38, feet=-100, bright=-20, atk=180, rel=700, solo=85, stone=4, szone="Low", ssplit=60, smode="Mono", sbright=30, sdec=1400, ssus=50, sens=0, sclick=8, wow=22, worn=30, drive=20, rmix=12),
    P("Synth Lead Alone", strings=0, solo=85, stone=75, smode="Mono", satk=8, ssus=85, sdec=700, srel=220, sbright=70, svib=35, sclick=0, sens=15, dmix=24, dtime="1/8 D", rmix=18),

    # ---- 43-50: brass, organ, bass ----
    P("Velvet Horns", reg=60, feet=-100, atk=90, rel=300, scoop=18, players=28, bright=-15, **WARM),
    P("Reed Organ", reg=80, feet=-30, atk=8, rel=80, ensdepth=35, rmix=22),
    P("Vapor Organ", reg=82, feet=40, atk=60, rel=900, pmix=70, prate=0.18, pfb=50, pcol=45, wow=30, worn=30, **HALL),
    P("Electric Church", reg=80, feet=-20, atk=6, rel=120, bass=70, ens="Chorus", ensdepth=80, ensrate=320, rmix=30, rsize=70),
    P("Pedal Tones", reg=40, feet=-100, strings=35, bass=95, contra=100, cello=70, bsplit=96, brel=500, atk=80, rel=500, rmix=12),
    P("Bowed Contrabass", strings=0, bass=100, contra=100, cello=45, bsplit=96, brel=350, ens="Off", rmix=22, drive=10),
    P("Fanfare", reg=58, feet=20, atk=20, rel=260, bright=40, players=45, chord="Fifths", scoop=10, rmix=28),
    P("Wah Brass", reg=60, feet=-60, atk=420, rel=200, keying="Each Key", bright=20, ens="Duo", ensdepth=40, rmix=16),

    # ---- 51-62: things that move ----
    P("Slow Morph", reg=50, feet=-10, atk=900, rel=3000, anim=90, arate=0.05, ashape="Sine", **HALL),
    P("Register Steps", reg=40, feet=0, atk=30, rel=300, anim=80, animsync="1/8", ashape="Steps", dmix=20, rmix=18),
    P("Pulse Of Six", reg=30, feet=20, atk=10, rel=250, anim=60, animsync="1/4", ashape="Square", players=20, dmix=22, rmix=18),
    P("Aurora Phaser", reg=0, feet=80, atk=1500, rel=4500, players=40, pmix=95, prate=0.07, pfb=75, pcol=60, **HALL),
    P("Chorus Of Two", reg=18, ens="Chorus", feet=-40, atk=300, rel=1400, ensdepth=90, **WARM),
    P("Everything Turns", reg=8, ens="Trio + Ch", feet=10, atk=400, rel=1800, ensdepth=85, players=50, pmix=60, prate=0.3, pfb=45, pcol=55, **WARM),
    P("Seasick Violins", reg=0, feet=30, atk=200, rel=900, ensdepth=100, ensrate=45, wow=60, rmix=24),
    P("Fast Shimmer", reg=0, feet=100, octave=1, atk=300, rel=1500, ensrate=300, ensdepth=30, bright=30, **HALL),
    P("Drift Off", reg=30, feet=-60, atk=2500, rel=8000, bright=-30, drift=100, players=60, stagger=80, rmix=60, rsize=95),
    P("Bow Scrape", reg=36, feet=-60, atk=120, rel=500, bow=100, stagger=30, players=40, bright=20, ens="Chorus", ensdepth=25, rmix=24),
    P("Tension Bridge", reg=0, feet=100, atk=1800, rel=1200, bow=50, vib=70, vrate=7.5, players=60, bright=40, **HALL),
    P("Echo Stabs", reg=10, feet=40, atk=3, rel=110, bright=20, ens="Duo", dmix=45, dtime="1/8 D", dfb=55, dtone=60, rmix=14),

    # ---- 63-74: the choir (the only voices in the bank) ----
    P("Human Voices", strings=0, choir=85, vowel=50, cfeet=-60, catk=180, crel=900, breath=18, **WARM),
    P("Men Low", strings=0, choir=85, mw=-100, cfeet=-100, vowel=30, catk=220, crel=1000, breath=10, **HALL),
    P("Women High", strings=0, choir=85, mw=100, cfeet=20, vowel=40, catk=260, crel=1300, breath=22, **HALL),
    P("Oo Then Ah", strings=0, choir=88, words="Oo Ah", wstep="Chord", wglide=260, catk=120, crel=700, breath=14, **WARM),
    P("Doo Wah Street", strings=0, choir=88, words="Doo Wah", wstep="1/2", wglide=170, catk=20, crel=250, cfocus=65, rmix=22),
    P("Hallelu", strings=30, reg=0, feet=60, choir=88, words="Hallelu", wstep="1/4", wglide=110, catk=30, crel=600, vowel=50, bass=45, **HALL),
    P("Monastery", strings=0, choir=90, mw=-60, cfeet=-100, vowel=12, csize=-2, catk=700, crel=3500, breath=16, rmix=62, rsize=95, rdamp=45),
    P("Glass Angels", strings=30, reg=0, feet=100, atk=900, rel=3000, choir=80, mw=100, cfeet=80, vowel=55, csize=2, breath=35, catk=800, crel=3200, **HALL),
    P("Giants Humming", strings=0, choir=90, mw=-100, cfeet=-100, vowel=0, csize=-6, breath=8, catk=400, crel=1800, bass=50, **HALL),
    P("Strings And Choir", reg=4, feet=30, atk=350, rel=1500, choir=72, vowel=48, catk=500, crel=1700, bass=40, **WARM),
    P("Robot Vowels", strings=0, choir=90, words="Any", wstep="1/8", wglide=30, cfocus=90, cfeet=-100, catk=5, crel=160, drift=0, dmix=22, rmix=16),
    P("Whispered", strings=0, choir=85, breath=100, cfocus=30, vowel=60, catk=350, crel=1600, **HALL),

    # ---- 75-80: your voice (with Velvetz Mic) ----
    P("Sing The Chords", strings=58, reg=6, atk=60, rel=600, voice=88, vbody=70, vhiss=45, **WARM),
    P("Talking Strings", strings=50, reg=0, voice=90, vbody=0, vhiss=55, atk=20, rel=500, rmix=18),
    P("Robot Preacher", strings=46, reg=40, feet=-100, voice=92, vbody=100, vshift=-3, vhiss=35, atk=10, rel=300, chord="Fifths", drive=20, rmix=16),
    P("Choir Of You", strings=0, choir=60, vowel=30, catk=200, voice=88, vbody=50, vspeed=55, vshift=2, **HALL),
    P("Frozen Word", strings=54, reg=20, atk=500, rel=2500, voice=88, vspeed=95, vbody=60, **HALL),
    P("Soul Talker", strings=56, reg=10, atk=40, rel=500, voice=90, vbody=60, chord="Min 9", voicing="Open", bass=55, bsplit=96, wow=20, worn=20, rmix=18),
]
assert len(PROGRAMS) == 80


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        import math
        for line in (root / "build/levels.txt").read_text().splitlines():
            parts = line.split("\t")
            if len(parts) < 4 or parts[0] != "LEVEL":
                continue
            name, rms, peak = parts[1], float(parts[2]), float(parts[3])
            now = levels.get(name, panel.params[0][2])
            step = min(TARGET_DB - rms, 20 * math.log10(PEAK_MAX / max(peak, 1e-6)))
            levels[name] = round(max(-30.0, min(3.0, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "vz_params.h"', "namespace vz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[56]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            _, _, _, lo, hi, _, _, _, _ = panel.params[panel.ID[k]]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 56 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x)
                          for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/vz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
