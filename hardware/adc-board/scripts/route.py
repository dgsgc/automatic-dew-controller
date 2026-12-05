"""Step 2: two-layer grid router (A*, 45-degree moves, vias), adapted from the ST-4 board's.

Reads pads.json (pads, hand-drawn power tracks, keep-outs), writes routes.json.
Ground: each SMD ground pad gets a via beside it; the ground fills on both layers do the rest.
Usage: python route.py <dir> [net,net,...]   (needs numpy and scipy)
"""
import heapq, json, math, sys
import numpy as np
from scipy import ndimage

D = sys.argv[1]
G = 0.05                     # grid (mm)
CLEAR = 0.3                  # copper to copper (DRC rule 0.2; the grid needs the margin)
VIA_D, VIA_DRILL = 0.6, 0.3
EDGE = 1.1                   # track centre to board edge (DRC rule 0.5 to the copper)
WIDTH = {"+3V3": 0.4, "+5V_SYS": 0.5, "VBUS": 0.5, "+12V": 0.8, "+5V": 0.8, "SW": 0.8, "VIN_F": 1.0,
         "VSTRAP": 1.0, "STRAP1_N": 1.0, "STRAP2_N": 1.0, "STRAP3_N": 1.0, "GND": 0.4}
DEFAULT_W = 0.25
# the USB-C pins are 0.5 mm apart: thinner tracks and JLCPCB-safe 0.15 mm clearance there
for n in ("USB_DP", "USB_DN", "CC1", "CC2"):
    WIDTH[n] = 0.2
NET_CLEAR = {"USB_DP": 0.22, "USB_DN": 0.22, "CC1": 0.22, "CC2": 0.22}   # DRC rule 0.15 for these

data = json.load(open(f"{D}/pads.json"))
W, H = data["W"], data["H"]
NX, NY = int(round(W / G)) + 1, int(round(H / G)) + 1
ys, xs = np.mgrid[0:NY, 0:NX] * G
LAYERS = ("F", "B")

def disk(r):
    n = int(math.ceil(r / G))
    yy, xx = np.mgrid[-n:n + 1, -n:n + 1] * G
    return (xx ** 2 + yy ** 2) <= r * r + 1e-9

def rect_mask(x0, y0, x1, y1):
    return (xs >= x0 - 1e-9) & (xs <= x1 + 1e-9) & (ys >= y0 - 1e-9) & (ys <= y1 + 1e-9)

net_ids = {"": 0}
def nid(n):
    if n not in net_ids:
        net_ids[n] = len(net_ids)
    return net_ids[n]

copper = {L: np.zeros((NY, NX), np.int16) for L in LAYERS}
hard = {L: np.zeros((NY, NX), bool) for L in LAYERS}
both = np.zeros((NY, NX), bool)          # cells joining the layers (through-hole pads, vias)
reliable = np.zeros((NY, NX), bool)      # cells surely inside copper (bounding boxes overstate round pads)
pads_by_net = {}

for p in data["pads"]:
    if p["npth"] or (p["tht"] and not p["num"]):
        r = max(p["x1"] - p["x0"], p["y1"] - p["y0"]) / 2 + 0.4
        if p["ref"].startswith("H"):
            r = 3.3                      # M3 screw head
        m = ((xs - p["x"]) ** 2 + (ys - p["y"]) ** 2) <= r * r
        for L in LAYERS:
            hard[L] |= m
        continue
    if not p["tht"] and not p["num"]:
        continue                         # paste-only pads
    m = rect_mask(p["x0"], p["y0"], p["x1"], p["y1"])
    a, b = (p["x1"] - p["x0"]) / 2 - 0.05, (p["y1"] - p["y0"]) / 2 - 0.05
    if p.get("shape") in (0, 2):         # circle, oval
        reliable[((xs - p["x"]) / a) ** 2 + ((ys - p["y"]) / b) ** 2 <= 1] = True
    else:
        reliable[rect_mask(p["x0"] + 0.05, p["y0"] + 0.05, p["x1"] - 0.05, p["y1"] - 0.05)] = True
    layers = LAYERS if p["tht"] else (p["layer"],)
    k = nid(p["net"] or f"nc:{p['ref']}.{p['num']}")
    for L in layers:
        copper[L][m & (copper[L] == 0)] = k
    if p["tht"]:
        both |= m
    if p["net"]:
        pads_by_net.setdefault(p["net"], []).append(p)

