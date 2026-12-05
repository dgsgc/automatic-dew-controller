"""Compact ADC case (RC6 box, two levels): base, shelf and lid.

    ~/.venvs/cad/bin/python enclosure/make_compact.py

Writes STEP and STL into enclosure/out/compact/, checks the stand-in parts
for clashes, and renders preview PNGs.

Orientation as in make_enclosure.py: X along the scope's top rail, +X towards
the front of the scope, Z up. The rear wall (-X) faces down while imaging and
holds the three DC jacks (input, output 1, output 2).

Layout:
  floor  - both MOSFET modules flat, blue terminals towards the jacks
         - two Wagos (12V and power ground) on edge beside them
         - the 5V buck on edge across the front wall
  shelf  - the ESP32 DevKit upside down (pins and jumper plugs pointing up),
           antenna end at the rear, away from the buck. The shelf drops onto
           ledges on the side walls and lifts out to reach the wiring below.
  lid    - four M3 screws into short bosses in the top corners (they stop
           above the buck and the jacks), and a presser that holds the ESP32
           and its shelf down.

Part sizes as in make_enclosure.py (seller figures; ESP32 measured):
  ESP32 DevKit 52.3 x 28.6, module shield 3.1 high
  5V buck 63 x 27, about 16 thick standing on edge (caps included)
  LR7843 module 35 x 16 x 14
  WAGO 221-415 30 x 18.6 x 8.4 (on edge here: 8.4 wide, 18.6 tall)
  Panel DC jack: 11 mm hole, body about 14 mm across and 16 mm deep inside
"""
from pathlib import Path
from build123d import Box, Cylinder, Pos, Rot, Align, export_step, export_stl

OUT = Path(__file__).parent / "out" / "compact"

# ------------------------------------------------------------- settings (mm)
IN_L, IN_W, IN_H = 72, 64, 49          # inside: along rail, across, height
WALL, FLOOR = 2.5, 2.5
LID_T, LIP_H, LIP_W, LIP_GAP = 2.5, 3.0, 1.6, 0.3
CLR = 0.4
RAIL_T, RAIL_H = 2.0, 4.0

# rear wall: three panel DC jacks
JACK_D, JACK_Z = 11.0, 12.0
JACK_YS = (17.0, 32.0, 47.0)            # output 1, input, output 2
JACK_BODY_R, JACK_BODY_L = 7.0, 16.0
DRAIN_D, DRAIN_Y, DRAIN_Z = 2.5, 6.0, 1.8

# floor parts
MOD_L, MOD_W, MOD_H = 35, 16, 14
MOD_X0 = 17.5                           # clear of the jack bodies
M1_Y0, M2_Y0 = 2.5, 22.5
WAGO_L, WAGO_T, WAGO_H = 30, 8.4, 18.6
WAGO_X0 = 20
W1_Y0, W2_Y0 = 42.5, 52.5
BUCK_L, BUCK_H, BUCK_T = 63, 27, 16     # on edge across the front wall
BUCK_X0 = IN_L - 0.5 - BUCK_T
BUCK_Y0 = (IN_W - BUCK_L) / 2

# shelf for the ESP32
LEDGE_W, LEDGE_X0, LEDGE_X1 = 3.0, 2.0, 50.0
SHELF_Z, SHELF_T = 19.5, 2.5            # shelf underside, thickness
SHELF_X0, SHELF_X1 = 1.0, 50.0          # leaves X 50..buck open for wires
ESP_L, ESP_W, ESP_PCB_T = 52.3, 28.6, 1.6
ESP_SHIELD_H = 3.1                      # module shield, facing down onto the shelf
ESP_RAIL_H = 3.6                        # PCB edges sit on these; foam tape on top
ESP_X0 = 1.5                            # antenna end at the rear
ESP_Y0 = IN_W / 2 - ESP_W / 2
PLUG_H, HEADER_H = 14.0, 2.5            # jumper plug body, header spacer
PRESS_GAP = 2.0                         # foam pad between presser and PCB

# lid screws: bosses only in the top part of each corner
BOSS_S, BOSS_H = 8.0, 14.0
PILOT_D, PILOT_DEPTH, CLEAR_D = 2.6, 12, 3.4

