"""Gate case for the receiver array: the gate (receiver 1, XIAO ESP32-C5 with the Wio-SX1262 LoRa
module under it), up to three more XIAO ESP32-C5 receivers, and a STEMMA QT 5-port hub.

A long, narrow box. The boards stand in one row with their USB-C ports out through the front wall;
the hub sits on a balcony of four pillars right above receivers 2-4, so every hub cable runs a
few centimetres straight up. Behind the boards: SMA bulkheads for the four 5.8 GHz antennas in the
back wall and one for the LoRa antenna at the back of the left wall. Receivers clip under a hook at
their back edge; the gate stands on its legs like them, but its stack is taller, so its USB-C sits higher.

    python3 -m pip install manifold3d numpy matplotlib
    python3 case/gate_case.py            # writes case/out/gate_case_base.stl, _lid.stl, preview.png

Every size is a parameter below. MEASURE YOUR PARTS with calipers before printing: board outline,
the gate stack's height, the receivers' header pins, and the hub.
Coordinates: x across the front (left to right), y from the front wall to the back, z up.
GPL-3.0-or-later.
"""
import os
import struct

import numpy as np
from manifold3d import Manifold

# ----------------------------------------------------------------------------- parameters --
N_BOARDS = 4            # the gate + up to 3 receivers (pockets left to right: R1 gate, R2, R3, R4)
WALL = 2.0
FLOOR = 2.0
LID = 2.0
CORNER_R = 3.0          # outside corner radius

BOARD_W = 17.8          # XIAO ESP32-C5 outline (measured 17.8 x 21; the USB-C socket sticks out ~2 mm more,
BOARD_L = 21.0          # into its opening in the front wall)
PCB_T = 1.0
FIT = 0.5               # clearance around each board (total, per axis)
GAP = 4.0               # between neighbouring board pockets
SIDE_MARGIN = 8.0       # between the outer pockets and the side walls (room for the front screw bosses)

# Board heights. Every board stands on the header pins under it: two rails between the pin rows hold it up
# and the pins hang free. The gate is the XIAO C5 plugged into the Wio-SX1262, whose legs go down like a
# receiver's, so it stands on the same kind of rails but its stack is taller and its USB-C higher.
RX_PINS = 8.5           # receiver: header pins (plastic + pins) under its PCB (measured 13 overall); 0 if
                        # you have none or cut them off (the receivers only use 4 soldered wires)
RX_TOP = 4.5            # receiver: PCB underside to the top of its tallest part (shield can, USB-C)
GATE_PINS = RX_PINS - 3.0   # gate: floor to the module's PCB is this + 0.3. The module's legs stand 3 mm lower than the
                        # receivers' (its USB-C sat 3 mm too high with the full receiver height; tuned on a print)
GATE_STACK_H = 12.5     # gate: the module's PCB underside up to the top of the C5 (USB-C / shield). The whole gate
                        # measures 21 from the leg tips to the top (23 long with the USB-C socket).
HOOK = 0.8              # how far a clip reaches over the back edge of a PCB
GATE_POST_BACK = 0.7    # the gate's back post sits this much further back (its stack is a bit longer)
POST_T = 2.2            # thickness of the springy back posts (front to back)
POST_W = 5.0            # and their width
FIN_T = 1.8             # the two locating fins at the front of each pocket: thickness
FIN_L = 4.0             # and length (front to back)

# USB-C: the opening fits the plug's moulded body, centred on the receptacle.
USB_CENTER_ABOVE_PCB = PCB_T + 1.6
RAIL_H = RX_PINS + 0.3                       # receiver: floor to the underside of its PCB (pins clear the floor)
GATE_RAIL_H = GATE_PINS + 0.3                # gate: floor to the underside of the module's PCB
GATE_TOP = GATE_RAIL_H + GATE_STACK_H        # gate: floor to the top of its stack
GATE_USB_ABOVE = GATE_STACK_H - 1.6          # gate: module PCB underside to the middle of the C5's USB-C
USB_OPEN_W = 12.0
USB_OPEN_H = 7.0
USB_OPEN_R = 2.0

