"""ADC cases, one layer: base and lid, for one strap or two.

    ~/.venvs/cad/bin/python enclosure/make_case.py           # both
    ~/.venvs/cad/bin/python enclosure/make_case.py single    # or: double

Writes STEP and STL into enclosure/out/single/ and out/double/, a layout.json
of where each part sits, checks the stand-in parts for clashes, and renders
preview PNGs.

Orientation: X along the scope's top rail, +X towards the front of the scope,
Z up. The rear wall (-X) faces down while imaging and holds the DC jacks and
a drain hole. The sensor hood is outside the -Y wall, beside the buck and away
from the ESP32 (the warmest part), held 10 mm off the wall so the box's heat
doesn't reach the sensor.

Everything sits on the floor, in bands across the box (from -Y):
  - the 5V buck on edge along the -Y wall, parts facing inwards, behind a low
    rail (open at both ends for its wires)
  - the MOSFET module(s) flat between low rails, blue terminals towards the
    jacks, with the two Wagos on edge beside them
  - the ESP32 DevKit upside down on two rails (pins and jumper plugs pointing
    up), antenna end at the front, against the +Y wall
The tallest parts (the buck on edge and the ESP32's plugs) set the height. The
lid screws into pillars on the outside corners, so nothing inside is in the way.

Part sizes (seller figures; ESP32 measured):
  ESP32 DevKit 52.3 x 28.6, module shield 3.1 high
  5V buck 63 x 27, about 16 thick standing on edge (caps included)
  LR7843 module 35 x 16 x 14
  WAGO 221-413 18.7 x 18.6 x 8.4, 221-414 24.3 x 18.6 x 8.4 (on edge here)
  Panel DC jack: 11 mm hole, body about 14 mm across and 16 mm deep inside
"""
import json
import sys
from pathlib import Path
from build123d import (Box, Cylinder, Cone, Circle, Rectangle, Pos, Rot, Align, make_hull, extrude,
                       export_step, export_stl)

OUT_ROOT = Path(__file__).parent / "out"

# ------------------------------------------------------------- common (mm)
WALL, FLOOR = 2.5, 2.5
LID_T, LIP_H, LIP_W, LIP_GAP = 2.5, 2.0, 1.6, 0.3
CLR = 0.4
RAIL_T, RAIL_H = 2.0, 4.0
JACK_D, JACK_BODY_R, JACK_BODY_L, JACK_Z = 11.0, 7.0, 16.0, 7.5
DRAIN_D, DRAIN_Z = 2.5, 1.8
MOD_L, MOD_W, MOD_H = 35, 16, 14
WAGO_T, WAGO_H = 8.4, 18.6                  # on edge: thickness, height
WAGO_LEN = {3: 18.7, 4: 24.3}               # along the row, by number of ways
BUCK_L, BUCK_W, BUCK_T = 63, 27, 16         # on edge: BUCK_W is its height
ESP_L, ESP_W, ESP_PCB_T = 52.3, 28.6, 1.6
ESP_SHIELD_H = 3.1                          # module shield, facing down
ESP_RAIL_H, ESP_RAIL_W = 3.6, 3.0           # PCB edges sit on these; foam tape on top
ESP_LIP = 1.0                               # raised edge beside the PCB
ESP_X0 = 17.5                               # clear of the jack bodies; antenna end at the front
PLUG_H, HEADER_H, WIRE_BEND = 14.0, 2.5, 5.0
PRESS_GAP = 2.0                             # foam pad between the lid's presser and the PCB
TOP_CLR = 0.8                               # tallest part to the underside of the lid
EDGE_CLR = 2.2                              # tall parts stay this far from the walls (lid lip)
PILLAR_R, PILOT_D, PILOT_DEPTH, CLEAR_D = 4.5, 2.6, 12, 3.4
CORNER_RUN = 14                             # how far each corner post blends along the walls
# finder shoe mount: a plate screwed under the floor, with a finder dovetail foot under it.
# No official size exists: check these against your own shoe before printing.
FOOT_W_BOT, FOOT_W_TOP, FOOT_H, FOOT_LEN = 32.0, 26.0, 8.0, 42.0   # widest at the bottom
PLATE_T = 4.0                               # plate size follows the screw spacing
SCREW_DX = 22.0                             # M3 countersunk, from inside the case into the plate
CSK_D, CSK_DEPTH, SCREW_CLR_D, PLATE_PILOT_DEPTH = 6.4, 1.7, 3.4, 9.0
# sensor hood: outside the -Y wall (the buck's side, away from the warm ESP32),
# held off the wall on two thin fins so air flows between hood and box
HOOD_X0, HOOD_L = 47, 26
HOOD_IN_Y, HOOD_IN_Z, HOOD_T = 14, 20, 2.0
HOOD_GAP, FIN_T, FIN_X = 10.0, 2.0, (0.0, 14.0)
SLOT_W, SLOT_Z0, SLOT_H = 4.5, 5, 14       # wire channel from the hood into the box, past the buck's end