# sensor hood on the outside of the +Y wall; wires through a vertical slot
HOOD_X0, HOOD_L = 36, 26
HOOD_IN_Y, HOOD_IN_Z, HOOD_T = 14, 20, 2.0
SLOT_X0, SLOT_W, SLOT_Z0, SLOT_H = 50.5, 4.5, 5, 14


def box(x0, y0, z0, dx, dy, dz):
    return Pos(x0, y0, z0) * Box(dx, dy, dz, align=(Align.MIN, Align.MIN, Align.MIN))


def cyl_z(x, y, z0, r, h):
    return Pos(x, y, z0) * Cylinder(r, h, align=(Align.CENTER, Align.CENTER, Align.MIN))


def cyl_x(x0, y, z, r, length):
    return Pos(x0, y, z) * Rot(0, 90, 0) * Cylinder(r, length, align=(Align.CENTER, Align.CENTER, Align.MIN))


def corners():
    """(x, y, sx, sy): each inside corner and the direction into the box."""
    return [(0, 0, 1, 1), (IN_L, 0, -1, 1), (0, IN_W, 1, -1), (IN_L, IN_W, -1, -1)]


def boss_centre(x, y, sx, sy):
    return x + sx * BOSS_S / 2, y + sy * BOSS_S / 2


def corner_boss(x, y, sx, sy):
    """A block in the top of the corner, stepped underneath at 45 degrees so it
    prints without supports."""
    out = None
    for i, s in enumerate((BOSS_S, BOSS_S - 2, BOSS_S - 4, BOSS_S - 6)):
        h = BOSS_H if i == 0 else 2
        z0 = IN_H - BOSS_H - 2 * i
        bx = x if sx > 0 else x - s
        by = y if sy > 0 else y - s
        b = box(bx, by, z0, s, s, h)
        out = b if out is None else out + b
    return out


def side_rails(x0, y0, length, width):
    return (box(x0, y0 - CLR - RAIL_T, 0, length, RAIL_T, RAIL_H)
            + box(x0, y0 + width + CLR, 0, length, RAIL_T, RAIL_H))


def base():
    outer = box(-WALL, -WALL, -FLOOR, IN_L + 2 * WALL, IN_W + 2 * WALL, IN_H + FLOOR)
    shell = outer - box(0, 0, 0, IN_L, IN_W, IN_H + 1)
    for c in corners():
        shell = shell + corner_boss(*c)
        cx, cy = boss_centre(*c)
        shell = shell - cyl_z(cx, cy, IN_H - PILOT_DEPTH, PILOT_D / 2, PILOT_DEPTH + 1)

    for y in JACK_YS:
        shell = shell - cyl_x(-WALL - 1, y, JACK_Z, JACK_D / 2, WALL + 2)
    shell = shell - cyl_x(-WALL - 1, DRAIN_Y, DRAIN_Z, DRAIN_D / 2, WALL + 2)

    # locators: rails for the modules, a rail behind the buck, low stops for the Wagos
    for y0 in (M1_Y0, M2_Y0):
        shell = shell + side_rails(MOD_X0, y0, MOD_L, MOD_W)
    shell = shell + box(BUCK_X0 - CLR - RAIL_T, BUCK_Y0, 0, RAIL_T, BUCK_L, 6)
    for y0 in (W1_Y0, W2_Y0):
        shell = shell + box(WAGO_X0 - CLR - RAIL_T, y0, 0, RAIL_T, WAGO_T, RAIL_H)

    # shelf ledges on both side walls
    for y0 in (0, IN_W - LEDGE_W):
        shell = shell + box(LEDGE_X0, y0, SHELF_Z - 2, LEDGE_X1 - LEDGE_X0, LEDGE_W, 2)

    # sensor hood, open towards the rear, and the wire slot inside it
    hy0 = IN_W + WALL
    hood = box(HOOD_X0, hy0, -FLOOR, HOOD_L, HOOD_IN_Y + HOOD_T, HOOD_IN_Z + HOOD_T + FLOOR)
    hood = hood - box(HOOD_X0 - 1, hy0, 0, HOOD_L - HOOD_T + 1, HOOD_IN_Y, HOOD_IN_Z)
    for i in range(3):
        hood = hood - box(HOOD_X0 + 5 + i * 6, hy0 + HOOD_IN_Y - 1, 4, 3, HOOD_T + 2, HOOD_IN_Z - 8)
    shell = shell + hood
    shell = shell - box(SLOT_X0, IN_W - 1, SLOT_Z0, SLOT_W, WALL + 2, SLOT_H)
    return shell