# STEMMA QT 5-port hub (Adafruit 5625) on a balcony above receivers 2-4: four pillars standing in the
# gaps beside receiver 3, with pegs into the hub's corner mounting holes; posts on the lid hold it down.
HUB_W = 25.6            # measured ~25.5 x 18
HUB_D = 17.8
HUB_T = 1.6
HUB_HOLE_INSET = 2.5    # mounting hole centres from the board edges
HUB_HOLE_D = 2.5
HUB_PLUGS = 5.0         # plug height above the hub's PCB (cables leave sideways)
RX_CLEAR = 8.0          # between the receivers' tops and the hub's underside (room to plug stiff cables in
                        # with the receivers in place)

# Antenna outputs: SMA bulkhead holes. The flat stops a D-type bulkhead from turning; SMA_FLAT = 0
# gives a round hole (a U.FL plug also passes through).
SMA_HOLE_D = 6.5
SMA_FLAT = 0.0          # width across the flat; 0 = round (the measured SMA thread is 6.35, no flat)
SMA_RING_R = 6.5        # raised seat for the nut, inside
SMA_RING_T = 1.0
SMA_ZONE = 15.0         # between the back of the boards and the back wall: bulkhead bodies, pigtails
SMA_Z = 10.0            # hole centre above the floor
HEADROOM = 2.0          # above the gate stack, under the lid

SCREW_PILOT = 1.8       # M2 self-tapping screws into the bosses
SCREW_CLEAR = 2.4
BOSS_R = 3.0
LIP = 1.6               # the lid's locating lip
LIP_FIT = 0.25

# ------------------------------------------------------------------------------- derived ----
POCKET_W = BOARD_W + FIT
POCKET_L = BOARD_L + FIT
INNER_W = 2 * SIDE_MARGIN + N_BOARDS * POCKET_W + (N_BOARDS - 1) * GAP
INNER_D = POCKET_L + SMA_ZONE
HUB_Z = RAIL_H + RX_TOP + RX_CLEAR        # floor to the hub's underside
INNER_H = max(GATE_TOP + HEADROOM, HUB_Z + HUB_T + HUB_PLUGS + 1.0)
OUT_W, OUT_D = INNER_W + 2 * WALL, INNER_D + 2 * WALL
BASE_H = FLOOR + INNER_H


def box(x, y, z, sx, sy, sz):
    return Manifold.cube([sx, sy, sz]).translate([x, y, z])


def cyl(x, y, z, r, h, seg=48):
    return Manifold.cylinder(h, r, r, seg).translate([x, y, z])


def rounded_box(x, y, z, sx, sy, sz, r):
    r = min(r, sx / 2, sy / 2)
    pts = [(x + r, y + r), (x + sx - r, y + r), (x + r, y + sy - r), (x + sx - r, y + sy - r)]
    return Manifold.batch_hull([cyl(px, py, z, r, sz) for px, py in pts])


def union(parts):
    out = parts[0]
    for p in parts[1:]:
        out = out + p
    return out


def pocket_x(i):
    """Left edge of board pocket i (inside the walls, in outer coordinates)."""
    return WALL + SIDE_MARGIN + i * (POCKET_W + GAP)


def pocket_cx(i):
    return pocket_x(i) + POCKET_W / 2


def boss_xy():
    """Two at the front corners, two at the back between the SMA connectors."""
    o = WALL + BOSS_R
    yb = OUT_D - o
    back = [(pocket_cx(0) + pocket_cx(1)) / 2, (pocket_cx(N_BOARDS - 2) + pocket_cx(N_BOARDS - 1)) / 2]
    return [(o, o), (OUT_W - o, o)] + [(x, yb) for x in back]


def hub_rect():
    """The hub's outline (x, y, w, d): over receivers 2..N, centred on them, front edge in line with the boards."""
    cx = (pocket_cx(1) + pocket_cx(N_BOARDS - 1)) / 2
    cy = WALL + POCKET_L / 2
    return cx - HUB_W / 2, cy - HUB_D / 2, HUB_W, HUB_D