BUCK_Y0 = EDGE_CLR + 0.3                    # off the -Y wall, clear of the lid lip
BUCK_X0 = EDGE_CLR + 0.3
MOD_X0 = 17.5
ROW0 = BUCK_Y0 + BUCK_T + CLR + RAIL_T + CLR  # first module band
MOD_PITCH = MOD_W + CLR + RAIL_T + CLR      # modules share the rail between them


def layout_for(channels):
    ways = 3 if channels == 1 else 4
    mods = [(MOD_X0, ROW0 + i * MOD_PITCH) for i in range(channels)]
    top_rail = mods[-1][1] + MOD_W + CLR + RAIL_T
    esp_y0 = top_rail + CLR + ESP_LIP + 0.4
    in_w = esp_y0 + ESP_W + EDGE_CLR
    in_l = max(BUCK_X0 + BUCK_L, ESP_X0 + ESP_L + CLR + ESP_LIP, 54 + 2 * WAGO_T + 1) + EDGE_CLR
    plug_top = ESP_RAIL_H + ESP_PCB_T + HEADER_H + PLUG_H + WIRE_BEND
    in_h = max(plug_top, BUCK_W) + TOP_CLR
    wl = WAGO_LEN[ways]
    wagos = [(54 + i * (WAGO_T + 1), ROW0, 0, WAGO_T, wl, WAGO_H) for i in range(2)]
    jacks = ([(mods[0][1] + MOD_W / 2, "output")] if channels == 1 else
             [(m[1] + MOD_W / 2, f"output {i + 1}") for i, m in enumerate(mods)])
    jacks.append((esp_y0 + ESP_W / 2, "input"))
    # mount screws: in the clear floor of two bands (under a module and under the
    # ESP32, or under both modules), where the countersunk heads sit flush
    band_ys = [m[1] + MOD_W / 2 for m in mods] + [esp_y0 + ESP_W / 2]
    screw_ys = band_ys[:2]
    ys = sorted(y for y, _ in jacks)
    drain_y = (ys[-2] + ys[-1]) / 2
    return dict(IN=(round(in_l, 1), round(in_w, 1), round(in_h, 1)), ways=ways, mods=mods,
                esp_y0=esp_y0, wagos=wagos, jacks=jacks, drain_y=drain_y, screw_ys=screw_ys)


VARIANTS = {"single": layout_for(1), "double": layout_for(2)}


def box(x0, y0, z0, dx, dy, dz):
    return Pos(x0, y0, z0) * Box(dx, dy, dz, align=(Align.MIN, Align.MIN, Align.MIN))


def cyl_z(x, y, z0, r, h):
    return Pos(x, y, z0) * Cylinder(r, h, align=(Align.CENTER, Align.CENTER, Align.MIN))


def cyl_x(x0, y, z, r, length):
    return Pos(x0, y, z) * Rot(0, 90, 0) * Cylinder(r, length, align=(Align.CENTER, Align.CENTER, Align.MIN))