def shelf():
    """Drop-in plate on the ledges, with rails and corner guides for the ESP32."""
    top = SHELF_Z + SHELF_T
    s = box(SHELF_X0, CLR, SHELF_Z, SHELF_X1 - SHELF_X0, IN_W - 2 * CLR, SHELF_T)
    # notches in the corners clear the boss steps; a finger hole to lift it out
    s = s - cyl_z(SHELF_X1 - 8, IN_W / 2, SHELF_Z - 1, 5, SHELF_T + 2)
    # the ESP32 sits upside down: its PCB edges rest on two rails, clear of the shield
    for y0 in (ESP_Y0, ESP_Y0 + ESP_W - 3):
        s = s + box(ESP_X0 + 4, y0, top, ESP_L - 8, 3, ESP_RAIL_H)
    g, leg = 2.0, 5.0
    gt = ESP_RAIL_H + ESP_PCB_T + 1.0
    x1 = ESP_X0 + ESP_L
    for cx, sx in ((ESP_X0, -1), (x1, 1)):
        for cy, sy in ((ESP_Y0, -1), (ESP_Y0 + ESP_W, 1)):
            ex0 = cx + CLR if sx > 0 else cx - CLR - g
            ey0 = cy - leg if sy > 0 else cy - CLR - g
            if SHELF_X0 <= ex0 and ex0 + g <= SHELF_X1:
                s = s + box(ex0, ey0, top, g, leg + CLR + g, gt)
            sy0 = cy + CLR if sy > 0 else cy - CLR - g
            sx0 = cx - leg if sx > 0 else cx - CLR - g
            sx0 = max(sx0, SHELF_X0)
            sx1 = min(sx0 + leg + CLR + g, SHELF_X1)
            s = s + box(sx0, sy0, top, sx1 - sx0, g, gt)
    return s


def esp_pcb_z():
    return SHELF_Z + SHELF_T + ESP_RAIL_H


def lid():
    plate = box(-WALL, -WALL, IN_H, IN_L + 2 * WALL, IN_W + 2 * WALL, LID_T)
    g = LIP_GAP
    ring = (box(g, g, IN_H - LIP_H, IN_L - 2 * g, IN_W - 2 * g, LIP_H)
            - box(g + LIP_W, g + LIP_W, IN_H - LIP_H - 1, IN_L - 2 * (g + LIP_W), IN_W - 2 * (g + LIP_W), LIP_H + 2))
    for c in corners():
        x, y, sx, sy = c
        bx = x if sx > 0 else x - BOSS_S
        by = y if sy > 0 else y - BOSS_S
        ring = ring - box(bx - 0.6 * (sx < 0), by - 0.6 * (sy < 0), IN_H - LIP_H - 1, BOSS_S + 0.6, BOSS_S + 0.6, LIP_H + 2)
    part = plate + ring
    # presser on the ESP32's antenna end (bare PCB once it's upside down)
    pz = esp_pcb_z() + ESP_PCB_T + PRESS_GAP
    part = part + cyl_z(ESP_X0 + 5, ESP_Y0 + ESP_W / 2, pz, 3.5, IN_H - pz)
    for c in corners():
        cx, cy = boss_centre(*c)
        part = part - cyl_z(cx, cy, IN_H - LIP_H - 2, CLEAR_D / 2, LIP_H + LID_T + 4)
    return part


def dummies():
    pz = esp_pcb_z()
    yc = ESP_Y0 + ESP_W / 2
    plug_z = pz + ESP_PCB_T + HEADER_H
    jacks = None
    for y in JACK_YS:
        j = cyl_x(0, y, JACK_Z, JACK_BODY_R, JACK_BODY_L)
        jacks = j if jacks is None else jacks + j
    return {
        "ESP32": box(ESP_X0, ESP_Y0, pz, ESP_L, ESP_W, ESP_PCB_T)
                 + box(ESP_X0 + 1, yc - 9, pz - ESP_SHIELD_H, 25.5, 18, ESP_SHIELD_H),
        # plugs on the pins, plus 5 mm for the wires to bend over
        "plugs": box(ESP_X0 + 3, ESP_Y0, plug_z, ESP_L - 6, 2.9, PLUG_H + 5)
                 + box(ESP_X0 + 3, ESP_Y0 + ESP_W - 2.9, plug_z, ESP_L - 6, 2.9, PLUG_H + 5),
        "buck": box(BUCK_X0, BUCK_Y0, 0, BUCK_T, BUCK_L, BUCK_H),
        "M1": box(MOD_X0, M1_Y0, 0, MOD_L, MOD_W, MOD_H),
        "M2": box(MOD_X0, M2_Y0, 0, MOD_L, MOD_W, MOD_H),
        "wago": box(WAGO_X0, W1_Y0, 0, WAGO_L, WAGO_T, WAGO_H)
                + box(WAGO_X0, W2_Y0, 0, WAGO_L, WAGO_T, WAGO_H),
        "jacks": jacks,
    }