def hub_holes():
    hx, hy, w, d = hub_rect()
    return [(hx + px, hy + py) for px in (HUB_HOLE_INSET, w - HUB_HOLE_INSET) for py in (HUB_HOLE_INSET, d - HUB_HOLE_INSET)]


def gap_cx(x):
    """Centre of the gap between board pockets nearest to x."""
    gaps = [pocket_x(i) + POCKET_W + GAP / 2 for i in range(N_BOARDS - 1)]
    return min(gaps, key=lambda g: abs(g - x))


def lora_sma_y():
    return WALL + POCKET_L + SMA_ZONE / 2


# ---------------------------------------------------------------------------------- base ----
def base():
    shell = rounded_box(0, 0, 0, OUT_W, OUT_D, BASE_H, CORNER_R)
    cavity = rounded_box(WALL, WALL, FLOOR, INNER_W, INNER_D, BASE_H, max(CORNER_R - WALL, 0.5))
    b = shell - cavity
    adds, cuts = [], []
    y0 = WALL  # boards start against the front wall
    for i in range(N_BOARDS):
        x0 = pocket_x(i)
        rail = GATE_RAIL_H if i == 0 else RAIL_H
        # two rails under the middle of the board, clear of the castellated edge pins
        for rx in (x0 + 3.5, x0 + POCKET_W - 3.5 - 1.6):
            adds.append(box(rx, y0, FLOOR, 1.6, POCKET_L, rail))
        # two fins locating it at the front
        for fx in (x0 - FIN_T, x0 + POCKET_W):
            adds.append(box(fx, y0, FLOOR, FIN_T, FIN_L, rail + PCB_T + 1.5))
        # behind the board's centre: a springy post whose hook goes over the PCB's back edge (the gate's
        # is the LoRa module's PCB, a bit longer)
        post_h = rail + PCB_T + 2.2
        px, py = pocket_cx(i) - POST_W / 2, y0 + POCKET_L + (GATE_POST_BACK if i == 0 else 0)
        adds.append(box(px, py, FLOOR, POST_W, POST_T, post_h))
        hook = Manifold.batch_hull([box(px, py - HOOK, FLOOR + rail + PCB_T + 0.15, POST_W, HOOK + 0.01, 0.01),
                                    box(px, py - 0.01, FLOOR + rail + PCB_T + 0.15, POST_W, 0.02, POST_T)])
        adds.append(hook)
        # USB-C opening through the front wall, centred on the receptacle
        zc = FLOOR + rail + (GATE_USB_ABOVE if i == 0 else USB_CENTER_ABOVE_PCB)
        cuts.append(usb_cut(pocket_cx(i), zc))
        # receiver number as raised dots above the opening (1 dot = receiver 1, the gate)
        for k in range(i + 1):
            dx = (k - i / 2) * 2.6
            dz = zc + USB_OPEN_H / 2 + 2.6
            if dz + 1.5 > BASE_H:   # the gate's opening is high: the dots go below it
                dz = zc - USB_OPEN_H / 2 - 2.6
            adds.append(Manifold.sphere(0.9, 24).translate([pocket_cx(i) + dx, 0, dz]))
    # the hub's balcony: a pillar in the gap next to each mounting hole, a peg up into the hole
    for hx, hy in hub_holes():
        gx = gap_cx(hx)
        adds.append(box(gx - (GAP - 0.6) / 2, hy - 2.5, FLOOR, GAP - 0.6, 5.0, HUB_Z))
        adds.append(Manifold.batch_hull([box(gx - (GAP - 0.6) / 2, hy - 2.5, FLOOR + HUB_Z - 0.01, GAP - 0.6, 5.0, 0.01),
                                         cyl(hx, hy, FLOOR + HUB_Z - 0.01, 2.2, 0.01)]))
        adds.append(cyl(hx, hy, FLOOR + HUB_Z, HUB_HOLE_D / 2 - 0.25, HUB_T + 0.6, 24))
    # screw bosses (stop LIP below the rim, where the lid's lip ends)
    for bx, by in boss_xy():
        adds.append(cyl(bx, by, FLOOR, BOSS_R, INNER_H - LIP - 0.2))
        cuts.append(cyl(bx, by, FLOOR + 2, SCREW_PILOT / 2, INNER_H))
    # antenna outputs: one behind each board in the back wall, LoRa at the back of the left wall
    zc = FLOOR + SMA_Z
    for i in range(N_BOARDS):
        adds.append(Manifold.cylinder(SMA_RING_T, SMA_RING_R, SMA_RING_R, 48).rotate([-90, 0, 0]).translate([pocket_cx(i), OUT_D - WALL - SMA_RING_T, zc]))
        cuts.append(sma_cut().rotate([-90, 0, 0]).translate([pocket_cx(i), OUT_D - WALL - SMA_RING_T - 1, zc]))
    adds.append(Manifold.cylinder(SMA_RING_T, SMA_RING_R, SMA_RING_R, 48).rotate([0, 90, 0]).translate([WALL, lora_sma_y(), zc]))
    cuts.append(sma_cut().rotate([0, -90, 0]).translate([WALL + SMA_RING_T + 1, lora_sma_y(), zc]))
    b = union([b] + adds)
    for c in cuts:
        b = b - c
    return b