class Case:
    def __init__(self, name):
        self.name = name
        self.v = VARIANTS[name]
        self.IN_L, self.IN_W, self.IN_H = self.v["IN"]

    def pillars(self):
        """Lid screw pillars on the outside corners, centre just outside the wall's corner."""
        L, W = self.IN_L, self.IN_W
        o = WALL + 1.0
        return [(-o, -o), (L + o, -o), (-o, W + o), (L + o, W + o)]

    def corner_post(self, x, y, z0, h):
        """Pillar blended into both walls with straight sides: one vertical shape,
        no ledges or overhangs, so it prints cleanly."""
        L, W = self.IN_L, self.IN_W
        sx = -WALL if x < L / 2 else L + WALL - CORNER_RUN
        sy = -WALL if y < W / 2 else W + WALL - CORNER_RUN
        c = Pos(x, y) * Circle(PILLAR_R)
        r = Pos(sx, sy) * Rectangle(CORNER_RUN, CORNER_RUN, align=(Align.MIN, Align.MIN))
        return Pos(0, 0, z0) * extrude(make_hull(c.edges() + r.edges()), h)

    def screw_points(self):
        cx = self.IN_L / 2
        return [(cx + sx * SCREW_DX, y) for sx in (-1, 1) for y in self.v["screw_ys"]]

    def plate_box(self):
        """The plate and its foot sit centred under the box; the plate reaches out to the screws."""
        cy = self.IN_W / 2
        half = max(abs(y - cy) for y in self.v["screw_ys"]) + 6
        return self.IN_L / 2, cy, 2 * SCREW_DX + 12, 2 * half

    def base(self):
        L, W, H, v = self.IN_L, self.IN_W, self.IN_H, self.v
        outer = box(-WALL, -WALL, -FLOOR, L + 2 * WALL, W + 2 * WALL, H + FLOOR)
        for x, y in self.pillars():
            outer = outer + self.corner_post(x, y, -FLOOR, H + FLOOR)
        shell = outer - box(0, 0, 0, L, W, H + 1)
        for x, y in self.pillars():
            shell = shell - cyl_z(x, y, H - PILOT_DEPTH, PILOT_D / 2, PILOT_DEPTH + 1)

        for y, _ in v["jacks"]:
            shell = shell - cyl_x(-WALL - 1, y, JACK_Z, JACK_D / 2, WALL + 2)
        shell = shell - cyl_x(-WALL - 1, v["drain_y"], DRAIN_Z, DRAIN_D / 2, WALL + 2)
        # countersunk holes for the finder shoe mount's screws
        for x, y in self.screw_points():
            shell = shell - cyl_z(x, y, -FLOOR - 1, SCREW_CLR_D / 2, FLOOR + 2)
            shell = shell - Pos(x, y, -CSK_DEPTH) * Cone(SCREW_CLR_D / 2, CSK_D / 2, CSK_DEPTH + 0.01,
                                                          align=(Align.CENTER, Align.CENTER, Align.MIN))

        # buck: a low rail on its inner side, open at both ends for the wires
        shell = shell + box(MOD_X0, BUCK_Y0 + BUCK_T + CLR, 0, MOD_L, RAIL_T, 6)
        # modules: rails each side (neighbours share one)
        for x0, y0 in v["mods"]:
            shell = shell + box(x0, y0 - CLR - RAIL_T, 0, MOD_L, RAIL_T, RAIL_H)
            shell = shell + box(x0, y0 + MOD_W + CLR, 0, MOD_L, RAIL_T, RAIL_H)
        # Wagos: a low stop at the rear end of the pair
        x0, y0, _, _, wl, _ = v["wagos"][0]
        shell = shell + box(x0, y0 - CLR - RAIL_T, 0, 2 * WAGO_T + 1, RAIL_T, RAIL_H)
        # ESP32: two rails under the PCB edges, each with a raised edge outside the PCB,
        # and end stops on the rails
        ey, x1 = v["esp_y0"], ESP_X0 + ESP_L
        lip_h = ESP_RAIL_H + ESP_PCB_T + 1.0
        for ry, ly in ((ey, ey - CLR - ESP_LIP), (ey + ESP_W - ESP_RAIL_W, ey + ESP_W + CLR)):
            shell = shell + box(ESP_X0 + 4, ry, 0, ESP_L - 8, ESP_RAIL_W, ESP_RAIL_H)
            shell = shell + box(ESP_X0 + 4, ly, 0, ESP_L - 8, ESP_LIP, lip_h)
            for ex in (ESP_X0 - CLR - ESP_LIP, x1 + CLR):
                shell = shell + box(ex, ry, 0, ESP_LIP, ESP_RAIL_W, lip_h)

        # sensor hood, open towards the rear, stood off the -Y wall on two fins
        hy1 = -WALL - HOOD_GAP                       # the hood's face towards the box
        hd = HOOD_IN_Y + 2 * HOOD_T
        hh = HOOD_IN_Z + HOOD_T + FLOOR
        hood = box(HOOD_X0, hy1 - hd, -FLOOR, HOOD_L, hd, hh)
        hood = hood - box(HOOD_X0 - 1, hy1 - HOOD_T - HOOD_IN_Y, 0, HOOD_L - HOOD_T + 1, HOOD_IN_Y, HOOD_IN_Z)
        for i in range(3):
            hood = hood - box(HOOD_X0 + 5 + i * 6, hy1 - hd - 1, 4, 3, HOOD_T + 2, HOOD_IN_Z - 8)
        for fx in FIN_X:
            hood = hood + box(HOOD_X0 + fx, hy1, -FLOOR, FIN_T, HOOD_GAP + 0.5, hh)
        shell = shell + hood
        # wire channel: hood → across the gap → through the wall, just past the buck's end
        sx = HOOD_X0 + HOOD_L - HOOD_T - SLOT_W - 1
        shell = shell - box(sx, hy1 - HOOD_T - 0.5, SLOT_Z0, SLOT_W, HOOD_T + HOOD_GAP + WALL + 1.5, SLOT_H)
        return shell

    def lid(self):
        L, W, H = self.IN_L, self.IN_W, self.IN_H
        plate = box(-WALL, -WALL, H, L + 2 * WALL, W + 2 * WALL, LID_T)
        for x, y in self.pillars():
            plate = plate + self.corner_post(x, y, H, LID_T)
        g = LIP_GAP
        ring = (box(g, g, H - LIP_H, L - 2 * g, W - 2 * g, LIP_H)
                - box(g + LIP_W, g + LIP_W, H - LIP_H - 1, L - 2 * (g + LIP_W), W - 2 * (g + LIP_W), LIP_H + 2))
        part = plate + ring
        # presser on the ESP32's antenna end (bare PCB once it's upside down)
        pz = ESP_RAIL_H + ESP_PCB_T + PRESS_GAP
        part = part + cyl_z(ESP_X0 + ESP_L - 6, self.v["esp_y0"] + ESP_W / 2, pz, 3.5, H - pz)
        for x, y in self.pillars():
            part = part - cyl_z(x, y, H - 1, CLEAR_D / 2, LID_T + 2)
        return part

    def mount(self):
        """Finder shoe mount, in place under the floor: plate on top, dovetail foot below."""
        cx, cy, pl, pw = self.plate_box()
        z_top = -FLOOR
        plate = box(cx - pl / 2, cy - pw / 2, z_top - PLATE_T, pl, pw, PLATE_T)
        # dovetail along X: narrow where it meets the plate, widest at the bottom
        from build123d import Polyline, make_face, Plane
        zt, zb = z_top - PLATE_T, z_top - PLATE_T - FOOT_H
        pts = [(cy - FOOT_W_TOP / 2, zt), (cy + FOOT_W_TOP / 2, zt), (cy + FOOT_W_BOT / 2, zb), (cy - FOOT_W_BOT / 2, zb)]
        face = make_face(Polyline(*pts, close=True))
        foot = extrude(Plane.YZ.offset(cx - FOOT_LEN / 2) * face, FOOT_LEN)
        part = plate + foot
        for x, y in self.screw_points():
            part = part - cyl_z(x, y, z_top - PLATE_PILOT_DEPTH, PILOT_D / 2, PLATE_PILOT_DEPTH + 1)
        return part

    def layout(self):
        """Where each stand-in part sits: (x0, y0, z0, dx, dy, dz) and how it lies."""
        v, ey = self.v, self.v["esp_y0"]
        pz = ESP_RAIL_H
        plug_z = pz + ESP_PCB_T + HEADER_H
        return {
            "inside": [self.IN_L, self.IN_W, self.IN_H],
            "outside": list(self.outside()),
            "esp32": [ESP_X0, ey, pz, ESP_L, ESP_W, ESP_PCB_T],
            "shield": [ESP_X0 + ESP_L - 1 - 25.5, ey + ESP_W / 2 - 9, pz - ESP_SHIELD_H, 25.5, 18, ESP_SHIELD_H],
            "plugs": [[ESP_X0 + 3, ey, plug_z, ESP_L - 6, 2.9, PLUG_H + WIRE_BEND],
                      [ESP_X0 + 3, ey + ESP_W - 2.9, plug_z, ESP_L - 6, 2.9, PLUG_H + WIRE_BEND]],
            "mods": [[x0, y0, 0, MOD_L, MOD_W, MOD_H] for x0, y0 in v["mods"]],
            "wagos": [[list(b), "edge_y", v["ways"]] for b in v["wagos"]],
            "buck": [[BUCK_X0, BUCK_Y0, 0, BUCK_L, BUCK_T, BUCK_W], "side"],
            "jacks": [[y, JACK_Z, what] for y, what in v["jacks"]],
            "screws": [list(p) for p in self.screw_points()],
            "sensor": self.sensor_space(),
        }

    def sensor_space(self):
        """The inside of the sensor hood (x0, y0, z0, dx, dy, dz): the SHT31 board stands in it."""
        hy1 = -WALL - HOOD_GAP
        return [HOOD_X0, hy1 - HOOD_T - HOOD_IN_Y, 0, HOOD_L - HOOD_T, HOOD_IN_Y, HOOD_IN_Z]

    def dummies(self):
        lay = self.layout()
        jacks = None
        for y, z, _ in lay["jacks"]:
            j = cyl_x(0, y, z, JACK_BODY_R, JACK_BODY_L)
            jacks = j if jacks is None else jacks + j
        d = {"ESP32": box(*lay["esp32"]) + box(*lay["shield"]),
             "plugs": box(*lay["plugs"][0]) + box(*lay["plugs"][1]),
             "buck": box(*lay["buck"][0]),
             "jacks": jacks}
        for i, m in enumerate(lay["mods"]):
            d[f"M{i + 1}"] = box(*m)
        w = None
        for b, _, _ in lay["wagos"]:
            w = box(*b) if w is None else w + box(*b)
        d["wago"] = w
        return d

    def outside(self):
        """Box size without the corner pillars and hood, then across the pillars, then with the hood."""
        L, W, H = self.IN_L, self.IN_W, self.IN_H
        o = WALL + 1.0 + PILLAR_R
        return (round(L + 2 * WALL, 1), round(W + 2 * WALL, 1), round(H + FLOOR + LID_T, 1),
                round(L + 2 * o, 1), round(W + 2 * o, 1), round(W + 2 * WALL + HOOD_GAP + HOOD_IN_Y + 2 * HOOD_T, 1))


