"""Generates case_base.stl and case_lid.stl. Requires: pip install manifold3d numpy"""
import struct
from pathlib import Path

import numpy as np
from manifold3d import Manifold

# All units mm. Frame: X = length (micro-USB end at -X), Y = width, Z = up.
WALL = 2.0
FLOOR = 2.0
LID_T = 2.0
INNER_H = 14.0
CORNER_R = 3.0

PICO_L, PICO_W, PICO_T = 51.0, 21.0, 1.0
PICO_HOLES = [(2.0, 4.8), (2.0, 16.2), (49.0, 4.8), (49.0, 16.2)]
STANDOFF_H = 3.0
STANDOFF_D = 4.6
SCREW_PILOT_D = 1.7  # M2 self-tapping
USB_EDGE_GAP = 0.3   # micro-USB receptacle overhangs PCB edge and sits inside the wall opening
MICRO_USB_HOLE = (11.5, 7.5)  # fits cable overmold
MICRO_USB_Z = 1.4             # receptacle centre above PCB top

# Measured from the Pico USB edge (X) and pin-1 long edge (Y).
BOOTSEL_X, BOOTSEL_Y = 12.5, 10.5
BOOTSEL_TOP = 1.5     # button top above PCB top
LED_X0, LED_X1 = 1.0, 7.0

BRK_W, BRK_L, BRK_T = 18.0, 20.0, 1.6   # USB-A breakout PCB
BRK_RAISE = 2.5                          # breakout PCB bottom above floor (clears pin tails)
USBA_W, USBA_H = 13.2, 5.8               # socket body
USBA_CLR = 0.6

MARGIN = 0.5
GAP_Y = 3.0
LIP_CLR, LIP_T, LIP_D = 0.2, 1.2, 2.5

TAB_W, TAB_L, TAB_SLOT, TAB_T = 10.0, 14.0, 0.8, 1.2
PLUNGER = (6.0, 7.0)    # wide foot tolerates BOOTSEL position error
PLUNGER_GAP = 0.8
LIGHT_SKIN = 0.6

# Hailege 0.96" SPI OLED. Module frame: u along header edge, v from header edge. Verify with calipers.
OLED_PCB = (27.3, 27.8)
OLED_PCB_T = 1.6
OLED_HOLE_INSET = 2.0       # hole centre from each PCB edge
OLED_HOLE_D = 2.0
OLED_GLASS = (26.7, 19.3)
OLED_GLASS_OFF = (0.0, 0.0)  # glass centre offset from PCB centre (u, v)
OLED_STACK = 2.0            # PCB top to glass front face
OLED_POCKET_D = 1.0         # glass sinks this deep into the lid
OLED_LEDGE = 1.0            # lid overlap around glass edge; window = glass minus this
OLED_CLR = 0.2
OLED_PEG_D = OLED_HOLE_D - 0.2
OLED_PEG_STAKE = 1.0        # peg length past PCB back, for heat-staking
# Right of the BOOTSEL tab, header edge at +Y over the Pico GP10-14 pins.
OLED_X0, OLED_Y0 = 25.6, 15.4

IX = USB_EDGE_GAP + PICO_L + 0.7
IY = MARGIN + BRK_W + GAP_Y + PICO_W + MARGIN
OX, OY = IX + 2 * WALL, IY + 2 * WALL
BASE_H = FLOOR + INNER_H

PX0 = WALL + USB_EDGE_GAP
PY0 = WALL + MARGIN + BRK_W + GAP_Y
PCB_BOT = FLOOR + STANDOFF_H
PCB_TOP = PCB_BOT + PICO_T

BX1 = WALL + IX
BX0 = BX1 - BRK_L
BY0 = WALL + MARGIN
BRK_TOP = FLOOR + BRK_RAISE + BRK_T

SEG = 48


def box(x0, y0, z0, x1, y1, z1):
    return Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))


def cyl(x, y, z0, z1, d):
    return Manifold.cylinder(z1 - z0, d / 2, circular_segments=SEG).translate((x, y, z0))


def rounded_box(x0, y0, z0, x1, y1, z1, r):
    pts = [(x0 + r, y0 + r), (x1 - r, y0 + r), (x0 + r, y1 - r), (x1 - r, y1 - r)]
    return Manifold.batch_hull([cyl(x, y, z0, z1, 2 * r) for x, y in pts])


def base():
    shell = rounded_box(0, 0, 0, OX, OY, BASE_H, CORNER_R)
    cavity = box(WALL, WALL, FLOOR, WALL + IX, WALL + IY, BASE_H + 1)
    b = shell - cavity

    for hx, hy in PICO_HOLES:
        x, y = PX0 + hx, PY0 + hy
        b += cyl(x, y, FLOOR - 0.1, PCB_BOT, STANDOFF_D)
        b -= cyl(x, y, 0.8, PCB_BOT + 0.1, SCREW_PILOT_D)

    uw, uh = MICRO_USB_HOLE
    ucy, ucz = PY0 + PICO_W / 2, PCB_TOP + MICRO_USB_Z
    b -= box(-1, ucy - uw / 2, ucz - uh / 2, WALL + 0.1, ucy + uw / 2, ucz + uh / 2)

    for ry in (BY0, BY0 + BRK_W - 2.0):
        b += box(BX0, ry, FLOOR - 0.1, BX1, ry + 2.0, FLOOR + BRK_RAISE)
        b += box(BX0 - 1.5, ry, FLOOR - 0.1, BX0, ry + 2.0, BRK_TOP + 2.0)

    scy = BY0 + BRK_W / 2
    sw, sh = USBA_W + USBA_CLR, USBA_H + USBA_CLR
    b -= box(BX1 - 0.1, scy - sw / 2, BRK_TOP - USBA_CLR / 2, OX + 1, scy + sw / 2, BRK_TOP + sh - USBA_CLR / 2)
    return b


