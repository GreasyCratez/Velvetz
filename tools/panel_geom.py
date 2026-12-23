"""panel_geom.py - where everything sits on Velvetz's seven pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py (the parameter contract).

The bake's camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen
and a point of the panel's top lands exactly where it is written here. Only things that stand up shift upwards, by
height * sin(TILT) * PPU pixels (a knob's cap: about 9 px).

The instrument: a black panel with ivory print between two honey-brown wooden cheeks. Every Q-Link column is a printed
frame with a red header tab (the colour of the old machines' register tabs); in it up to four cells, each a knob on the
left, its name in print and its live value in a small orchid-lit display. STAGE adds a little theatre on the left: six
players, each under a light that follows how loudly it sounds. VOICE adds a window with the bands of the singing voice.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))    # a circle on the panel is this much flatter on the screen
PANEL_Z = 0.42                    # top of the panel over the chassis
CHEEK = 36                        # each wooden cheek, in screen pixels
KNOB = (0.33, 0.37)               # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.56                        # the cap's radius, in skirt radii
SWEEP = 270.0                     # a knob's travel in degrees, centred on 12 o'clock

HEADER_Y = 32                     # centre line of the header print
COL_TOP, COL_BOT = 64, 620        # a column's printed frame
TAB_H = 26                        # its header tab
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42                        # a read-out's glass


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (470, 250, 8) if page == "STAGE" else (44, 292, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    """Where a cell's parts are: knob centre on the panel, the name's left-middle point, the read-out's glass."""
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 5, y0 + 56 + WIN_H))


# ---- STAGE's left side: the theatre ----------------------------------------------------------------------------------
LAMP_FRAME = (44, COL_TOP, 462, COL_BOT)
LAMP_GLASS = (62, 104, 444, 608)
PLAYER_W, PLAYER_H = 122, 176             # one player's picture (with its light)
# violin, viola, cello in front, horn, organ and choir behind: the centre of each picture, from the glass's corner
PLAYERS = [(68, 292), (191, 300), (314, 290), (68, 128), (191, 122), (314, 128)]
METER_X, METER_Y, METER_PITCH, METER_W, METER_H = 90, 402, 24, 132, 14      # the four sections' loudness
TURN_X, TURN_Y, TURN_W, TURN_H = 240, 398, 126, 92                          # the three delay lines going round

# ---- VOICE's right side: the bands ------------------------------------------------------------------------------------
VOICE_FRAME = (644, COL_TOP, 1236, 372)
VOICE_GLASS = (662, 104, 1218, 356)
BAR_W, BAR_H, BAR_X, BAR_PITCH, BAR_Y = 50, 190, 84, 57, 20                 # eight bars, from the glass's corner
MIC_X, MIC_Y, MIC_W, MIC_H = 12, 34, 60, 150                                # the microphone that lights up
HELP_FRAME = (644, 380, 1236, COL_BOT)


# ---- what is on each page -------------------------------------------------------------------------------------------
SUBTITLE = {
    "STAGE": "string machine",
    "STRINGS": "how the players play",
    "CHOIR": "men and women, and what they sing",
    "VOICE": "your voice sings the chords",
    "SOLO": "eight voices over the strings",
    "ROOM": "phaser, echo, reverb and old tape",
    "PLAY": "chords, vibrato and the keys",
}
# Notes: (column, lines). A column the page does not have becomes a NOTES frame of its own (first line = its title).
NOTES = {
    "CHOIR": [(3, ["THE SINGERS", "In the middle of Men /", "Women the men take the", "low keys and the women", "the high ones.", "",
                   "Words moves the Vowel:", "one step with every chord,", "or in time with the MPC.", "", "Oo Ah: two chords, two",
                   "vowels. Doo Wah on 1/2", "makes a street corner", "of any progression."])],
}
HELP = ["Put the effect Velvetz Mic on the microphone's track, turn",
        "that track's monitoring on, raise Level here and hold a chord.",
        "Body: the strings sing, or a bright plain saw (clearer words).",
        "Hold keeps the sound of this moment for as long as you like.",
        "No microphone? Any track with a vocal sample works too."]
PREFIX = ("Ensemble ", "Animate ", "Bass ", "Choir ", "Words ", "Voice ", "Solo ", "Tremolo ", "Phaser ", "Echo ", "Reverb ", "Tape ", "Chord ", "Vibrato ")
NAMES = {"ens": "MODE", "anim": "DEPTH", "voice": "LEVEL", "vhiss": "S SOUNDS", "trem": "DEPTH", "pmix": "MIX", "dmix": "MIX", "rmix": "MIX",
         "vib": "DEPTH", "wheelvib": "WHEEL", "mw": "MEN/WOMEN", "vellevel": "VELOCITY", "tune": "FINE TUNE", "press": "PRESS SWELL",
         "contra": "CONTRABASS", "stone": "TONE", "smode": "KEYS"}
ICONS = {"ashape": "lshape"}
PAGES = [t[0] for t in panel.TABS]


def short(i):
    """A cell's printed name drops the column's own word: 'Amp Attack' under LOUDNESS reads 'ATTACK'."""
    if panel.params[i][0] in NAMES:
        return NAMES[panel.params[i][0]]
    n = panel.params[i][1]
    for pre in PREFIX:
        if n.startswith(pre) and len(n) > len(pre):
            n = n[len(pre):]
            break
    return n.upper()


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    """Every knob cell of a page: (parameter index, cell rectangle)."""
    return [q for _, _, col in columns(page) for q in col]


def notes(page):
    """(frame rectangle or None, title or None, x, first baseline y, lines) for each block of notes."""
    x0, w, gap = columns_x(page)
    n = len(panel.pages[page])
    out = []
    for c, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, COL_TOP, x + w, COL_BOT), lines[0], x + 16, COL_TOP + 58, lines[1:]))
        else:
            rows = len(panel.pages[page][c][1])
            out.append((None, None, x + 16, ROW0 + PITCH * rows + 22, lines))
    return out