edge = EDGE
for L in LAYERS:
    hard[L] |= (xs < edge) | (xs > W - edge) | (ys < edge) | (ys > H - edge)
for x0, y0, x1, y1 in data["keepout_top"]:
    hard["F"] |= rect_mask(x0, y0, x1, y1) & (copper["F"] == 0)

routes = {"tracks": [], "vias": []}

def line_mask(pts, w):
    m = np.zeros((NY, NX), bool)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        n = max(int(math.hypot(x1 - x0, y1 - y0) / (G / 2)), 1)
        for t in np.linspace(0, 1, n + 1):
            iy, ix = int(round((y0 + (y1 - y0) * t) / G)), int(round((x0 + (x1 - x0) * t) / G))
            if 0 <= iy < NY and 0 <= ix < NX:
                m[iy, ix] = True
    return ndimage.binary_dilation(m, disk(w / 2))

def add_track(net, L, pts, w):
    k = nid(net)
    m = line_mask(pts, w)
    clash = (copper[L] != 0) & (copper[L] != k) & m
    if clash.any():
        others = {n for n, i in net_ids.items() if i in set(np.unique(copper[L][clash]))}
        print(f"WARNING: {net} track on {L} touches {others} near {pts[0]}")
    copper[L][m & (copper[L] == 0)] = k
    reliable[line_mask(pts, max(w / 2 - 0.1, G) * 2)] = True
    routes["tracks"].append({"net": net, "layer": L, "w": w, "pts": [list(map(float, p)) for p in pts]})

def add_via(net, x, y, d=VIA_D, drill=VIA_DRILL):
    k = nid(net)
    m = ((xs - x) ** 2 + (ys - y) ** 2) <= (d / 2) ** 2
    for L in LAYERS:
        copper[L][m & (copper[L] == 0)] = k
    both[m] = True
    reliable[((xs - x) ** 2 + (ys - y) ** 2) <= (d / 2 - 0.1) ** 2] = True
    routes["vias"].append({"net": net, "x": float(x), "y": float(y), "d": d, "drill": drill})

for t in data["pre"]:
    add_track(t["net"], t["layer"], t["pts"], t["w"])
for v in data["pre_vias"]:
    add_via(v["net"], v["x"], v["y"], v["d"], v["drill"])

def blocked_for(k, r):
    out = {}
    for L in LAYERS:
        foreign = (copper[L] != 0) & (copper[L] != k)
        out[L] = ndimage.binary_dilation(foreign, disk(r)) | hard[L]
    return out

