"""Generates case_base.stl and case_lid.stl. Requires: pip install manifold3d numpy"""
import struct
from pathlib import Path

import numpy as np
from manifold3d import Manifold

# All units mm. Frame: X = length (micro-USB end at -X), Y = width, Z = up.
WALL = 2.0
FLOOR = 2.0
LID_T = 2.0
CORNER_R = 3.0

PICO_L, PICO_W, PICO_T = 51.0, 21.0, 1.0
PICO_HOLES = [(2.0, 4.8), (2.0, 16.2), (49.0, 4.8), (49.0, 16.2)]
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
LIP_CLR, LIP_T, LIP_D = 0.2, 1.2, 2.5
LIP_IN = WALL + LIP_CLR + LIP_T   # lid lip inner face, from the outer edge

# 2.54 mm pin headers with female Dupont jumpers.
# Pico: plastic under the PCB, long side up through it, soldered on top; Duponts sit on the solder.
# OLED: plastic on the back, pins down; Duponts sit on the plastic.
HDR_PITCH = 2.54
HDR_PLASTIC = 2.5
HDR_TAIL = 3.0          # short pin side
HDR_LONG = 6.0          # long pin side
HDR_SOLDER = 0.5        # solder cone on the tail side
DUPONT_L, DUPONT_W = 15.0, 2.6
WIRE_BEND = 5.0         # straight wire past the housing before it bends
PICO_ROW_INSET = 1.61   # pin row from long edge; pin 1 from USB edge
STANDOFF_H = HDR_PLASTIC + HDR_TAIL + 1.0   # header plastic + short pins under the Pico, 1 mm above floor
STANDOFF_ROW_CLR = 0.3  # standoffs are cut flat this far from the header plastic

BOOTSEL_HOLE_D = 7.0   # floor access hole under the BOOTSEL position
LIGHT_SKIN = 0.6

# Hailege 0.96" SPI OLED. Module frame: u along header edge, v from header edge. Verify with calipers.
OLED_PCB = (27.3, 27.8)
OLED_PCB_T = 1.6
OLED_HOLE_INSET = 2.0       # hole centre from each PCB edge
OLED_HOLE_D = 2.0
OLED_GLASS = (26.7, 19.26)  # spec panel size
OLED_GLASS_OFF = (0.0, 0.0)  # glass centre offset from PCB centre (u, v)
OLED_STACK = 2.5            # PCB top to glass front face (spec: module 4.1 thick - 1.6 PCB)
OLED_POCKET_D = 1.0         # glass sinks this deep into the lid
OLED_LEDGE = 1.0            # lid overlap around glass edge; window = glass minus this
OLED_CLR = 0.2
OLED_PEG_D = OLED_HOLE_D - 0.2
OLED_PEG_STAKE = 1.0        # peg length past PCB back, for heat-staking
OLED_HDR_N = 7
OLED_HDR_V = 1.5            # pin row centre from header edge (lid groove covers 0.3-3.0)
OLED_TIP_GROOVE = 1.2       # lid relief over the pin tips poking through the PCB front
# Beside the Pico (not above it: Pico Duponts reach the lid), header edge at +Y facing the Pico.
OLED_X0 = OLED_Y0 = LIP_IN + 0.4
OLED_PICO_GAP = 3.5         # OLED PCB edge to Pico edge; room for wires to drop through

# Pico Dupont tops + straight wire set the inner height.
INNER_H = STANDOFF_H + PICO_T + HDR_SOLDER + DUPONT_L + WIRE_BEND + 0.5

