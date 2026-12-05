"""Step 1 (KiCad python): outline, footprints, nets, power tracks. Writes base.kicad_pcb and pads.json.

Usage: <kicad python> build.py <out dir>
"""
import json, os, sys
import pcbnew
from pcbnew import VECTOR2I, FromMM, ToMM

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from parts import PARTS, CHANNELS

OUT = sys.argv[1]
FP = os.environ.get("KICAD_FOOTPRINTS", "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints")
W, H, R = 64.0, 56.0, 2.0
HOLES = [(3.5, 11.0), (60.5, 17.0), (3.5, 35.0), (60.5, 29.0)]   # M3
JACK_X = [41.0, 54.0]              # output jacks along the bottom edge, opening down

board = pcbnew.BOARD()
board.GetDesignSettings().SetCopperLayerCount(2)

def P(x, y):
    return VECTOR2I(FromMM(x), FromMM(y))

def edge_line(a, b):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(P(*a)); s.SetEnd(P(*b)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1)); board.Add(s)

def edge_arc(c, start, angle):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetCenter(P(*c)); s.SetStart(P(*start)); s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(angle, pcbnew.DEGREES_T))
    s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1)); board.Add(s)

edge_line((R, 0), (W - R, 0)); edge_line((W, R), (W, H - R)); edge_line((W - R, H), (R, H)); edge_line((0, H - R), (0, R))
edge_arc((W - R, R), (W - R, 0), 90); edge_arc((W - R, H - R), (W, H - R), 90)
edge_arc((R, H - R), (R, H), 90); edge_arc((R, R), (0, R), 90)

nets = {}
def net(name):
    if name not in nets:
        n = pcbnew.NETINFO_ITEM(board, name); board.Add(n); nets[name] = n
    return nets[name]

fps = {}
def place(ref, x, y, rot=0.0):
    lib, name, value, lcsc, padnets = PARTS[ref]
    m = pcbnew.FootprintLoad(f"{FP}/{lib}.pretty", name)
    assert m is not None, (lib, name)
    m.SetReference(ref); m.SetValue(value)
    board.Add(m)
    m.SetOrientationDegrees(rot)
    m.SetPosition(P(x, y))
    for p in m.Pads():
        if p.GetNumber() in padnets:
            p.SetNet(net(padnets[p.GetNumber()]))
    fps[ref] = m
    return m

def pad(ref, num):
    """Centre of a pad (the first one with that number)."""
    p = fps[ref].FindPadByNumber(str(num)).GetPosition()
    return (round(ToMM(p.x), 3), round(ToMM(p.y), 3))

def move_pad_to(ref, num, x, y):
    """Shift a footprint so the given pad lands on (x, y)."""
    px, py = pad(ref, num)
    m = fps[ref]
    m.SetPosition(P(ToMM(m.GetPosition().x) + x - px, ToMM(m.GetPosition().y) + y - py))

# ---- ESP32-C3 module at the top, antenna past the board edge (nothing under it)
place("U1", 24.0, 7.6, 0)
U1_BODY = (14.6, 0.0, 33.4, 14.6)       # keep top-layer tracks out from under the module
# KiCad's footprint has 0.2 mm via holes in the centre pad (JLCPCB's standard minimum is 0.3 mm): widen them.
# Its courtyard includes the antenna keep-out drawing; move that to a comments layer and use the module body.
for p in fps["U1"].Pads():
    if p.GetNumber() == "19" and p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
        p.SetDrillSize(VECTOR2I(FromMM(0.3), FromMM(0.3)))
for g in fps["U1"].GraphicalItems():
    if g.GetLayer() == pcbnew.F_CrtYd:
        g.SetLayer(pcbnew.Cmts_User)
cy = pcbnew.PCB_SHAPE(fps["U1"]); cy.SetShape(pcbnew.SHAPE_T_RECT)
cy.SetStart(P(24.0 - 9.5, 7.6 - 13.6)); cy.SetEnd(P(24.0 + 9.5, 7.6 + 7.4))
cy.SetLayer(pcbnew.F_CrtYd); cy.SetWidth(FromMM(0.05)); fps["U1"].Add(cy)