# ---- ground: a via beside every SMD ground pad (fills join them up)
gk = nid("GND")
vblk = blocked_for(gk, VIA_D / 2 + CLEAR + 0.05)
gnd_vias = 0
for p in pads_by_net.get("GND", []):
    if p["tht"]:
        continue
    if p["ref"] == "U1" and p["num"] == "19":
        continue                          # the module's centre pad has its own vias (build.py)
    cx, cy = p["x"], p["y"]
    hw, hh = (p["x1"] - p["x0"]) / 2, (p["y1"] - p["y0"]) / 2
    best = None
    for dist in np.arange(0.3, 2.6, 0.1):
        for a in range(0, 360, 15):
            ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
            # step out from the pad's edge in direction a
            ex = cx + ca * (hw + dist + VIA_D / 2)
            ey = cy + sa * (hh + dist + VIA_D / 2)
            iy, ix = int(round(ey / G)), int(round(ex / G))
            if not (0 <= iy < NY and 0 <= ix < NX):
                continue
            if vblk["F"][iy, ix] or vblk["B"][iy, ix]:
                continue
            # the joining track must not cross foreign copper on the top layer
            tm = line_mask([(cx, cy), (ex, ey)], WIDTH["GND"] + 2 * CLEAR)
            if ((copper["F"] != 0) & (copper["F"] != gk) & tm).any() or (hard["F"] & tm & ~rect_mask(cx - hw, cy - hh, cx + hw, cy + hh)).any():
                continue
            best = (ex, ey)
            break
        if best:
            break
    if not best:
        print("no ground via spot for", p["ref"], p["num"])
        continue
    add_track("GND", "F", [(cx, cy), best], WIDTH["GND"])
    add_via("GND", *best)
    vblk = blocked_for(gk, VIA_D / 2 + CLEAR + 0.05)
    gnd_vias += 1
print("ground vias", gnd_vias)

# ---- connectivity of a net's copper (pads, tracks, vias), joined across layers where through-hole/vias are
def components(k):
    lab = {}
    n0 = 0
    for L in LAYERS:
        l, n = ndimage.label((copper[L] == k) & reliable, structure=np.ones((3, 3)))   # only copper that surely overlaps counts as joined
        lab[L] = np.where(l > 0, l + n0, 0)
        n0 += n
    parent = list(range(n0 + 1))
    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]; a = parent[a]
        return a
    sel = both & (lab["F"] > 0) & (lab["B"] > 0)
    for a, b in zip(lab["F"][sel], lab["B"][sel]):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[ra] = rb
    roots = np.array([find(i) for i in range(n0 + 1)])
    return {L: roots[lab[L]] * (lab[L] > 0) for L in LAYERS}

