"""Step 4 (KiCad python): check every pad's net against parts.py, then write the JLCPCB BOM and placement files.

Usage: <kicad python> check.py <board.kicad_pcb> <fab dir>
Two models: 12v (R20 fitted) and 5v (R21 fitted). Placement uses each part's body centre (its F.Fab outline)
and KiCad's rotation: check every part in JLCPCB's placement preview before ordering.
"""
import collections, os, sys
import pcbnew
from pcbnew import ToMM

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from parts import PARTS, MODELS, THT, CHANNELS

board = pcbnew.LoadBoard(sys.argv[1])
FAB = sys.argv[2]
os.makedirs(FAB, exist_ok=True)

ok, n = True, 0
def chk(desc, cond):
    global ok, n
    n += 1
    if not cond:
        ok = False
        print("FAIL", desc)

fps = {m.GetReference(): m for m in board.GetFootprints()}
for ref, (lib, name, value, lcsc, padnets) in PARTS.items():
    chk(f"{ref} on the board", ref in fps)
    if ref not in fps:
        continue
    m = fps[ref]
    chk(f"{ref} footprint {name}", m.GetFPID().GetLibItemName() == name)
    for p in m.Pads():
        want = padnets.get(p.GetNumber(), "")
        if p.GetNumber() == "" or (ref == "J5" and p.GetNumber() in ("A8", "B8")):
            continue
        chk(f"{ref}.{p.GetNumber()} net {p.GetNetname()!r} (want {want!r})", p.GetNetname() == want)
    for num in padnets:
        chk(f"{ref} has pad {num}", m.FindPadByNumber(num) is not None)

# circuit sanity: things that would hurt if a net were swapped in parts.py
net = lambda r, p: fps[r].FindPadByNumber(str(p)).GetNetname()
chk("Q1 drain from the fuse, source to +12V", net("Q1", 5) == "VIN_F" and net("Q1", 1) == "+12V" and net("Q1", 4) == "Q1_G")
chk("Q1 gate pulled to ground", {net("R1", 1), net("R1", 2)} == {"Q1_G", "GND"})
chk("buck input and enable on +12V", net("U2", 3) == net("U2", 5) == "+12V")
chk("buck feedback 75k/10k", {net("R2", 1), net("R2", 2)} == {"+5V", "FB"} and {net("R3", 1), net("R3", 2)} == {"FB", "GND"})
chk("strap supply links", net("R20", 2) == net("R21", 2) == "VSTRAP" and net("R20", 1) == "+12V" and net("R21", 1) == "+5V")
chk("module 3V3 and ground", net("U1", 1) == "+3V3" and net("U1", 9) == "GND")
for n_, j, q, rg, rpd, dfly, led, rled in CHANNELS:
    chk(f"CH{n_}: jack centre on VSTRAP, sleeve to the FET drain", net(j, 1) == "VSTRAP" and net(j, 2) == net(q, 3) == f"STRAP{n_}_N")
    chk(f"CH{n_}: FET source grounded", net(q, 2) == "GND")
    chk(f"CH{n_}: flyback cathode on VSTRAP", net(dfly, 1) == "VSTRAP" and net(dfly, 2) == f"STRAP{n_}_N")
chk("input sense 75k/10k with filter", {net("R24", 1), net("R24", 2)} == {"+12V", "VSENSE"} and {net("R25", 1), net("R25", 2)} == {"VSENSE", "GND"} and {net("C15", 1), net("C15", 2)} == {"VSENSE", "GND"})
gpio = {"OUT1": 18, "OUT2": 5, "VSENSE": 17, "PROBE1": 15, "PROBE2": 3, "SDA": 7, "SCL": 8, "USB_DN": 13, "USB_DP": 14}
for s, padno in gpio.items():
    chk(f"{s} on module pad {padno}", net("U1", padno) == s)
print(n, "checks:", "ALL OK" if ok else "PROBLEMS")