def render(out, title, parts_base, lid_path, dummy_paths, size):
    sys.path.insert(0, str(Path(__file__).parent))
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import render_preview as rp

    def view(name, elev, azim, parts, caption):
        fig = plt.figure(figsize=(9, 8), dpi=120)
        ax = fig.add_subplot(projection="3d", computed_zorder=False)
        for path, colour, alpha in parts:
            rp.add(ax, path, colour, alpha)
        m = max(size) + 15
        ax.set_xlim(-12, m); ax.set_ylim(-12, m); ax.set_zlim(-30, m - 42)
        ax.set_box_aspect((1, 1, 1))
        ax.view_init(elev=elev, azim=azim)
        ax.set_axis_off()
        ax.set_title(f"{title}: {caption}")
        fig.savefig(out / name, bbox_inches="tight")
        plt.close(fig)

    dm = [(p, rp.COLOURS[p.stem.removeprefix("_dummy_")], 1.0) for p in dummy_paths]
    view("preview_fit.png", 40, -60, [(parts_base, "#c8ccd2", 0.3)] + dm,
         "ESP32 upside down (blue), modules (green), Wagos (orange), buck, jacks")
    view("preview_base.png", 30, -55, [(parts_base, "#c8ccd2", 1.0)],
         "base, jacks on the rear wall (left), sensor hood held off the near wall")
    view("preview_lid.png", 30, -60, [(lid_path, "#c8ccd2", 1.0)], "lid, as printed (top face down)")
    view("preview_mount.png", -25, -60, [(parts_base, "#c8ccd2", 1.0), (out / "_mount_in_place.stl", "#d6bcfa", 1.0)],
         "finder shoe mount (purple) under the floor")