def astar(k, w, sources, targets, clear=CLEAR):
    blk = blocked_for(k, w / 2 + clear)
    vblk = blocked_for(k, VIA_D / 2 + clear)
    tgt_pts = [(L, *np.argwhere(targets[L]).mean(0)) for L in LAYERS if targets[L].any()]
    def h(iy, ix):
        return min(math.hypot(iy - ty, ix - tx) for _, ty, tx in tgt_pts)
    openh, came, cost = [], {}, {}
    for L in LAYERS:
        pts = np.argwhere(sources[L])
        if len(pts) > 8000:
            pts = pts[:: len(pts) // 8000 + 1]
        for iy, ix in pts:
            s = (L, int(iy), int(ix)); cost[s] = 0; came[s] = None
            heapq.heappush(openh, (h(iy, ix), 0, s))
    moves = [(0, 1, 1), (1, 0, 1), (0, -1, 1), (-1, 0, 1), (1, 1, 1.42), (1, -1, 1.42), (-1, 1, 1.42), (-1, -1, 1.42)]
    seen = 0
    while openh:
        f, g, s = heapq.heappop(openh)
        if g > cost.get(s, 1e18):
            continue
        L, iy, ix = s
        if targets[L][iy, ix]:
            path = []
            while s is not None:
                path.append(s); s = came[s]
            return path[::-1]
        seen += 1
        if seen > 6000000:
            return None
        nb = []
        lc = 1.0 if L == "F" else 1.6          # keep the bottom layer for ground where possible
        for dy, dx, c in moves:
            y2, x2 = iy + dy, ix + dx
            if 0 <= y2 < NY and 0 <= x2 < NX and (not blk[L][y2, x2] or targets[L][y2, x2] or sources[L][y2, x2]):
                nb.append(((L, y2, x2), c * lc))
        L2 = "B" if L == "F" else "F"
        if not vblk["F"][iy, ix] and not vblk["B"][iy, ix]:
            nb.append(((L2, iy, ix), 60))
        for s2, c in nb:
            g2 = g + c
            if g2 < cost.get(s2, 1e18):
                cost[s2] = g2; came[s2] = s
                heapq.heappush(openh, (g2 + h(s2[1], s2[2]), g2, s2))
    return None

def simplify(path):
    segs, vias, cur = [], [], [path[0]]
    for a, b in zip(path, path[1:]):
        if a[0] != b[0]:
            segs.append(cur); vias.append((b[1], b[2])); cur = [b]
        else:
            cur.append(b)
    segs.append(cur)
    out = []
    for s in segs:
        L = s[0][0]
        pts = [(p[2] * G, p[1] * G) for p in s]
        keep = [pts[0]]
        for i in range(1, len(pts) - 1):
            (x0, y0), (x1, y1), (x2, y2) = keep[-1], pts[i], pts[i + 1]
            if abs((x1 - x0) * (y2 - y1) - (y1 - y0) * (x2 - x1)) > 1e-9:
                keep.append(pts[i])
        keep.append(pts[-1])
        if len(keep) >= 2 and keep[0] != keep[-1]:
            out.append((L, keep))
    return out, [(x * G, y * G) for y, x in vias]

def pad_mask(p):
    m = ((xs - p["x"]) ** 2 + (ys - p["y"]) ** 2) <= 0.25 ** 2
    return {L: (m if (p["tht"] or L == p["layer"]) else np.zeros_like(m)) for L in LAYERS}

ORDER = sys.argv[2].split(",") if len(sys.argv) > 2 else []
nets = [n for n in pads_by_net if n != "GND" and len(pads_by_net[n]) > 1]
def span(n):
    ps = pads_by_net[n]
    return sum(math.hypot(p["x"] - ps[0]["x"], p["y"] - ps[0]["y"]) for p in ps)
nets.sort(key=lambda n: span(n))
nets = [n for n in ORDER if n in nets] + [n for n in nets if n not in ORDER]
failed = []
for n in nets:
    k = nid(n)
    w = WIDTH.get(n, DEFAULT_W)
    skip = set()
    for attempt in range(2 * len(pads_by_net[n])):
        comp = components(k)
        ids = []
        for p in pads_by_net[n]:
            L = "F" if (p["tht"] or p["layer"] == "F") else "B"
            iy, ix = int(round(p["y"] / G)), int(round(p["x"] / G))
            ids.append(comp[L][iy, ix])
        if len(set(ids)) <= 1:
            break
        root = ids[0]
        tree = {L: (comp[L] == root) & reliable for L in LAYERS}
        # nearest pad not yet joined
        others = [p for p, i in zip(pads_by_net[n], ids) if i != root and id(p) not in skip]
        if not others:
            break
        tx = np.argwhere(tree["F"] | tree["B"])
        def dist(p):
            return np.min(np.hypot(tx[:, 0] * G - p["y"], tx[:, 1] * G - p["x"]))
        tgt_pad = min(others, key=dist)
        tgt_id = ids[pads_by_net[n].index(tgt_pad)]
        tgt = {L: (comp[L] == tgt_id) & reliable for L in LAYERS}
        path = astar(k, w, tree, tgt, NET_CLEAR.get(n, CLEAR))
        if path is None:
            failed.append(f"{n} -> {tgt_pad['ref']}.{tgt_pad['num']}")
            skip.add(id(tgt_pad))
            continue
        segs, vias = simplify(path)
        for L, pts in segs:
            add_track(n, L, pts, w)
        for (x, y) in vias:
            add_via(n, x, y)
    else:
        comp = components(k)
        left = {comp["F" if (p["tht"] or p["layer"] == "F") else "B"][int(round(p["y"] / G)), int(round(p["x"] / G))] for p in pads_by_net[n]}
        if len(left) > 1:
            failed.append(f"{n}: still in {len(left)} pieces")
json.dump(routes, open(f"{D}/routes.json", "w"), indent=1)
print("nets", len(nets), "tracks", len(routes["tracks"]), "vias", len(routes["vias"]))
print("FAILED:", failed if failed else "none")
