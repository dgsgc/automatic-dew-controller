"""ADC enclosure for the RC6 box: base and lid.

Run with the build123d venv:
    ~/.venvs/cad/bin/python enclosure/make_enclosure.py
Writes STEP (for merging into a handle in CAD) and STL (for Bambu Studio)
into enclosure/out/, plus preview PNGs.

Orientation: X runs along the scope's top rail, +X towards the front of the
scope. Z is up (lid on top). The rear wall (-X) faces down while imaging, so
the cable glands, DC jack and drain hole are on it. The base is flat
underneath so a mount or handle can be added later.

Part sizes are seller figures (measure yours and change the settings):
  ESP32 DevKit 38-pin: 53.3 x 28.6 (measured; includes the USB overhang)
  5V buck "24V/12V to 5V 5A": 63 x 27 x ~13
  LR7843 MOSFET module: 35 x 16 x 14
  WAGO 221-415: 30 x 18.6 x 8.4 (loose in the middle, foam tape)
"""
from pathlib import Path
from build123d import Box, Cylinder, Pos, Rot, Align, export_step, export_stl

OUT = Path(__file__).parent / "out"

# ------------------------------------------------------------- settings (mm)
IN_L, IN_W, IN_H = 150, 80, 40        # inside size: along rail, across, height
WALL, FLOOR = 2.5, 2.5
LID_T, LIP_H, LIP_W, LIP_GAP = 2.5, 3.0, 1.6, 0.3

GLAND_D = 12.7                          # PG7 gland thread (about 3-6.5 mm cable)
JACK_D = 11.0                           # panel DC jack (needs 10.7)
HOLE_Z = 18                             # rear-wall hole centres above the inside floor
CH1_Y, JACK_Y, CH2_Y = 18, 40, 62       # across the rear wall
DRAIN_D, DRAIN_Y, DRAIN_Z = 2.5, 29, 1.8

BOSS_R, BOSS_IN = 4.0, 4.0              # lid screw bosses in the inside corners
PILOT_D, PILOT_DEPTH, CLEAR_D = 2.6, 12, 3.4   # M3 screwed straight into PETG

CLR = 0.4                               # fit clearance around boards
RAIL_T, RAIL_H = 2.0, 4.0               # low side rails that locate the boards

# ESP32 DevKit: pins point down into a well; antenna end at the front wall.
ESP_PCB_L, ESP_W, ESP_USB = 52.3, 28.6, 1.0     # PCB length, width, USB overhang
ESP_POST_H, ESP_PCB_T, ESP_MODULE_H = 25.0, 1.6, 3.1
ESP_X1 = IN_L - 9                       # antenna end of the PCB (clear of the corner boss)
ESP_Y0 = IN_W - 4 - ESP_W
ESP_X0 = ESP_X1 - ESP_PCB_L
PRESS_GAP = 2.0                         # room for a foam pad on the lid presser

BUCK_L, BUCK_W = 63, 27
BUCK_X0, BUCK_Y0 = IN_L - 9 - BUCK_L, 4

MOD_L, MOD_W = 35, 16
MOD_X0 = 22                             # blue terminal end towards the glands
M1_YC, M2_YC = CH1_Y, CH2_Y

HOOD_X0, HOOD_L = 62, 26                # sensor hood on the outside of the +Y wall
HOOD_IN_Y, HOOD_IN_Z = 14, 20
HOOD_T = 2.0
WIRE_SLOT = (14, 5, 12)                 # through the +Y wall: length, height, centre z


def box(x0, y0, z0, dx, dy, dz):
    return Pos(x0, y0, z0) * Box(dx, dy, dz, align=(Align.MIN, Align.MIN, Align.MIN))


def cyl_z(x, y, z0, r, h):
    return Pos(x, y, z0) * Cylinder(r, h, align=(Align.CENTER, Align.CENTER, Align.MIN))


def cyl_x(x0, y, z, r, length):
    return Pos(x0, y, z) * Rot(0, 90, 0) * Cylinder(r, length, align=(Align.CENTER, Align.CENTER, Align.MIN))