IX = USB_EDGE_GAP + PICO_L + 0.7
PX0 = WALL + USB_EDGE_GAP
PY0 = OLED_Y0 + OLED_PCB[1] + OLED_PICO_GAP
# +Y Dupont row stays 0.3 inside the lid lip.
OY = PY0 + PICO_W - PICO_ROW_INSET + DUPONT_W / 2 + 0.3 + LIP_IN
IY = OY - 2 * WALL
OX = IX + 2 * WALL
BASE_H = FLOOR + INNER_H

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
        so = cyl(x, y, FLOOR - 0.1, PCB_BOT, STANDOFF_D)
        # Flat face toward the header plastic under the Pico.
        for ry in (PICO_ROW_INSET, PICO_W - PICO_ROW_INSET):
            r = HDR_PITCH / 2 + STANDOFF_ROW_CLR
            so -= box(x - STANDOFF_D, PY0 + ry - r, FLOOR - 1, x + STANDOFF_D, PY0 + ry + r, PCB_BOT + 1)
        b += so
        b -= cyl(x, y, 0.8, PCB_BOT + 0.1, SCREW_PILOT_D)

    # Floor access hole under BOOTSEL.
    b -= cyl(PX0 + BOOTSEL_X, PY0 + BOOTSEL_Y, -1, FLOOR + 1, BOOTSEL_HOLE_D)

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
    # Open the X-end lips over the Pico so wires off the end pins can bend there.
    ny0, ny1 = PY0 - 0.5, OY - LIP_IN
    l -= box(o - 0.1, ny0, z0 - LIP_D - 1, LIP_IN + 0.1, ny1, z0)
    l -= box(OX - LIP_IN - 0.1, ny0, z0 - LIP_D - 1, OX - o + 0.1, ny1, z0)

    l = oled_mount(l, z0, z1, o)

    l -= box(max(PX0 + LED_X0, o + LIP_T + 0.2), PY0 + 1.0, z0 - 1, PX0 + LED_X1, PY0 + PICO_W - 1.0, z1 - LIGHT_SKIN)
    # Printed top-face-down so the lip and OLED pegs grow upward without supports.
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

    # Groove over the header pin tips; runs from past the header edge into the glass pocket.
    hu = (OLED_HDR_N - 1) * HDR_PITCH / 2 + 1.5
    pocket_v = pv / 2 + OLED_GLASS_OFF[1] - gv / 2 - c
    xa, ya = oled_xy(pu / 2 - hu, -0.5)
    xb, yb = oled_xy(pu / 2 + hu, pocket_v + 0.01)
    l -= box(xa, min(ya, yb), z0 - spacer - 1, xb, max(ya, yb), z0 + OLED_TIP_GROOVE)

    # PCB overhangs the +X lip; notch it there.
    x1 = OLED_X0 + pu + c
    if x1 > OX - o - LIP_T:
        l -= box(OX - o - LIP_T - 0.1, OLED_Y0 - 0.5, z0 - LIP_D - 1, OX - o + 0.1, OLED_Y0 + pv + 0.5, z0)
    return l


def lid_assembled():
    """Lid in the assembled frame (undoes the print flip)."""
    return lid().translate((0, -OY, -(BASE_H + LID_T))).rotate((180, 0, 0))


# ---- Component models (assembled frame), for clearance checks and case_assembly.stl.
# keepout=True adds the straight wire run past each Dupont housing.

def header_row(x0, y, n, along_x, z_plastic, down, pcb_t, keepout):
    """Pin header row with a Dupont on every pin. z_plastic = PCB face the plastic sits on."""
    s = -1 if down else 1
    h = HDR_PITCH / 2
    span = n * HDR_PITCH
    def strip(z_a, z_b, w):
        za, zb = min(z_a, z_b), max(z_a, z_b)
        if along_x:
            return box(x0 - h, y - w / 2, za, x0 - h + span, y + w / 2, zb)
        return box(x0 - w / 2, y - h, za, x0 + w / 2, y - h + span, zb)
    zp = z_plastic + s * HDR_PLASTIC
    zd = zp + s * DUPONT_L
    m = strip(z_plastic, zp, HDR_PITCH) + strip(zp, zd, DUPONT_W)
    # Pin tails through the PCB plus solder cone, on the far face.
    far = z_plastic - s * pcb_t
    m += strip(z_plastic, far - s * (HDR_TAIL - pcb_t + HDR_SOLDER), 1.2)
    if keepout:
        m += strip(zd, zd + s * WIRE_BEND, DUPONT_W)
    return m