def lid():
    z0, z1 = BASE_H, BASE_H + LID_T
    l = rounded_box(0, 0, z0, OX, OY, z1, CORNER_R)

    o = WALL + LIP_CLR
    outer = box(o, o, z0 - LIP_D, OX - o, OY - o, z0 + 0.1)
    inner = box(o + LIP_T, o + LIP_T, z0 - LIP_D - 1, OX - o - LIP_T, OY - o - LIP_T, z0 + 0.2)
    l += outer - inner

    bx, by = PX0 + BOOTSEL_X, PY0 + BOOTSEL_Y
    tx0, tx1 = bx - PLUNGER[0] / 2 - 1.0, bx - PLUNGER[0] / 2 - 1.0 + TAB_L
    ty0, ty1 = by - TAB_W / 2, by + TAB_W / 2
    s = TAB_SLOT
    l -= box(tx0 - s, ty0 - s, z0 - 1, tx1, ty1 + s, z1 + 1) - box(tx0, ty0, z0 - 2, tx1 + 1, ty1, z1 + 2)
    l -= box(tx0, ty0, z0 - 1, tx1, ty1, z1 - TAB_T)
    pw, pl = PLUNGER
    l += box(bx - pw / 2, by - pl / 2, PCB_TOP + BOOTSEL_TOP + PLUNGER_GAP, bx + pw / 2, by + pl / 2, z1 - TAB_T + 0.1)

    l = oled_mount(l, z0, z1, o)

    l -= box(max(PX0 + LED_X0, o + LIP_T + 0.2), PY0 + 1.0, z0 - 1, PX0 + LED_X1, PY0 + PICO_W - 1.0, z1 - LIGHT_SKIN)
    # Printed top-face-down so the plunger and lip grow upward without supports.
    return l.rotate((180, 0, 0)).translate((0, OY, z1))


def oled_xy(u, v):
    return OLED_X0 + u, OLED_Y0 + OLED_PCB[1] - v


def oled_mount(l, z0, z1, o):
    pu, pv = OLED_PCB
    spacer = OLED_STACK - OLED_POCKET_D
    pcb_bot = z0 - spacer - OLED_PCB_T
    for u in (OLED_HOLE_INSET, pu - OLED_HOLE_INSET):
        for v in (OLED_HOLE_INSET, pv - OLED_HOLE_INSET):
            x, y = oled_xy(u, v)
            l += cyl(x, y, z0 - spacer, z0 + 0.1, OLED_HOLE_D + 2.0)
            l += cyl(x, y, pcb_bot - OLED_PEG_STAKE, z0, OLED_PEG_D)

    gu, gv = OLED_GLASS
    gx, gy = oled_xy(pu / 2 + OLED_GLASS_OFF[0], pv / 2 + OLED_GLASS_OFF[1])
    c = OLED_CLR
    l -= box(gx - gu / 2 - c, gy - gv / 2 - c, z0 - spacer - 1, gx + gu / 2 + c, gy + gv / 2 + c, z0 + OLED_POCKET_D)
    e = OLED_LEDGE
    l -= box(gx - gu / 2 + e, gy - gv / 2 + e, z0, gx + gu / 2 - e, gy + gv / 2 - e, z1 + 1)

    # PCB overhangs the +X lip; notch it there.
    x1 = OLED_X0 + pu + c
    if x1 > OX - o - LIP_T:
        l -= box(OX - o - LIP_T - 0.1, OLED_Y0 - 0.5, z0 - LIP_D - 1, OX - o + 0.1, OLED_Y0 + pv + 0.5, z0)
    return l


def oled_dummy():
    """Module envelope (PCB + glass, no header) in the assembled frame, for clearance checks."""
    pu, pv = OLED_PCB
    spacer = OLED_STACK - OLED_POCKET_D
    z0 = BASE_H
    pcb_bot = z0 - spacer - OLED_PCB_T
    x0, y1 = oled_xy(0, 0)
    pcb = box(x0, y1 - pv, pcb_bot, x0 + pu, y1, z0 - spacer)
    gu, gv = OLED_GLASS
    gx, gy = oled_xy(pu / 2 + OLED_GLASS_OFF[0], pv / 2 + OLED_GLASS_OFF[1])
    glass = box(gx - gu / 2, gy - gv / 2, z0 - spacer, gx + gu / 2, gy + gv / 2, z0 + OLED_POCKET_D)
    for u in (OLED_HOLE_INSET, pu - OLED_HOLE_INSET):
        for v in (OLED_HOLE_INSET, pv - OLED_HOLE_INSET):
            x, y = oled_xy(u, v)
            pcb -= cyl(x, y, pcb_bot - 1, z0, OLED_HOLE_D)
    return pcb + glass


def write_stl(m, path):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    t = np.asarray(mesh.tri_verts)
    with open(path, "wb") as f:
        f.write(b"\0" * 80 + struct.pack("<I", len(t)))
        for a, b_, c in t:
            p0, p1, p2 = v[a], v[b_], v[c]
            n = np.cross(p1 - p0, p2 - p0)
            ln = np.linalg.norm(n)
            n = n / ln if ln else n
            f.write(struct.pack("<12fH", *n, *p0, *p1, *p2, 0))


if __name__ == "__main__":
    out = Path(__file__).parent
    for name, part in (("case_base.stl", base()), ("case_lid.stl", lid())):
        write_stl(part, out / name)
        lo, hi = part.bounding_box()[:3], part.bounding_box()[3:]
        print(f"{name}: genus={part.genus()} vol={part.volume():.0f}mm3 "
              f"size={[round(h - l_, 1) for l_, h in zip(lo, hi)]} status={part.status()}")