def sma_cut():
    """A hole along +z from z=0, long enough for the wall and the ring, with the D flat."""
    h = WALL + SMA_RING_T + 2
    hole = Manifold.cylinder(h, SMA_HOLE_D / 2, SMA_HOLE_D / 2, 48)
    if SMA_FLAT:
        hole = hole ^ box(-SMA_HOLE_D, -SMA_FLAT / 2, -1, 2 * SMA_HOLE_D, SMA_FLAT, h + 2)
    return hole


def usb_cut(xc, zc):
    """A rounded rectangle prism through the front wall (y from -1 to WALL + 1)."""
    w, h, r = USB_OPEN_W, USB_OPEN_H, USB_OPEN_R
    pts = [(xc - w / 2 + r, zc - h / 2 + r), (xc + w / 2 - r, zc - h / 2 + r),
           (xc - w / 2 + r, zc + h / 2 - r), (xc + w / 2 - r, zc + h / 2 - r)]
    rods = [Manifold.cylinder(WALL + 2, r, r, 32).rotate([-90, 0, 0]).translate([px, -1, pz]) for px, pz in pts]
    return Manifold.batch_hull(rods)


# ----------------------------------------------------------------------------------- lid ----
def lid():
    """Printed upside down: the plate on the bed, the lip, the gate's rib and the hub's hold-down posts up.
    Built in the base's x/y and then mirrored front to back, so that turning it over onto the box
    (a half turn about the x axis) puts every feature over the right spot."""
    plate = rounded_box(0, 0, 0, OUT_W, OUT_D, LID, CORNER_R)
    lw, ld = INNER_W - 2 * LIP_FIT, INNER_D - 2 * LIP_FIT
    lip = rounded_box(WALL + LIP_FIT, WALL + LIP_FIT, LID, lw, ld, LIP, max(CORNER_R - WALL, 0.5)) \
        - rounded_box(WALL + LIP_FIT + 1.2, WALL + LIP_FIT + 1.2, LID - 0.1, lw - 2.4, ld - 2.4, LIP + 1, 0.5)
    l = plate + lip
    adds, cuts = [], []
    for bx, by in boss_xy():
        cuts.append(cyl(bx, by, -1, SCREW_CLEAR / 2, LID + 2))
        cuts.append(Manifold.cylinder(1.2, 2.3, SCREW_CLEAR / 2, 32).translate([bx, by, -0.01]))  # countersink
        cuts.append(cyl(bx, by, LID - 0.1, BOSS_R + 0.6, LIP + 1))  # the lip steps around the bosses
    # the gate: a rib pressing its stack down
    adds.append(box(pocket_cx(0) - 5, WALL + POCKET_L * 0.55, LID, 10, 1.4, INNER_H - GATE_TOP))
    # the hub: a tube over each peg presses its corner onto the balcony
    for hx, hy in hub_holes():
        h = INNER_H - HUB_Z - HUB_T - 0.2
        adds.append(cyl(hx, hy, LID, 2.2, h, 32) - cyl(hx, hy, LID + h - 1.2, HUB_HOLE_D / 2, 2, 24))
    # vent slots over the gate and over the SMA zone
    for k in range(3):
        cuts.append(box(pocket_x(0) + 3, WALL + 5 + k * 4.5, -1, POCKET_W - 6, 1.8, LID + 2))
    for i in range(N_BOARDS):
        cuts.append(box(pocket_cx(i) - 6, WALL + POCKET_L + 4, -1, 12, 1.8, LID + 2))
    l = union([l] + adds)
    for c in cuts:
        l = l - c
    return l.mirror([0, 1, 0]).translate([0, OUT_D, 0])