def place_oriented(ref, x, y, want):
    """Try the four rotations; keep the first where want(pads) is true. Then (x, y) is the footprint origin."""
    for rot in (0, 90, 180, 270):
        m = place(ref, x, y, rot)
        if want():
            return m
        board.Remove(m)
    raise SystemExit(f"no rotation of {ref} fits")

# ---- jacks. KiCad's BarrelJack_Horizontal: pad 1 (centre pin) at the back, pad 2 (sleeve) 6 mm towards the
# opening, pad 3 (switch, unused) to one side; the opening is 13.7 mm in front of pad 1.
place("J1", 13.7, 48.0, 0)                        # 12 V in, opening at the left edge
assert pad("J1", 2)[0] < pad("J1", 1)[0]
JACK_Y = H - 13.7
for x, (n, j, *_r) in zip(JACK_X, CHANNELS):
    place_oriented(j, 0, 0, lambda j=j: pad(j, 2)[1] > pad(j, 1)[1] + 5)
    move_pad_to(j, 1, x, JACK_Y)
    assert pad(j, 3)[0] > x, "drain is routed down the left of each jack; pad 3 must be on the right"

# ---- input: jack, PTC fuse, reverse-polarity P-FET , bulk capacitors
place_oriented("F1", 21.0, 52.2, lambda: pad("F1", 1)[0] < pad("F1", 2)[0])        # jack side on the left
# pins 5-8 (drain, VIN_F) along the bottom facing the fuse, pins 1-3 (source, +12V) on top, gate (4) top left
place_oriented("Q1", 26.5, 45.2, lambda: abs(pad("Q1", 4)[1] - pad("Q1", 1)[1]) < 0.1 and pad("Q1", 5)[1] > pad("Q1", 1)[1] + 3)
assert pad("Q1", 4)[0] < pad("Q1", 1)[0]                                           # gate at the top left
place_oriented("R1", pad("Q1", 4)[0], pad("Q1", 4)[1] - 2.8, lambda: pad("R1", 1)[1] > pad("R1", 2)[1])  # gate below, GND above
place_oriented("C1", 31.8, 46.0, lambda: pad("C1", 1)[0] < pad("C1", 2)[0])
place_oriented("C2", 31.8, 48.4, lambda: pad("C2", 1)[0] < pad("C2", 2)[0])

# ---- strap supply links (fit one) and the VSTRAP bus
place_oriented("R20", 29.5, 39.0, lambda: pad("R20", 1)[0] < pad("R20", 2)[0])   # +12V left, VSTRAP right
place_oriented("R21", 32.0, 26.0, lambda: pad("R21", 1)[1] < pad("R21", 2)[1])   # +5V top, VSTRAP bottom

# ---- 5 V buck. LMR51430 pins: left column GND, SW, VIN; right column CB, EN, FB.
place("U2", 24.0, 31.0, 0)
place_oriented("L1", 18.0, 23.8, lambda: pad("L1", 1)[1] > pad("L1", 2)[1])       # SW pad at the bottom
place_oriented("C5", 24.0, 28.4, lambda: pad("C5", 2)[0] < pad("C5", 1)[0])       # SW pad left, CB pad right
place_oriented("C4", 23.2, 33.9, lambda: pad("C4", 1)[0] < pad("C4", 2)[0])       # +12V left, GND right
place_oriented("C3", 23.0, 36.2, lambda: pad("C3", 1)[0] < pad("C3", 2)[0])
place_oriented("R2", 27.6, 28.4, lambda: pad("R2", 1)[1] < pad("R2", 2)[1])       # +5V top, FB bottom
place_oriented("R3", 27.6, 32.6, lambda: pad("R3", 1)[1] < pad("R3", 2)[1])       # FB top, GND bottom
place_oriented("C6", 24.6, 19.5, lambda: pad("C6", 1)[1] < pad("C6", 2)[1])       # +5V top, GND bottom
place_oriented("C7", 27.2, 19.5, lambda: pad("C7", 1)[1] < pad("C7", 2)[1])

