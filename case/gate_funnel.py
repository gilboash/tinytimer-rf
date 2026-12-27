"""Funnel (horn) for the gate: makes the receivers hear the gate's opening and little else.

The gate case (gate_case.py) slides in from behind as it is, its antenna holes facing the funnel and its
USB-C ports facing out of the back. In front, the funnel is split by three loose cards into four equal
cells, one per 5.8 GHz antenna, so every receiver looks the same way. All inside faces of the
funnel are covered with aluminium foil. Two side stands hold it on the ground, tilted 30-45 degrees up.

    python3 case/gate_funnel.py     # writes case/out/funnel_*.stl and funnel_preview.png

Beam: a mouth of D mm gives about 67 * 51.7 / D degrees at 5.8 GHz (51.7 mm wavelength). Along the flight path
(x) MOUTH_X = 100 is about 35 degrees, up and down (y) CELL = 48 is about 70.

Coordinates, as printed: z = 0 is the mouth, z up is towards the back; x along the flight path, y up when
it stands. GPL-3.0-or-later.
"""
import os

import numpy as np
from manifold3d import CrossSection, Manifold

import gate_case as gc
from gate_case import box, union, write_stl, render

# ----------------------------------------------------------------------------- parameters --
CELLS = 4
CELL = 48.0             # inside height of one cell (y)
MOUTH_X = 100.0         # inside width at the mouth ...
THROAT_X = 40.0         # ... and at the back, where the antennas are
HORN_L = 90.0           # from the mouth to the back plate
WALL = 2.4
PLATE = 2.4             # the back plate

CARD_T = 1.6            # the dividers, slid in from the mouth
CARD_FIT = 0.8          # room for the card and foil on both of its sides
RIB_T = 1.2             # the ribs that hold a card's edges
RIB_H = 2.0

ANT_GAP = 15.0          # antenna to the foil behind it: a quarter wave inside the cell
TABLE_X, TABLE_Y = 34.0, 40.0   # the little table an antenna is stuck on
TABLE_T = 1.2
LEG = 4.0
PEG_D, PEG_L = 2.8, PLATE + 0.6
LEAD_HOLE = 8.0         # antenna lead: its U.FL plug goes through

BOX_FIT = 1.0           # clearance around the gate case (total, per axis)
LEAD_ROOM = 14.0        # between the back plate and the case: leads bend here
STRAP_W, STRAP_T = 22.0, 3.5    # slots for a hook-and-loop strap that holds the case in

TILT_MIN, TILT_MAX = 30.0, 45.0
FIN_W = 14.0            # the fins the stands screw to
PIVOT_Z, LOCK_R = 60.0, 30.0    # pivot screw's z, and the locking screw's distance behind it
SCREW_PILOT, SCREW_CLEAR = 3.5, 4.4     # M4 x 12, cutting its own thread in the fin
STAND_T = 4.0
STAND_H = 114.0         # pivot above the ground
STAND_L = 170.0
FOOT_W = 32.0
PEG_HOLE = 7.0          # tent pegs through the feet

# ------------------------------------------------------------------------------- derived ----
GAP_T = CARD_T + CARD_FIT
IN_Y = CELLS * CELL + (CELLS - 1) * GAP_T
OUT_Y = IN_Y + 2 * WALL
OUT_X = MOUTH_X + 2 * WALL
CASE_X, CASE_Y, CASE_Z = gc.BASE_H + gc.LID, gc.OUT_W, gc.OUT_D
BAY_X, BAY_Y = CASE_X + BOX_FIT, CASE_Y + BOX_FIT
BAY_Z0 = HORN_L + PLATE
TOTAL = BAY_Z0 + LEAD_ROOM + CASE_Z


def slab(sx, sy, z):
    return box(-sx / 2, -sy / 2, z - 0.005, sx, sy, 0.01)


def frustum(x0, x1, sy, z0, z1):
    return Manifold.batch_hull([slab(x0, sy, z0), slab(x1, sy, z1)])


def half_x(z):
    """Inside half width of the funnel at height z."""
    return (MOUTH_X + (THROAT_X - MOUTH_X) * z / HORN_L) / 2


def cell_y(i):
    return -IN_Y / 2 + CELL / 2 + i * (CELL + GAP_T)