def ghosts():
    """Stand-ins for the boards, the hub and the SMA connectors, for the preview only."""
    parts = []
    for i in range(N_BOARDS):
        x0 = pocket_x(i) + FIT / 2
        z0 = FLOOR + (GATE_RAIL_H if i == 0 else RAIL_H)
        parts.append(box(x0, WALL + FIT / 2, z0, BOARD_W, BOARD_L, PCB_T))
        if i == 0:   # the C5 plugged into the module: a block of sockets between them
            parts.append(box(x0 + 0.6, WALL + 1, z0 + PCB_T, 2.5, BOARD_L - 2, GATE_STACK_H - 2 * PCB_T - 2.6 + 1.6))
            parts.append(box(x0 + BOARD_W - 3.1, WALL + 1, z0 + PCB_T, 2.5, BOARD_L - 2, GATE_STACK_H - 2 * PCB_T - 2.6 + 1.6))
            ztop = z0 + GATE_STACK_H
            parts.append(box(x0, WALL + FIT / 2, ztop - 4.2 - PCB_T + 1.0, BOARD_W, BOARD_L, PCB_T))
            parts.append(box(x0 + BOARD_W / 2 - 4.5, WALL - 0.8, ztop - 3.2, 9, 7.5, 3.2))
        else:
            parts.append(box(x0 + 2, WALL + 3, z0 + PCB_T, BOARD_W - 4, BOARD_L - 6, 2.6))
            parts.append(box(x0 + BOARD_W / 2 - 4.5, WALL - 0.8, z0 + PCB_T, 9, 7.5, 3.2))
        pins = GATE_PINS if i == 0 else RX_PINS
        if pins:   # the two rows of header pins under a board
            for px in (x0 + 0.6, x0 + BOARD_W - 3.1):
                parts.append(box(px, WALL + 1, z0 - pins, 2.5, BOARD_L - 2, pins))
    # the hub on its balcony, plugs up
    hx, hy, w, d = hub_rect()
    z = FLOOR + HUB_Z
    parts.append(box(hx, hy, z, w, d, HUB_T))
    for k in range(5):
        parts.append(box(hx + 3 + k * (w - 10) / 4, hy + d / 2 - 2, z + HUB_T, 4, 4, HUB_PLUGS))
    zc = FLOOR + SMA_Z
    for i in range(N_BOARDS):
        parts.append(Manifold.cylinder(9, 3.1, 3.1, 24).rotate([-90, 0, 0]).translate([pocket_cx(i), OUT_D - 1, zc]))
    parts.append(Manifold.cylinder(9, 3.1, 3.1, 24).rotate([0, -90, 0]).translate([1, lora_sma_y(), zc]))
    return union(parts)


# ------------------------------------------------------------------------------- output -----
def write_stl(m, path):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    t = np.asarray(mesh.tri_verts)
    with open(path, "wb") as f:
        f.write(b"tinytimer gate case".ljust(80, b" "))
        f.write(struct.pack("<I", len(t)))
        for a, b_, c in t:
            p0, p1, p2 = v[a], v[b_], v[c]
            n = np.cross(p1 - p0, p2 - p0)
            ln = np.linalg.norm(n)
            n = n / ln if ln else n
            f.write(struct.pack("<12fH", *n, *p0, *p1, *p2, 0))


