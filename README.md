# GreasyCratez Velvetz 0.2.0

![Velvetz](docs/screenshots/velvetz.png)

Standalone instrument • own skin • standard MIDI • 80 programs • 22 December 2026

A string machine for Akai MPC standalones. It takes what was best about three kinds of instrument and puts it behind
one curtain:

- the **1970s string ensemble**: simple waves, fixed body filters and three wobbling delay lines that turn them into a room
  full of players;
- the **strings-and-voices keyboards** that followed: men, women, and a vocoder that lets your voice sing the chords;
- the **modern string synth**: one Register knob that glides from violin to viola, cello, brass, organ and choir, with a
  separate solo voice on top.

Then it goes further: a choir that sings words, chord keys that stay in key, a drifting section of players, and an old
tape machine at the end for lo-fi and soul.

## Status (honest)

- **Velvetz 0.2.0 and Velvetz Mic 0.1.0: first public release, tested on an MPC Key 61 (MPC OS 3.11).**
- **Built and tested on the PC and Linux**: engine probe (A4 at 440.0 Hz, both feet in tune, no holes in the register
  sweep, ensemble width and mono sum, keying, chords, vowels 23 dB apart, words, the voice through the real audio path,
  every program finite, under full scale, balanced and silent after release, random stress at 44.1 / 48 / 96 kHz), the
  same probe under memory and undefined-behaviour checks on Linux, SDK validator 0 errors / 0 warnings, host simulator
  PASS, preset report PASS.
- **Velvetz Mic to Velvetz** is tested with the two real Linux libraries in one process: a tone arrives at the right
  level with no click or gap at block sizes 32 to 512, whichever of the two runs first.
- The 80 programs were **levelled by measurement** (about -19 dB RMS for a held chord).
- The speeds and delays of the ensemble are our own choices. No measured figures for any original circuits were used.
- CPU on the PC: about 1 % of one core for four notes of strings, 4 to 5 % with everything on and 16 notes. The MPC is
  several times slower; no hardware figure is claimed. If the meter climbs, lower Choir, Solo or Voice to 0: a section
  at 0 costs nothing.

## Pages

| Key | Page | What is on it |
|---|---|---|
| 1 | **STAGE** | The theatre: each player lights up when it sounds, with a meter for every section and the ensemble's three lines going round. STRINGS: Register, Feet (8' to 4'), Crescendo, Release. MIX: Strings, Choir, Solo, Bass. ENSEMBLE: Mode, Depth, Speed, Tone |
| 2 | **STRINGS** | Bright, Players, Bow Noise, Drift; Animate (moves the Register by itself, free or in time); Keying (Each Key, or Together like the originals), Velocity, Scoop, Stagger; the bass section |
| 3 | **CHOIR** | Men / Women, Vowel (Oo Oh Ah Eh Ee), Feet, Breath; attack, release, Size, Focus; Words, which moves the vowel with every chord or in time |
| 3 again | **VOICE** | Your voice through the strings: Level, Body, S Sounds, Mic Gain; Shift, Smooth, Hold, Mic Thru; bars that show what it hears |
| 4 | **SOLO** | Tone (Bass, E-Piano, Clavi, Synth, Pluto and everything between), its envelope, tremolo, split or layer, Poly / Mono / Top Note |
| 5 | **ROOM** | Phaser, echo in time with the MPC, reverb, and Old Tape: Wow, Worn, Hiss, Drive |
| 6 | **PLAY** | Chord Keys (one key plays a chord, or the right chord in a key), vibrato, octave, bend, pressure swell, Low, High, Width, Volume |

Every page is laid out in vertical columns of four for the Q-Links.

## Playing it

- **Start with Register.** Turn it slowly while holding a chord; stop anywhere between two names.
- **Lo-fi and soul:** try Soul Chord Min 9, Dusty 45, Blunted Cellos or Midnight In A Minor. ROOM, Old Tape does the rest.
- **The old behaviour:** Keying on Together gives all keys one envelope, as the originals had.
- **Words:** Oo Ah changes vowel with every chord you play. Doo Wah with Step 1/2 follows the MPC's tempo.
- **Top Note** (SOLO, Keys) puts the solo voice on the highest key only, so a melody sits over your chords.

## Making it sing: Velvetz Mic

![Velvetz Mic](docs/screenshots/velvetz-mic.png)

The MPC gives an instrument no audio input, so the microphone comes in through a small effect, **Velvetz Mic**.

1. Make an audio track, choose your microphone input and turn its monitoring on.
2. Insert the effect **Velvetz Mic** on that track. Thru Off keeps the dry voice out of the speakers.
3. On the Velvetz track pick a program such as **Sing The Chords**, or open VOICE and raise Level.
4. Hold a chord and sing or speak.

Any track with a vocal sample works too. Use headphones with an open microphone: speakers can feed back.
Velvetz Mic also runs on the MPC Sample as an effect, but it has no use there without Velvetz.

## Not in this version

No MPE, no arpeggiator, no hardware-controller map, no BENT page, no separate desktop layout (the MPC software shows the
touch pages). On Windows the two plugins cannot share audio, so the voice works on the MPC itself only.

## Install

Copy the folders `GreasyCratez - VST - Velvetz` and `GreasyCratez - VST - Velvetz Mic` into a `VST2 Plugins` folder on a
drive of your MPC. The MPC needs MPC OS 3.10.1 or later, and External plugins switched on: Preferences > Enhancements
(Beta) > Enable Enhancements and External Plugin Support. Velvetz is an instrument, so it does not run on the MPC Sample.

## Building

`python tools/build_all.py` from this folder (inside the MPC Plugin SDK at `plugins/Velvetz`) builds and tests both
plugins in about a minute. `tools/check_linux.sh` adds the Linux checks. The panel plates in `tools/chassis/` are baked
art: `python tools/panel_paint.py`, then `python tools/render_all.py` (Blender 5.x); the normal build never runs Blender.

All sound code is our own; no code, tables or samples from anyone else.

## Changes

- **0.2.0** (2026-12-22): first public release, with Velvetz Mic 0.1.0. Since 0.1.0 the strings no longer sound like
  voices: their three fixed resonances sat on the formants of a sung "ah" and are gone. Each register is a bright saw
  through a plain high-pass, low-pass and top lift, Brass opens its filter with the attack, and the ensemble lines keep
  the top end (Tone 60 % = 10 kHz). The 80 programs were rewritten for contrast and levelled again.
- **0.1.0** (2026-12-21): first build. Not released.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. Fonts: Barlow Semi Condensed and Titillium Web (SIL Open Font License, see
`tools/fonts/`).
