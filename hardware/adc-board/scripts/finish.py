"""Step 3 (KiCad python): tracks, vias, ground fills, stitching, labels; saves the finished board.

Usage: <kicad python> finish.py <dir> <out.kicad_pcb>
"""
import json, math, sys
import pcbnew
from pcbnew import VECTOR2I, FromMM, ToMM

D, OUTPCB = sys.argv[1], sys.argv[2]
board = pcbnew.LoadBoard(f"{D}/base.kicad_pcb")
routes = json.load(open(f"{D}/routes.json"))
data = json.load(open(f"{D}/pads.json"))
W, H = data["W"], data["H"]

ds = board.GetDesignSettings()
ds.m_TrackMinWidth = FromMM(0.2); ds.m_MinClearance = FromMM(0.15)
ds.m_ViasMinSize = FromMM(0.6); ds.m_MinThroughDrill = FromMM(0.3)
ds.m_CopperEdgeClearance = FromMM(0.3)

def P(x, y):
    return VECTOR2I(FromMM(x), FromMM(y))

LAY = {"F": pcbnew.F_Cu, "B": pcbnew.B_Cu}
for t in routes["tracks"]:
    net = board.FindNet(t["net"])
    for a, b in zip(t["pts"], t["pts"][1:]):
        tr = pcbnew.PCB_TRACK(board)
        tr.SetStart(P(*a)); tr.SetEnd(P(*b)); tr.SetWidth(FromMM(t["w"]))
        tr.SetLayer(LAY[t["layer"]]); tr.SetNet(net); board.Add(tr)
for v in routes["vias"]:
    via = pcbnew.PCB_VIA(board)
    via.SetPosition(P(v["x"], v["y"])); via.SetWidth(FromMM(v["d"])); via.SetDrill(FromMM(v["drill"]))
    via.SetNet(board.FindNet(v["net"])); board.Add(via)

# ---- ground fills, both layers, pads joined solid
for layer in (pcbnew.B_Cu, pcbnew.F_Cu):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer); z.SetNet(board.FindNet("GND"))
    z.SetLocalClearance(FromMM(0.3)); z.SetMinThickness(FromMM(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    ol = z.Outline(); ol.NewOutline()
    for x, y in ((0.3, 0.3), (W - 0.3, 0.3), (W - 0.3, H - 0.3), (0.3, H - 0.3)):
        ol.Append(FromMM(x), FromMM(y))
    board.Add(z)
pcbnew.ZONE_FILLER(board).Fill(board.Zones())

# ---- stitching vias wherever both fills are solid, so the pieces join up
zones = {zz.GetLayer(): zz for zz in board.Zones()}
pad_xy = [(ToMM(p.GetPosition().x), ToMM(p.GetPosition().y)) for m in board.GetFootprints() for p in m.Pads()]
via_xy = [(v["x"], v["y"]) for v in routes["vias"]]
def solid(x, y, r=0.8):
    if any((x - px) ** 2 + (y - py) ** 2 < 2.0 ** 2 for px, py in pad_xy):
        return False
    if any((x - px) ** 2 + (y - py) ** 2 < 1.5 ** 2 for px, py in via_xy):
        return False
    for L, zz in zones.items():
        polys = zz.GetFilledPolysList(L)
        for a in range(0, 360, 45):
            if not polys.Contains(P(x + r * math.cos(math.radians(a)), y + r * math.sin(math.radians(a)))):
                return False
        if not polys.Contains(P(x, y)):
            return False
    return True
n = 0
y = 1.5
while y < H - 1.0:
    x = 1.5
    while x < W - 1.0:
        if solid(x, y):
            via = pcbnew.PCB_VIA(board)
            via.SetPosition(P(x, y)); via.SetWidth(FromMM(0.6)); via.SetDrill(FromMM(0.3))
            via.SetNet(board.FindNet("GND")); board.Add(via); n += 1
            via_xy.append((x, y))
        x += 4.0
    y += 4.0
print("stitching vias", n)
pcbnew.ZONE_FILLER(board).Fill(board.Zones())

# ---- labels
def text(s, x, y, size=1.0, layer=pcbnew.F_SilkS, rot=0, bold=False, justify=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(s); t.SetPosition(P(x, y)); t.SetLayer(layer)
    t.SetTextSize(VECTOR2I(FromMM(size), FromMM(size))); t.SetTextThickness(FromMM(size * (0.2 if bold else 0.15)))
    if rot:
        t.SetTextAngleDegrees(rot)
    if justify:
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT if justify < 0 else pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    board.Add(t)

for lbl in data.get("labels", []):
    text(lbl["s"], lbl["x"], lbl["y"], lbl.get("size", 1.0), pcbnew.B_SilkS if lbl.get("back") else pcbnew.F_SilkS,
         lbl.get("rot", 0), lbl.get("bold", False), lbl.get("justify", 0))

pcbnew.SaveBoard(OUTPCB, board)
print("saved", OUTPCB)