def render(items, elev, azim, size=(640, 420)):
    """A small z-buffer renderer: items = [(manifold, rgb)]. Returns an RGB image array."""
    W, H = size
    a, e = np.radians(azim), np.radians(elev)
    rz = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]])
    rx = np.array([[1, 0, 0], [0, np.cos(e), -np.sin(e)], [0, np.sin(e), np.cos(e)]])
    R = rx @ rz
    meshes = []
    for m, rgb in items:
        mesh = m.to_mesh()
        v = np.asarray(mesh.vert_properties)[:, :3] @ R.T
        meshes.append((v, np.asarray(mesh.tri_verts), np.array(rgb)))
    allv = np.concatenate([v for v, _, _ in meshes])
    lo, hi = allv.min(0), allv.max(0)
    scale = 0.92 * min(W / (hi[0] - lo[0]), H / (hi[2] - lo[2]))
    img = np.ones((H, W, 3))
    zb = np.full((H, W), np.inf)
    light = np.array([0.4, -0.6, 0.7]); light /= np.linalg.norm(light)
    for v, t, rgb in meshes:
        px = (v[:, 0] - (lo[0] + hi[0]) / 2) * scale + W / 2
        py = H / 2 - (v[:, 2] - (lo[2] + hi[2]) / 2) * scale
        depth = v[:, 1]
        for tri in t:
            p0, p1, p2 = v[tri]
            n = np.cross(p1 - p0, p2 - p0)
            ln = np.linalg.norm(n)
            if ln == 0:
                continue
            n /= ln
            if n[1] > 0:  # facing away (camera looks along +y)
                continue
            shade = 0.35 + 0.65 * abs(n @ light)
            xs, ys, ds = px[tri], py[tri], depth[tri]
            x0, x1 = max(int(xs.min()), 0), min(int(xs.max()) + 1, W - 1)
            y0, y1 = max(int(ys.min()), 0), min(int(ys.max()) + 1, H - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(d) < 1e-9:
                continue
            w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
            w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
            w2 = 1 - w0 - w1
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            if not inside.any():
                continue
            z = w0 * ds[0] + w1 * ds[1] + w2 * ds[2]
            sub = zb[y0:y1 + 1, x0:x1 + 1]
            upd = inside & (z < sub)
            sub[upd] = z[upd]
            img[y0:y1 + 1, x0:x1 + 1][upd] = rgb * shade
    return img


def preview(path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    b, l, g = base(), lid(), ghosts()
    red, grey, green = (0.86, 0.33, 0.28), (0.82, 0.82, 0.78), (0.2, 0.55, 0.35)
    views = [
        ("lid off: boards, hub on its balcony", [(b, red), (g, green)], 55, -15),
        ("base, empty: rails, clips, SMA seats", [(b, red)], 62, -15),
        ("back: four SMA (5.8 GHz), left side: LoRa SMA", [(b, red), (g, green)], 18, 205),
        ("lid, underside up (print this way): hub posts", [(l, grey)], 50, -25),
    ]
    fig, axs = plt.subplots(2, 2, figsize=(13, 8.5), dpi=100)
    for ax, (title, items, el, az) in zip(axs.flat, views):
        ax.imshow(render(items, el, az))
        ax.set_title(title)
        ax.axis("off")
    fig.suptitle(f"tinytimer gate case: {OUT_W:.0f} x {OUT_D:.0f} x {BASE_H + LID:.0f} mm  (green = boards and hub, not printed)")
    fig.tight_layout()
    fig.savefig(path)


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    os.makedirs(out, exist_ok=True)
    b, l = base(), lid()
    write_stl(b, os.path.join(out, "gate_case_base.stl"))
    write_stl(l, os.path.join(out, "gate_case_lid.stl"))
    preview(os.path.join(out, "preview.png"))
    print(f"outside {OUT_W:.1f} x {OUT_D:.1f} x {BASE_H + LID:.1f} mm (base {BASE_H:.1f} + lid {LID})")
    print(f"base volume {b.volume() / 1000:.1f} cm3, lid {l.volume() / 1000:.1f} cm3; written to {out}")