def boss_centres():
    return [(BOSS_IN, BOSS_IN), (IN_L - BOSS_IN, BOSS_IN),
            (BOSS_IN, IN_W - BOSS_IN), (IN_L - BOSS_IN, IN_W - BOSS_IN)]


def side_rails(x0, y0, length, width):
    """Two low rails along the long sides of a board; the ends stay open for wires."""
    return (box(x0, y0 - CLR - RAIL_T, 0, length, RAIL_T, RAIL_H)
            + box(x0, y0 + width + CLR, 0, length, RAIL_T, RAIL_H))


def esp_cradle():
    yc = ESP_Y0 + ESP_W / 2
    top = ESP_POST_H + ESP_PCB_T + 1.5          # guides stand just above the board
    g, leg = 2.0, 4.0
    out = box(ESP_X0, yc - 9, 0, 5, 18, ESP_POST_H)          # USB-end post
    out = out + box(ESP_X1 - 5, yc - 9, 0, 5, 18, ESP_POST_H)  # antenna-end post
    # The posts sit between the pin rows: the pins and their plugs hang down
    # beside them. L-shaped guides stand outside each PCB corner, floor to top.
    for cx, sx in ((ESP_X0, -1), (ESP_X1, 1)):
        for cy, sy in ((ESP_Y0, -1), (ESP_Y0 + ESP_W, 1)):
            ex0 = cx + CLR if sx > 0 else cx - CLR - g          # end stop
            ey0 = cy - leg if sy > 0 else cy - CLR - g
            out = out + box(ex0, ey0, 0, g, leg + CLR + g, top)
            sy0 = cy + CLR if sy > 0 else cy - CLR - g          # side stop
            sx0 = cx - leg if sx > 0 else cx - CLR - g
            out = out + box(sx0, sy0, 0, leg + CLR + g, g, top)
    return out


def base():
    outer = box(-WALL, -WALL, -FLOOR, IN_L + 2 * WALL, IN_W + 2 * WALL, IN_H + FLOOR)
    shell = outer - box(0, 0, 0, IN_L, IN_W, IN_H + 1)
    for x, y in boss_centres():
        shell = shell + cyl_z(x, y, 0, BOSS_R, IN_H)
        shell = shell - cyl_z(x, y, IN_H - PILOT_DEPTH, PILOT_D / 2, PILOT_DEPTH + 1)

    # rear wall: two glands, the DC jack and a drain hole
    for y, d in ((CH1_Y, GLAND_D), (JACK_Y, JACK_D), (CH2_Y, GLAND_D)):
        shell = shell - cyl_x(-WALL - 1, y, HOLE_Z, d / 2, WALL + 2)
    shell = shell - cyl_x(-WALL - 1, DRAIN_Y, DRAIN_Z, DRAIN_D / 2, WALL + 2)

    # board locators
    shell = shell + side_rails(BUCK_X0, BUCK_Y0, BUCK_L, BUCK_W)
    for yc in (M1_YC, M2_YC):
        shell = shell + side_rails(MOD_X0, yc - MOD_W / 2, MOD_L, MOD_W)
    shell = shell + esp_cradle()

    # sensor hood on the +Y wall, open towards the rear (down while imaging)
    hy0 = IN_W + WALL
    hood = box(HOOD_X0, hy0, -FLOOR, HOOD_L, HOOD_IN_Y + HOOD_T, HOOD_IN_Z + HOOD_T + FLOOR)
    hood = hood - box(HOOD_X0 - 1, hy0, 0, HOOD_L - HOOD_T + 1, HOOD_IN_Y, HOOD_IN_Z)
    for i in range(3):   # side slots for airflow
        hood = hood - box(HOOD_X0 + 5 + i * 6, hy0 + HOOD_IN_Y - 1, 4, 3, HOOD_T + 2, HOOD_IN_Z - 8)
    shell = shell + hood
    sl, sh, sz = WIRE_SLOT
    shell = shell - box(HOOD_X0 + (HOOD_L - HOOD_T - sl) / 2, IN_W - 1, sz - sh / 2, sl, WALL + 2, sh)
    return shell