def xcyl(x, y, z, d, h):
    """A cylinder along +x starting at x."""
    return Manifold.cylinder(h, d / 2, d / 2, 32).rotate([0, 90, 0]).translate([x, y, z])


def table_legs():
    dx, dy = TABLE_X / 2 - LEG / 2, TABLE_Y / 2 - LEG / 2
    return [(sx * dx, sy * dy) for sx in (-1, 1) for sy in (-1, 1)]


def funnel():
    b = frustum(OUT_X, THROAT_X + 2 * WALL, OUT_Y, 0, HORN_L) + box(-THROAT_X / 2 - WALL, -OUT_Y / 2, HORN_L - 0.01, THROAT_X + 2 * WALL, OUT_Y, PLATE)
    # fins along the middle of both wide sides, flush with the mouth: the stands screw onto them
    b += box(-OUT_X / 2, -FIN_W / 2, 0, OUT_X, FIN_W, BAY_Z0)
    b += box(-OUT_X / 2, -FIN_W / 2, BAY_Z0 - 0.01, OUT_X, FIN_W, 6)
    # the bay for the gate case
    b += box(-BAY_X / 2 - WALL, -BAY_Y / 2 - WALL, BAY_Z0 - 0.01, BAY_X + 2 * WALL, BAY_Y + 2 * WALL, TOTAL - BAY_Z0)
    b -= frustum(MOUTH_X, THROAT_X, IN_Y, 0, HORN_L)
    b -= slab(MOUTH_X, IN_Y, 0)
    b -= box(-BAY_X / 2, -BAY_Y / 2, BAY_Z0, BAY_X, BAY_Y, TOTAL)
    adds, cuts = [], []
    # corner blocks the case's back wall rests on
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * (BAY_X / 2 - 3), sy * (BAY_Y / 2 - 3)
            adds.append(box(x - 3.2, y - 3.2, BAY_Z0 - 0.01, 6.4, 6.4, LEAD_ROOM))
    # ribs on the two flared walls for the cards' edges
    for i in range(CELLS - 1):
        yc = cell_y(i) + CELL / 2 + GAP_T / 2
        for side in (-1, 1):
            for y in (yc - GAP_T / 2 - RIB_T, yc + GAP_T / 2):
                ends = [box(side * half_x(z) - RIB_H - (0 if side > 0 else -RIB_H), y, z, RIB_H, RIB_T, 0.01) for z in (0, HORN_L - 0.01)]
                adds.append(Manifold.batch_hull(ends))
    # the back plate: a lead hole and four peg holes per cell
    for i in range(CELLS):
        cuts.append(Manifold.cylinder(PLATE + 2, LEAD_HOLE / 2, LEAD_HOLE / 2, 32).translate([0, cell_y(i), HORN_L - 1]))
        for lx, ly in table_legs():
            cuts.append(Manifold.cylinder(PLATE + 2, PEG_D / 2 + 0.2, PEG_D / 2 + 0.2, 24).translate([lx, cell_y(i) + ly, HORN_L - 1]))
    # both ends of the bay open: the leads of the outer two cells, and the LoRa lead, whichever way
    # round the case goes in
    cuts.append(box(-BAY_X / 2 + 6.5, -OUT_Y, BAY_Z0, BAY_X - 13, 2 * OUT_Y, LEAD_ROOM + CASE_Z + 1))
    # strap slots through the bay's long sides, close to the back
    for sy in (-1, 1):
        cuts.append(box(-OUT_X, sy * 30 - STRAP_W / 2, TOTAL - 9, 2 * OUT_X, STRAP_W, STRAP_T))
    for side in (-1, 1):
        for z in (PIVOT_Z, PIVOT_Z + LOCK_R):
            cuts.append(xcyl(OUT_X / 2 - 11 if side > 0 else -OUT_X / 2 - 1, 0, z, SCREW_PILOT, 12))
    b = union([b] + adds)
    for c in cuts:
        b -= c
    return b


def card():
    """A divider, flat on the bed; the wide edge is the mouth."""
    m, t, h = MOUTH_X - 0.8, THROAT_X - 0.8, HORN_L - 0.6
    return CrossSection([[(-m / 2, 0), (m / 2, 0), (t / 2, h), (-t / 2, h)]]).extrude(CARD_T)