# ---- logic supply (buck or USB through diodes, then 3.3 V) and power LED, left column
place("D1", 11.0, 28.5, 180)
place("D2", 11.0, 25.8, 180)
place("C8", 8.9, 22.0, 90)
place("U3", 11.8, 20.5, 90)
place("C9", 11.0, 16.6, 0)
place("D9", 11.5, 31.5, 0)
place("R23", 11.5, 33.2, 0)
place("SW1", 4.8, 19.0, 90)                       # RESET
place("SW2", 4.8, 27.6, 90)                       # BOOT

# ---- sensor connector at the top left, module support beside the module's left pads
place("J6", 3.0, 3.5, 0)
place("C10", 12.0, 8.9, 0)
place("R4", 12.0, 10.6, 0)
place("C11", 12.0, 12.3, 0)
place("R8", 8.6, 8.9, 0)
place("R9", 8.6, 10.6, 0)
place("C12", 8.6, 12.3, 0)

# ---- USB-C at the top edge, opening up
place_oriented("J5", 45.0, 4.0, lambda: pad("J5", "A1")[1] > 7.0 and pad("J5", "B1")[1] > 7.0)
place("R6", 50.0, 11.2, 90)                      # CC1 (pin A5, right of centre)
place("R7", 40.0, 11.2, 90)                      # CC2 (pin B5, left of centre)
place("R5", 36.0, 5.0, 90)
# input voltage sense beside the module's right pads (IO1 is pad 17): VSENSE pads on the left
place_oriented("R25", 36.6, 14.2, lambda: pad("R25", 1)[0] < pad("R25", 2)[0])
place_oriented("C15", 36.6, 15.9, lambda: pad("C15", 1)[0] < pad("C15", 2)[0])
place_oriented("R24", 36.6, 17.6, lambda: pad("R24", 2)[0] < pad("R24", 1)[0])

# ---- probe connectors at the top right
place("J7", 52.7, 4.6, 90)                      # turned so both fit beside the USB socket
place("J8", 58.4, 4.6, 90)
place("R10", 55.0, 8.8, 0)
place("C13", 55.0, 10.5, 0)
place("R11", 61.0, 8.8, 0)
place("C14", 61.0, 10.5, 0)

# ---- channels: FET above each jack, drain running down the jack's left side to the sleeve pad
DRAIN_X = {}
for x, (n, j, q, rg, rpd, dfly, led, rled) in zip(JACK_X, CHANNELS):
    dx = x - 3.3
    DRAIN_X[n] = dx
    place_oriented(q, 0, 0, lambda q=q: pad(q, 3)[1] > pad(q, 1)[1] + 0.5 and pad(q, 1)[0] > pad(q, 2)[0])
    move_pad_to(q, 3, dx, 35.2)                       # drain at the bottom, gate top-right, source top-left
    place_oriented(dfly, 0, 0, lambda d=dfly: pad(d, 1)[0] > pad(d, 2)[0])
    move_pad_to(dfly, 1, x, 38.4)                     # cathode straight above the jack's centre pin
    place(rg, x + 0.4, 31.6, 0)
    place(rpd, x + 0.4, 33.3, 0)
    place(led, x + 0.4, 27.6, 0)
    place(rled, x + 0.4, 29.3, 0)

# ---- mounting holes (M3)
for i, (x, y) in enumerate(HOLES):
    m = pcbnew.FootprintLoad(f"{FP}/MountingHole.pretty", "MountingHole_3.2mm_M3")
    m.SetReference(f"H{i + 1}"); m.SetValue("M3"); m.Reference().SetVisible(False)
    board.Add(m); m.SetPosition(P(x, y)); fps[f"H{i + 1}"] = m

# ---- power tracks drawn by hand (the router fills in the rest): (net, layer, width, points)
PRE, PRE_VIAS = [], []
def T(netname, w, *pts, layer="F"):
    PRE.append({"net": netname, "layer": layer, "w": w, "pts": [list(p) for p in pts]})