def make(name):
    c = Case(name)
    out = OUT_ROOT / name
    out.mkdir(parents=True, exist_ok=True)
    for old in list(out.glob("_dummy_*.stl")) + list(out.glob("*shelf*")) + [out / "preview_floor.png"]:
        old.unlink(missing_ok=True)
    b, l, m = c.base(), c.lid(), c.mount()
    export_step(m, str(out / f"{name}_shoe_mount.step"))
    export_stl(Rot(180, 0, 0) * m, str(out / f"{name}_shoe_mount.stl"))   # plate on the bed
    export_stl(m, str(out / "_mount_in_place.stl"))
    export_step(b, str(out / f"{name}_base.step"))
    export_step(l, str(out / f"{name}_lid.step"))
    export_stl(b, str(out / f"{name}_base.stl"))
    export_stl(Rot(180, 0, 0) * l, str(out / f"{name}_lid.stl"))
    export_stl(l, str(out / "_lid_in_place.stl"))
    d = c.dummies()
    paths = []
    for n, part in d.items():
        p = out / f"_dummy_{n}.stl"
        export_stl(part, str(p))
        paths.append(p)
    (out / "layout.json").write_text(json.dumps(c.layout(), indent=1) + "\n")

    def clashes(solid):
        return [n for n, p in d.items() if (solid & p).volume > 0.5] or "none"

    def overlaps():
        names = list(d)
        return [f"{a}/{b}" for i, a in enumerate(names) for b in names[i + 1:]
                if (d[a] & d[b]).volume > 0.5] or "none"

    o = c.outside()
    print(f"== {name}  (inside {c.IN_L} x {c.IN_W} x {c.IN_H})")
    print("outside: %.1f x %.1f x %.1f mm; %.1f x %.1f across the corner pillars; %.1f across with the hood" % o)
    print("clashes with the base:", clashes(b))
    print("clashes with the lid:", clashes(l))
    print("parts overlapping each other:", overlaps())
    print("lid vs base: %.1f mm3, mount vs base: %.1f mm3" % ((l & b).volume, (m & b).volume))
    inside = b & box(0, 0, 0.01, c.IN_L, c.IN_W, c.IN_H)
    hit = [p for p in c.screw_points() if (inside & cyl_z(p[0], p[1], 0, CSK_D / 2 + 0.5, c.IN_H)).volume > 0.1]
    print("screw heads blocked by rails:", hit or "none")
    under = [n for n, p in d.items() for (x, y) in c.screw_points()
             if (p & cyl_z(x, y, 0, CSK_D / 2, 30)).volume > 0.1]
    print("parts over a screw head (fine, the heads are flush):", sorted(set(under)) or "none")
    title = "One strap" if name == "single" else "Two straps"
    render(out, title, out / f"{name}_base.stl", out / "_lid_in_place.stl", paths, o[:3])
    print("wrote", out)


if __name__ == "__main__":
    for n in (sys.argv[1:] or ["single", "double"]):
        make(n)