def lid():
    plate = box(-WALL, -WALL, IN_H, IN_L + 2 * WALL, IN_W + 2 * WALL, LID_T)
    g = LIP_GAP
    ring = (box(g, g, IN_H - LIP_H, IN_L - 2 * g, IN_W - 2 * g, LIP_H)
            - box(g + LIP_W, g + LIP_W, IN_H - LIP_H - 1, IN_L - 2 * (g + LIP_W), IN_W - 2 * (g + LIP_W), LIP_H + 2))
    for x, y in boss_centres():
        ring = ring - cyl_z(x, y, IN_H - LIP_H - 1, BOSS_R + 0.6, LIP_H + 2)
    part = plate + ring
    # presser over the ESP32's metal module shield, with room for a foam pad
    press_bottom = ESP_POST_H + ESP_PCB_T + ESP_MODULE_H + PRESS_GAP
    part = part + cyl_z(ESP_X1 - 15, ESP_Y0 + ESP_W / 2, press_bottom, 4, IN_H - press_bottom)
    for x, y in boss_centres():
        part = part - cyl_z(x, y, IN_H - LIP_H - 2, CLEAR_D / 2, LIP_H + LID_T + 4)
    return part


def dummies():
    """Stand-in blocks for the parts, for the fit preview only."""
    yc = ESP_Y0 + ESP_W / 2
    return {
        "ESP32": box(ESP_X0, ESP_Y0, ESP_POST_H, ESP_PCB_L, ESP_W, ESP_PCB_T)
                 + box(ESP_X1 - 25.5, yc - 9, ESP_POST_H + ESP_PCB_T, 25.5, 18, ESP_MODULE_H),
        "plugs": box(ESP_X0 + 3, ESP_Y0, ESP_POST_H - 14, ESP_PCB_L - 6, 2.9, 14)
                 + box(ESP_X0 + 3, ESP_Y0 + ESP_W - 2.9, ESP_POST_H - 14, ESP_PCB_L - 6, 2.9, 14),
        "buck": box(BUCK_X0, BUCK_Y0, 0, BUCK_L, BUCK_W, 13),
        "M1": box(MOD_X0, M1_YC - MOD_W / 2, 0, MOD_L, MOD_W, 14),
        "M2": box(MOD_X0, M2_YC - MOD_W / 2, 0, MOD_L, MOD_W, 14),
        "wago": box(22, 30, 0, 30, 18.6, 8.4) + box(59, 36, 0, 18.6, 30, 8.4)
                + box(58.5, 3, 0, 18.6, 30, 8.4),
        "glands": cyl_x(0, CH1_Y, HOLE_Z, 9.75, 6) + cyl_x(0, CH2_Y, HOLE_Z, 9.75, 6)
                  + cyl_x(0, JACK_Y, HOLE_Z, 7, 16),
    }


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    b, l = base(), lid()
    export_step(b, str(OUT / "adc_box_base.step"))
    export_step(l, str(OUT / "adc_box_lid.step"))
    export_stl(b, str(OUT / "adc_box_base.stl"))
    # the lid prints top-down: flip it so its flat top sits on the bed
    export_stl(Rot(180, 0, 0) * l, str(OUT / "adc_box_lid.stl"))
    d = dummies()
    for name, part in d.items():
        export_stl(part, str(OUT / f"_dummy_{name}.stl"))
    clashes = [n for n, p in d.items() if (b & p).volume > 0.5]
    print("base volume %.0f cm3, lid %.0f cm3" % (b.volume / 1000, l.volume / 1000))
    print("outside: %.1f x %.1f x %.1f mm (with lid, hood included)"
          % (IN_L + 2 * WALL, IN_W + 2 * WALL + HOOD_IN_Y + HOOD_T, IN_H + FLOOR + LID_T))
    print("part clashes with the base:", clashes or "none")
    print("lid clashes:", [n for n, p in d.items() if (l & p).volume > 0.5] or "none")