def V(netname, x, y, d=1.0, drill=0.5):
    PRE_VIAS.append({"net": netname, "x": x, "y": y, "d": d, "drill": drill})

j1, f1a, f1b = pad("J1", 1), pad("F1", 1), pad("F1", 2)
T("VIN_RAW", 2.5, j1, (j1[0] + 1.9, j1[1]), (f1a[0], j1[1] + 1.9 + (f1a[0] - j1[0] - 1.9) - 2.0), f1a)
q = {k: pad("Q1", k) for k in range(1, 9)}
T("VIN_F", 2.0, f1b, (f1b[0], q[5][1] + 0.75))
T("VIN_F", 1.0, (q[5][0], q[5][1] + 0.75), (q[8][0], q[8][1] + 0.75))
T("+12V", 1.0, (q[3][0], q[3][1] - 0.75), (q[1][0], q[1][1] - 0.75))
r20a, r20b = pad("R20", 1), pad("R20", 2)
T("+12V", 1.2, (r20a[0], q[3][1] - 0.75), r20a)
c1, c2 = pad("C1", 1), pad("C2", 1)
T("+12V", 1.0, (q[1][0], q[1][1] - 0.75), (c1[0] - 0.7, q[1][1] + 0.45), (c1[0] - 0.7, c2[1]), c2)
T("+12V", 1.0, (c1[0] - 0.7, c1[1]), c1)
# VSTRAP: R21 (5 V link) down to R20 (12 V link), then through vias to a bus on the bottom joining the jacks' centre pins
r21b = pad("R21", 2)
T("VSTRAP", 2.0, r21b, (r20b[0], r21b[1] + 1.0), r20b)
BUS_Y = 41.25
T("VSTRAP", 2.0, r20b, (r20b[0], BUS_Y), (34.9, BUS_Y))
for vx in (33.6, 34.9):
    for vy in (BUS_Y - 0.65, BUS_Y + 0.65):
        V("VSTRAP", vx, vy)
T("VSTRAP", 2.0, (33.6, BUS_Y), (pad(CHANNELS[-1][1], 1)[0], BUS_Y), layer="B")
for x, (n, j, q_, rg, rpd, dfly, led, rled) in zip(JACK_X, CHANNELS):
    T("VSTRAP", 1.0, pad(dfly, 1), pad(j, 1))
    d = pad(q_, 3)
    T(f"STRAP{n}_N", 1.5, d, (d[0], pad(j, 2)[1]), pad(j, 2))
# USB-C ground pins to the shell's through-hole pegs (the ground fill can't reach between the pins)
for a, sh in (("A1", (49.32, 7.13)), ("A12", (40.68, 7.13))):
    T("GND", 0.3, pad("J5", a), sh)
# USB-C 5 V pins (one each side of the data pins): joined on the bottom layer just below the connector
for a in ("A9", "A4"):
    x_, y_ = pad("J5", a)
    T("VBUS", 0.5, (x_, y_), (x_, y_ + 1.6))
    V("VBUS", x_, y_ + 1.6, 0.6, 0.3)
T("VBUS", 0.5, (pad("J5", "A9")[0], pad("J5", "A9")[1] + 1.6), (pad("J5", "A4")[0], pad("J5", "A4")[1] + 1.6), layer="B")
# CC2 (pin B5) is boxed in by the 5 V pins' vias: a stub straight down past them
x_, y_ = pad("J5", "B5")
T("CC2", 0.2, (x_, y_), (x_, y_ + 3.0))
# switch node and 5 V output
sw, l1a, l1b = pad("U2", 2), pad("L1", 1), pad("L1", 2)
T("SW", 0.8, sw, (sw[0] - 1.3, sw[1]))
T("SW", 1.0, (sw[0] - 1.3, sw[1]), (sw[0] - 1.9, sw[1] - 0.6), (sw[0] - 1.9, l1a[1] + 0.6))
r21a = pad("R21", 1)
T("+5V", 1.5, (l1b[0] + 3.0, l1b[1] - 0.8), (l1b[0] + 4.6, 17.6), (r21a[0], 17.6), r21a)