# ---- JLCPCB files
def body_centre(m):
    xs, ys = [], []
    for g in m.GraphicalItems():
        if g.GetLayer() == pcbnew.F_Fab and isinstance(g, pcbnew.PCB_SHAPE):
            bb = g.GetBoundingBox()
            xs += [ToMM(bb.GetLeft()), ToMM(bb.GetRight())]; ys += [ToMM(bb.GetTop()), ToMM(bb.GetBottom())]
    if not xs:
        return ToMM(m.GetPosition().x), ToMM(m.GetPosition().y)
    return (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2

# JLCPCB's model of the DC-005 jack (C381116) sits 3.3 mm further towards the opening and 2.4 mm further from
# pin 3 than KiCad's outline centre (measured in their 2D preview, 4 Dec): move the placement back by that.
def jack_fix(m, x, y):
    p = {n: m.FindPadByNumber(n).GetPosition() for n in ("1", "2", "3")}
    p = {n: (ToMM(v.x), ToMM(v.y)) for n, v in p.items()}
    ux, uy = p["1"][0] - p["2"][0], p["1"][1] - p["2"][1]          # towards the back (pin 2 -> pin 1)
    L = (ux * ux + uy * uy) ** 0.5; ux, uy = ux / L, uy / L
    mx, my = (p["1"][0] + p["2"][0]) / 2, (p["1"][1] + p["2"][1]) / 2
    vx, vy = p["3"][0] - mx, p["3"][1] - my                         # towards pin 3
    L = (vx * vx + vy * vy) ** 0.5; vx, vy = vx / L, vy / L
    return x + 3.3 * ux + 2.4 * vx, y + 3.3 * uy + 2.4 * vy

PKG = {"R_0603_1608Metric": "0603", "C_0603_1608Metric": "0603", "C_0805_2012Metric": "0805",
       "C_1206_3216Metric": "1206", "R_2512_6332Metric": "2512", "LED_0603_1608Metric": "0603", "D_SOD-123": "SOD-123"}
for model, refs in MODELS.items():
    for full in (True, False):
        use = [r for r in refs if full or r not in THT]
        tag = f"{model}" + ("-full" if full else "")
        # one line per LCSC part (JLCPCB flags the same part on two lines), comments joined
        groups, values = collections.OrderedDict(), {}
        for r in sorted(use, key=lambda r: (r.rstrip("0123456789"), int(r[len(r.rstrip("0123456789")):]))):
            lib, name, value, lcsc, _ = PARTS[r]
            k = (PKG.get(name, name), lcsc)
            groups.setdefault(k, []).append(r)
            if value not in values.setdefault(k, []):
                values[k].append(value)
        with open(f"{FAB}/adc-board-{tag}-bom.csv", "w", newline="") as f:
            f.write("Comment,Designator,Footprint,LCSC Part #\r\n")
            for (pkg, lcsc), rs in groups.items():
                f.write(f"\"{' / '.join(values[(pkg, lcsc)])}\",\"{','.join(rs)}\",\"{pkg}\",{lcsc}\r\n")
        with open(f"{FAB}/adc-board-{tag}-cpl.csv", "w", newline="") as f:
            f.write("Designator,Mid X,Mid Y,Rotation,Layer\r\n")
            for r in use:
                x, y = body_centre(fps[r])
                if PARTS[r][1] == "BarrelJack_Horizontal":
                    x, y = jack_fix(fps[r], x, y)
                if r == "U1":   # JLCPCB's WROOM-02 model sits 3.1 mm towards the antenna (2D preview, 4 Dec)
                    assert fps[r].GetOrientationDegrees() % 360 == 0
                    y += 3.1
                rot = fps[r].GetOrientationDegrees() % 360
                if r == "J5":   # JLCPCB's TYPE-C-31-M-12 model sits 1.45 mm towards the board edge (2D preview, 4 Dec)
                    assert rot == 180
                    y += 1.45
                if PARTS[r][1].startswith("JST_"):   # JLCPCB's JST XH/PH models are centred on their pins, not the
                    ps = [p.GetPosition() for p in fps[r].Pads()]   # body (2D preview, 4 Dec)
                    x = sum(ToMM(v.x) for v in ps) / len(ps); y = sum(ToMM(v.y) for v in ps) / len(ps)
                f.write(f"{r},{x:.2f},{-y:.2f},{rot:.0f},Top\r\n")
print("wrote BOM and placement files for", ", ".join(MODELS), "(full and SMD-only)")