def table():
    """An antenna's table, upside down: the antenna goes on the face that is on the bed."""
    parts = [box(-TABLE_X / 2, -TABLE_Y / 2, 0, TABLE_X, TABLE_Y, TABLE_T)]
    for lx, ly in table_legs():
        parts.append(box(lx - LEG / 2, ly - LEG / 2, TABLE_T - 0.01, LEG, LEG, ANT_GAP - TABLE_T))
        parts.append(Manifold.cylinder(PEG_L, PEG_D / 2, PEG_D / 2 - 0.2, 24).translate([lx, ly, ANT_GAP - 0.02]))
    # a notch in one side for the lead
    return union(parts) - box(TABLE_X / 2 - 5, -4, -1, 6, 8, TABLE_T + 2)


def stand():
    """One side, lying on its flat inner face. x = towards the mouth, y = up (ground at 0)."""
    disc = lambda x, y, r: Manifold.cylinder(STAND_T, r, r, 64).translate([x, y, 0])
    foot = box(-STAND_L / 2, 0, 0, STAND_L, 8, STAND_T)
    lock = [(-LOCK_R * np.cos(np.radians(a)), STAND_H - LOCK_R * np.sin(np.radians(a))) for a in np.linspace(TILT_MIN - 2, TILT_MAX + 2, 12)]
    head = Manifold.batch_hull([disc(0, STAND_H, 10)] + [disc(x, y, 9) for x, y in (lock[0], lock[-1])])
    s = head + foot
    for sx in (-1, 1):
        s += Manifold.batch_hull([disc(-8 if sx < 0 else 0, STAND_H - 12, 9), box(sx * (STAND_L / 2 - 9) - 9, 0, 0, 18, 8, STAND_T)])
    s += Manifold.batch_hull([disc(-6, STAND_H - 14, 7), box(-10, 0, 0, 16, 8, STAND_T)])
    s += box(-STAND_L / 2, 0, 0, STAND_L, 4, FOOT_W)          # the foot, pointing outwards
    s -= Manifold.cylinder(STAND_T + 2, SCREW_CLEAR / 2, SCREW_CLEAR / 2, 32).translate([0, STAND_H, -1])
    for (x0, y0), (x1, y1) in zip(lock, lock[1:]):
        s -= Manifold.batch_hull([Manifold.cylinder(STAND_T + 2, SCREW_CLEAR / 2, SCREW_CLEAR / 2, 24).translate([x, y, -1]) for x, y in ((x0, y0), (x1, y1))])
    for sx in (-1, 1):
        s -= Manifold.cylinder(6, PEG_HOLE / 2, PEG_HOLE / 2, 32).rotate([-90, 0, 0]).translate([sx * (STAND_L / 2 - 14), -1, FOOT_W / 2 + 4])
    return s


# ------------------------------------------------------------------------------ assembly ----
def placed_case():
    """The gate case in its bay, in the funnel's coordinates: its back wall to the funnel, the gate (one dot) up."""
    m = gc.base() + gc.lid().mirror([0, 1, 0]).translate([0, gc.OUT_D, 0]).mirror([0, 0, 1]).translate([0, 0, CASE_X])
    # case x (gate at the left) -> -y, case y (front to back) -> -z, case z -> x
    m = m.transform(np.array([[0, 0, 1, -CASE_X / 2], [-1, 0, 0, CASE_Y / 2], [0, -1, 0, TOTAL]], dtype=float))
    return m


def placed_parts():
    cards = [card().translate([0, 0, -CARD_T / 2]).rotate([90, 0, 0]).translate([0, cell_y(i) + CELL / 2 + GAP_T / 2, 0.3]) for i in range(CELLS - 1)]
    tables = [table().translate([0, cell_y(i), HORN_L - ANT_GAP]) for i in range(CELLS)]
    return cards, tables


def standing(m, tilt):
    """Funnel coordinates -> on the ground: X along the flight path, Y the way it looks, Z up."""
    a = np.radians(tilt)
    c, s = np.cos(a), np.sin(a)
    return m.transform(np.array([[1, 0, 0, 0], [0, -s, -c, c * PIVOT_Z], [0, c, -s, s * PIVOT_Z + STAND_H]], dtype=float))