# ---- silkscreen labels (finish.py draws them)
LABELS = []
def L(s, x, y, size=1.0, back=False, rot=0, bold=False):
    LABELS.append({"s": s, "x": x, "y": y, "size": size, "back": back, "rot": rot, "bold": bold})
L("12V IN", 7.0, 41.6, 1.0, bold=True)
for x, (n, j, *_r) in zip(JACK_X, CHANNELS):
    L(f"CH{n}", x + 0.4, 25.6, 0.9, bold=True)
    L(f"OUT{n}", x, 51.5, 1.2, back=True, bold=True)
L("12V straps", pad("R20", 1)[0] + 3.0, 36.6, 0.8)
L("5V", pad("R21", 1)[0] + 2.6, 26.0, 0.8, rot=90)
L("SENSOR", 7.0, 7.4, 0.8)
L("3V3 GND SCL SDA", 6.7, 6.5, 0.8, back=True)
L("RESET", 4.8, 19.0, 0.9, back=True, rot=90)
L("BOOT", 4.8, 27.6, 0.9, back=True, rot=90)
L("PROBE 1", 52.7, 7.4, 0.8, back=True)
L("PROBE 2", 58.4, 7.4, 0.8, back=True)
L("ADC board v0.3", W / 2, 18.5, 1.3, back=True, bold=True)
L("Fit ONE strap link: R20 = 12V straps, R21 = 5V straps", W / 2, 21.0, 0.9, back=True)
L("Straps: jack centre +, sleeve switched. 12V in: centre +", W / 2, 23.0, 0.9, back=True)

pcbnew.SaveBoard(f"{OUT}/base.kicad_pcb", board)

# ---- report
out = []
for m in board.GetFootprints():
    for p in m.Pads():
        bbx = p.GetBoundingBox()
        out.append({"ref": m.GetReference(), "num": p.GetNumber(), "net": p.GetNetname(),
                    "x": ToMM(p.GetPosition().x), "y": ToMM(p.GetPosition().y),
                    "x0": ToMM(bbx.GetLeft()), "y0": ToMM(bbx.GetTop()), "x1": ToMM(bbx.GetRight()), "y1": ToMM(bbx.GetBottom()),
                    "tht": p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH),
                    "npth": p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH,
                    "drill": ToMM(p.GetDrillSize().x) if p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH) else 0,
                    "layer": "F", "shape": int(p.GetShape(pcbnew.F_Cu))})
court = {}
for ref, m in fps.items():
    if ref == "U1":
        court[ref] = list(U1_BODY); continue
    c = m.GetCourtyard(pcbnew.F_CrtYd)
    bb = c.BBox() if c.OutlineCount() else m.GetBoundingBox(False)
    court[ref] = [ToMM(bb.GetLeft()), ToMM(bb.GetTop()), ToMM(bb.GetRight()), ToMM(bb.GetBottom())]
json.dump({"pads": out, "court": court, "holes": HOLES, "W": W, "H": H, "pre": PRE, "pre_vias": PRE_VIAS,
           "keepout_top": [list(U1_BODY)], "labels": LABELS}, open(f"{OUT}/pads.json", "w"), indent=1)

# courtyard overlaps and parts off the board (the module's antenna is meant to hang over the top edge)
refs = sorted(court)
for i, a in enumerate(refs):
    A = court[a]
    if a != "U1" and (A[0] < -0.01 or A[1] < -0.01 or A[2] > W + 0.01 or A[3] > H + 0.01):
        if not a.startswith("J"):
            print("OFF BOARD", a, [round(v, 2) for v in A])
    for b in refs[i + 1:]:
        B = court[b]
        if A[0] < B[2] and B[0] < A[2] and A[1] < B[3] and B[1] < A[3]:
            print("OVERLAP", a, b)
print("pads", len(out))