def pico_model(keepout=False):
    p = box(PX0, PY0, PCB_BOT, PX0 + PICO_L, PY0 + PICO_W, PCB_TOP)
    for hx, hy in PICO_HOLES:
        p -= cyl(PX0 + hx, PY0 + hy, PCB_BOT - 1, PCB_TOP + 1, 2.1)
    # Chips (RP2350, CYW43439, regulator) between the pin rows, 1.8 mm envelope.
    p += box(PX0 + 16, PY0 + 3.5, PCB_TOP, PX0 + PICO_L - 1, PY0 + PICO_W - 3.5, PCB_TOP + 1.8)
    p += box(PX0 + BOOTSEL_X - 2, PY0 + BOOTSEL_Y - 1.75, PCB_TOP, PX0 + BOOTSEL_X + 2, PY0 + BOOTSEL_Y + 1.75,
             PCB_TOP + BOOTSEL_TOP)
    cy = PY0 + PICO_W / 2
    p += box(PX0 - 1.3, cy - 4, PCB_TOP, PX0 + 4.5, cy + 4, PCB_TOP + 2.8)   # micro-USB receptacle
    h = HDR_PITCH / 2
    for ry in (PICO_ROW_INSET, PICO_W - PICO_ROW_INSET):
        y = PY0 + ry
        def strip(za, zb, w):
            return box(PX0 + PICO_ROW_INSET - h, y - w / 2, za, PX0 + PICO_ROW_INSET - h + 20 * HDR_PITCH, y + w / 2, zb)
        zp = PCB_BOT - HDR_PLASTIC
        p += strip(zp, PCB_BOT, HDR_PITCH)                              # plastic under the PCB
        p += strip(zp - HDR_TAIL, zp, 0.64)                             # short pins
        p += strip(PCB_TOP, PCB_TOP + HDR_LONG - PICO_T, 0.64)          # long pins above the PCB
        p += strip(PCB_TOP, PCB_TOP + HDR_SOLDER, 1.2)                  # solder cones
        zd = PCB_TOP + HDR_SOLDER + DUPONT_L
        p += strip(PCB_TOP + HDR_SOLDER, zd, DUPONT_W)                  # Dupont housings
        if keepout:
            p += strip(zd, zd + WIRE_BEND, DUPONT_W)
    return p


def oled_model(keepout=False):
    pu, pv = OLED_PCB
    spacer = OLED_STACK - OLED_POCKET_D
    pcb_top = BASE_H - spacer
    pcb_bot = pcb_top - OLED_PCB_T
    x0, y1 = oled_xy(0, 0)
    m = box(x0, y1 - pv, pcb_bot, x0 + pu, y1, pcb_top)
    for u in (OLED_HOLE_INSET, pu - OLED_HOLE_INSET):
        for v in (OLED_HOLE_INSET, pv - OLED_HOLE_INSET):
            x, y = oled_xy(u, v)
            m -= cyl(x, y, pcb_bot - 1, pcb_top + 1, OLED_HOLE_D)
    gu, gv = OLED_GLASS
    gx, gy = oled_xy(pu / 2 + OLED_GLASS_OFF[0], pv / 2 + OLED_GLASS_OFF[1])
    m += box(gx - gu / 2, gy - gv / 2, pcb_top, gx + gu / 2, gy + gv / 2, pcb_top + OLED_STACK)
    # Back-side SMD parts, 1 mm envelope, clear of the header strip and holes.
    bx0, by0 = oled_xy(4, pv - 4)
    bx1, by1 = oled_xy(pu - 4, 4)
    m += box(bx0, by0, pcb_bot - 1.0, bx1, by1, pcb_bot)
    hx, hy = oled_xy(pu / 2 - (OLED_HDR_N - 1) * HDR_PITCH / 2, OLED_HDR_V)
    m += header_row(hx, hy, OLED_HDR_N, True, pcb_bot, True, OLED_PCB_T, keepout)
    return m


def breakout_model():
    m = box(BX0, BY0, FLOOR + BRK_RAISE, BX1, BY0 + BRK_W, BRK_TOP)
    scy = BY0 + BRK_W / 2
    m += box(BX1 - 14, scy - USBA_W / 2, BRK_TOP, BX1 + 0.5, scy + USBA_W / 2, BRK_TOP + USBA_H)
    return m


def write_stl(parts, path):
    """Writes one or more manifolds into a single STL as separate shells (no boolean union)."""
    if not isinstance(parts, (list, tuple)):
        parts = [parts]
    tris = []
    for m in parts:
        mesh = m.to_mesh()
        v = np.asarray(mesh.vert_properties)[:, :3]
        tris.extend(v[t] for t in np.asarray(mesh.tri_verts))
    with open(path, "wb") as f:
        f.write(b"\0" * 80 + struct.pack("<I", len(tris)))
        for p0, p1, p2 in tris:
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
    # Visualisation only: case + Pico, OLED, breakout with headers and Dupont housings in place.
    write_stl([base(), lid_assembled(), pico_model(), oled_model(), breakout_model()], out / "case_assembly.stl")
    print("case_assembly.stl: written (not for printing)")