def placed_stands():
    st = stand().transform(np.array([[0, 0, 1, OUT_X / 2], [1, 0, 0, 0], [0, 1, 0, 0]], dtype=float))
    return [st, st.mirror([1, 0, 0])]


def check(f):
    """What must hold whatever the parameters are."""
    case = placed_case()
    cards, tables = placed_parts()
    assert len(f.decompose()) == 1, "the funnel is in more than one piece"
    for name, m in [("case", case)] + [("card", c) for c in cards] + [("table", t) for t in tables]:
        v = (f ^ m).volume()
        assert v < 1.0, f"{name} cuts into the funnel: {v:.1f} mm3"
    for tilt in (TILT_MIN, TILT_MAX):
        low = min(standing(m, tilt).bounding_box()[2] for m in (f, case))
        assert low > 3, f"touches the ground at {tilt} degrees: {low:.1f}"
        for s in placed_stands():
            v = (standing(f, tilt) ^ s).volume()
            assert v < 1.0, f"stand cuts into the funnel at {tilt}: {v:.1f} mm3"
        for z, r in ((PIVOT_Z, 0), (PIVOT_Z + LOCK_R, 0)):   # both screws meet their holes
            pin = standing(xcyl(-OUT_X, 0, z, 3.0, 2 * OUT_X), tilt)
            assert sum((pin ^ s).volume() for s in placed_stands()) < 1.0, f"a screw misses the stand at {tilt}"
        print(f"tilt {tilt:.0f}: lowest point {low:.1f} mm above the ground")


def preview(path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    f, case = funnel(), placed_case()
    cards, tables = placed_parts()
    red, grey, green, dark = (0.86, 0.33, 0.28), (0.85, 0.85, 0.82), (0.2, 0.55, 0.35), (0.35, 0.38, 0.45)
    t = 38
    up = lambda m: standing(m, t)
    scene = [(up(f), red), (up(union(cards)), grey), (up(union(tables)), green), (up(case), dark)] + [(s, grey) for s in placed_stands()]
    half = box(0, -300, -10, 300, 600, 400)
    cut = [(up(f) - half, red), (up(union(cards)) - half, grey), (up(union(tables)) - half, green), (up(case) - half, dark)]
    views = [("on the ground, from the gate's side", scene, 12, 215), ("from behind: the case and its USB-C ports", scene, 18, 30),
             ("cut in half, from the side", cut, 0, 90 + 180), ("into the mouth: four cells, one antenna table in each", [(f, red), (union(cards), grey), (union(tables), green)], -80, 90)]
    fig, axs = plt.subplots(2, 2, figsize=(13, 10), dpi=100)
    for ax, (title, items, el, az) in zip(axs.flat, views):
        ax.imshow(render(items, el, az, (640, 480)))
        ax.set_title(title)
        ax.axis("off")
    fig.suptitle(f"gate funnel, {OUT_X:.0f} x {OUT_Y:.0f} x {TOTAL:.0f} mm, shown at {t} degrees (dark = the gate case, printed separately)")
    fig.tight_layout()
    fig.savefig(path)


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    os.makedirs(out, exist_ok=True)
    parts = {"body": funnel(), "card": card(), "antenna_table": table(), "stand": stand(), "stand_mirrored": stand().mirror([1, 0, 0])}
    check(parts["body"])
    for name, m in parts.items():
        write_stl(m, os.path.join(out, f"funnel_{name}.stl"))
        bb = m.bounding_box()
        print(f"{name}: {bb[3] - bb[0]:.1f} x {bb[4] - bb[1]:.1f} x {bb[5] - bb[2]:.1f} mm, {m.volume() / 1000:.0f} cm3")
    holes = [gc.pocket_cx(i) - gc.OUT_W / 2 for i in range(CELLS)]
    far = max(abs(h - cell_y(i)) for i, h in enumerate(holes))
    print(f"antenna leads: about {np.hypot(far, LEAD_ROOM) + PLATE + ANT_GAP:.0f} mm from the case's wall to the antenna, outer cells")
    preview(os.path.join(out, "funnel_preview.png"))