def render(parts_base, shelf_path, lid_path, dummy_paths):
    import sys
    sys.path.insert(0, str(Path(__file__).parent))
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import render_preview as rp

    def view(name, elev, azim, parts, title):
        fig = plt.figure(figsize=(9, 8), dpi=120)
        ax = fig.add_subplot(projection="3d", computed_zorder=False)
        for path, colour, alpha in parts:
            rp.add(ax, path, colour, alpha)
        ax.set_xlim(-10, 85); ax.set_ylim(-10, 85); ax.set_zlim(-20, 75)
        ax.set_box_aspect((1, 1, 1))
        ax.view_init(elev=elev, azim=azim)
        ax.set_axis_off()
        ax.set_title(title)
        fig.savefig(OUT / name, bbox_inches="tight")
        plt.close(fig)

    colours = dict(rp.COLOURS, jacks="#555555")
    dm = [(p, colours[p.stem.removeprefix("_dummy_")], 1.0) for p in dummy_paths]
    floor = [d for d in dm if not d[0].stem.endswith(("ESP32", "plugs"))]
    view("preview_fit.png", 35, -60, [(parts_base, "#c8ccd2", 0.3), (shelf_path, "#d6bcfa", 0.5)] + dm,
         "Fit: ESP32 upside down on the shelf (purple), modules, Wagos, buck on edge, jacks")
    view("preview_floor.png", 55, -60, [(parts_base, "#c8ccd2", 0.35)] + floor,
         "Floor level, shelf removed: modules (green), Wagos (orange), buck (blue)")
    view("preview_base.png", 30, -55, [(parts_base, "#c8ccd2", 1.0)],
         "Base: jacks on the rear wall (left), sensor hood on the right")
    view("preview_shelf.png", 40, -60, [(shelf_path, "#d6bcfa", 1.0)], "ESP32 shelf")
    view("preview_lid.png", 30, -60, [(lid_path, "#c8ccd2", 1.0)], "Lid, as printed (top face down)")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    b, s, l = base(), shelf(), lid()
    export_step(b, str(OUT / "compact_base.step"))
    export_step(s, str(OUT / "compact_shelf.step"))
    export_step(l, str(OUT / "compact_lid.step"))
    export_stl(b, str(OUT / "compact_base.stl"))
    export_stl(s, str(OUT / "compact_shelf.stl"))
    export_stl(Rot(180, 0, 0) * l, str(OUT / "compact_lid.stl"))
    export_stl(l, str(OUT / "_lid_in_place.stl"))
    d = dummies()
    paths = []
    for name, part in d.items():
        p = OUT / f"_dummy_{name}.stl"
        export_stl(part, str(p))
        paths.append(p)

    def clashes(solid):
        return [n for n, p in d.items() if (solid & p).volume > 0.5] or "none"

    print("outside: %.1f x %.1f x %.1f mm (%.1f across with the hood)"
          % (IN_L + 2 * WALL, IN_W + 2 * WALL, IN_H + FLOOR + LID_T, IN_W + 2 * WALL + HOOD_IN_Y + HOOD_T))
    print("volume vs the old case: %.0f%%" % (100 * (IN_L + 5) * (IN_W + 5) * (IN_H + 5) / (155 * 85 * 45)))
    print("clashes with the base:", clashes(b))
    print("clashes with the shelf:", clashes(s))
    print("clashes with the lid:", clashes(l))
    print("shelf vs base: %.1f mm3, lid vs base: %.1f mm3, shelf vs lid: %.1f mm3"
          % ((s & b).volume, (l & b).volume, (s & l).volume))
    render(OUT / "compact_base.stl", OUT / "compact_shelf.stl", OUT / "_lid_in_place.stl", paths)
    print("wrote", OUT)
