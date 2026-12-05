#!/usr/bin/env python3
"""Wiring diagrams for the build guide: one per board, channel count and strap type.

Run:  python3 diagram/make_guide_diagrams.py
Writes docs/guide/img/wiring-<board>-<n>ch-<strap>.svg and wiring.json (the
wire lists, which the guide web page also shows as tick-off tables).

Power connections are drawn as short stubs ending in a flag that names the
Wago they go into, so nothing crosses; signal wires and strap leads are drawn
end to end. Every wire is numbered. Before writing, each variant is checked:
every part pin has a wire, 3.3V and GPIO pins never meet 5V or 12V, a strap's
negative goes only to its module's LOAD, every module's + is on 12V (the
LR7843 drives its MOSFET gate from +, so 5V leaves it half on), and the 5V
buck isn't asked for more than it can give.
Standard library only.
"""
from pathlib import Path
import json
import sys

OUT = Path(__file__).resolve().parent.parent / "docs" / "guide" / "img"

BOARDS = {
    "devkit": {"title": "original ESP32", "vin": "VIN or 5V", "sda": 21, "scl": 22,
               "out": [25, 26, 27], "amps": 0.25},
    "c3": {"title": "ESP32-C3", "vin": "5V", "sda": 8, "scl": 9,
           "out": [0, 1, 10], "amps": 0.15},
    "s3": {"title": "ESP32-S3", "vin": "5V", "sda": 8, "scl": 9,
           "out": [4, 5, 6], "amps": 0.25},
    "s2": {"title": "ESP32-S2", "vin": "5V or VBUS", "sda": 8, "scl": 9,
           "out": [4, 5, 6], "amps": 0.2},
}
BUCK_AMPS = 5.0
USB_STRAP_AMPS = 2.0
CH_NAMES = ["CH1", "CH2", "CH3"]

COLOURS = {"12V": "#d62728", "GND": "#1a1a1a", "5V": "#f28e2b", "3V3": "#d4a000",
           "SDA": "#1f6fd1", "SCL": "#2ca02c", "PWM": "#8a3ffc", "LOAD": "#8c564b"}
FLAG = {"12V": ("#d62728", "#fff"), "GND": ("#1a1a1a", "#fff"), "5V": ("#f28e2b", "#1a0c02")}


def variants():
    for board in BOARDS:
        for strap in ("12v", "usb"):
            for n in (1, 2):      # the guide covers 1 and 2 channels (the firmware still allows 3)
                yield board, n, strap


# ------------------------------------------------------------------ model
class Diagram:
    def __init__(self, board, n, strap):
        self.board, self.n, self.strap = board, n, strap
        self.b = BOARDS[board]
        self.pins = {}            # name -> (x, y)
        self.wires = []           # dicts: num, net, a, b(pin or flag), path, text
        self.svg = []

    def pin(self, name, x, y):
        self.pins[name] = (x, y)
        return (x, y)

    def wire(self, net, a, b, text, corners=()):
        """a: pin name. b: pin name, or ('flag', wago, (x, y))."""
        pa = self.pins[a]
        pb = self.pins[b] if isinstance(b, str) else b[2]
        self.wires.append({"num": len(self.wires) + 1, "net": net, "a": a, "b": b,
                           "path": [pa, *corners, pb], "text": text})


def build(board, n, strap):
    d = Diagram(board, n, strap)
    b = d.b
    usb = strap == "usb"
    row_h = 175
    top = 300                                  # first module row
    esp_x0, esp_x1 = 360, 590
    esp_y0, esp_y1 = 250, max(top + (n - 1) * row_h + 120, 560)
    mod_x0 = 720

    # --- pins
    d.pin("JACK.+", 120, 120); d.pin("JACK.-", 120, 170)
    d.pin("BUCK.IN+", 400, 120); d.pin("BUCK.IN-", 400, 170); d.pin("BUCK.OUT+", 560, 195)
    d.pin("ESP.VIN", 560, esp_y0)
    d.pin("ESP.3V3", esp_x0, 330); d.pin("ESP.SDA", esp_x0, 370)
    d.pin("ESP.SCL", esp_x0, 410); d.pin("ESP.GND", esp_x0, 450)
    d.pin("SEN.VIN", 230, 330); d.pin("SEN.SDA", 230, 370); d.pin("SEN.SCL", 230, 410); d.pin("SEN.GND", 230, 450)
    for i in range(n):
        y = top + i * row_h
        d.pin(f"ESP.OUT{i}", esp_x1, y + 30)
        d.pin(f"M{i}.PWM", mod_x0, y + 30); d.pin(f"M{i}.PGND", mod_x0, y + 70)
        d.pin(f"M{i}.-", mod_x0 + 220, y + 20); d.pin(f"M{i}.+", mod_x0 + 220, y + 50)
        d.pin(f"M{i}.LOAD", mod_x0 + 220, y + 90)
        if usb:
            d.pin(f"S{i}.VBUS", 1110, y + 50); d.pin(f"S{i}.GND", 1110, y + 90)
        else:
            d.pin(f"S{i}.+", 1110, y + 50); d.pin(f"S{i}.-", 1110, y + 90)

    def flag(wago, x, y):
        return ("flag", wago, (x, y))

    # --- wires
    d.wire("12V", "JACK.+", flag("12V", 215, 120), "12V in + → 12V Wago (through an inline fuse if the supply port isn't fused)")
    d.wire("GND", "JACK.-", flag("GND", 215, 170), "12V in − → GND Wago")
    d.wire("12V", "BUCK.IN+", flag("12V", 325, 120), "Buck IN+ → 12V Wago")
    d.wire("GND", "BUCK.IN-", flag("GND", 325, 170), "Buck IN− → GND Wago")
    if usb:
        d.wire("5V", "BUCK.OUT+", flag("5V", 660, 222), "Buck OUT+ → 5V Wago", corners=[(560, 222)])
        d.wire("5V", "ESP.VIN", flag("5V", 470, 222), f"ESP32 {b['vin']} → 5V Wago",
               corners=[(560, 236), (470, 236)])
    else:
        d.wire("5V", "BUCK.OUT+", "ESP.VIN", f"Buck OUT+ → ESP32 {b['vin']} pin")
    d.wire("GND", "ESP.GND", flag("GND", 330, 530), "ESP32 GND → GND Wago", corners=[(330, 450)])
    d.wire("3V3", "ESP.3V3", "SEN.VIN", "ESP32 3V3 → sensor VIN (never 5V)")
    d.wire("SDA", "ESP.SDA", "SEN.SDA", f"ESP32 GPIO {b['sda']} → sensor SDA")
    d.wire("SCL", "ESP.SCL", "SEN.SCL", f"ESP32 GPIO {b['scl']} → sensor SCL")
    d.wire("GND", "SEN.GND", flag("GND", 255, 530), "Sensor GND → GND Wago", corners=[(255, 450)])
    for i in range(n):
        y = top + i * row_h
        ch = CH_NAMES[i]
        d.wire("PWM", f"ESP.OUT{i}", f"M{i}.PWM", f"ESP32 GPIO {b['out'][i]} → module {i + 1} green PWM ({ch})")
        d.wire("GND", f"M{i}.PGND", flag("GND", mod_x0 - 40, y + 120), f"Module {i + 1} green GND → GND Wago",
               corners=[(mod_x0 - 40, y + 70)])
        d.wire("GND", f"M{i}.-", flag("GND", mod_x0 + 240, y - 14), f"Module {i + 1} blue − → GND Wago",
               corners=[(mod_x0 + 240, y + 20)])
        d.wire("12V", f"M{i}.+", flag("12V", mod_x0 + 295, y - 14),
               f"Module {i + 1} blue + → 12V Wago (always 12V, even for a USB strap)",
               corners=[(mod_x0 + 295, y + 50)])
        if usb:
            d.wire("5V", f"S{i}.VBUS", flag("5V", 1070, y + 12), f"USB socket {i + 1} VBUS (+) → 5V Wago",
                   corners=[(1070, y + 50)])
            d.wire("LOAD", f"M{i}.LOAD", f"S{i}.GND", f"Module {i + 1} blue LOAD → USB socket {i + 1} GND (−)")
        else:
            d.wire("12V", f"S{i}.+", flag("12V", 1070, y + 12), f"Strap {i + 1} red (+) → 12V Wago",
                   corners=[(1070, y + 50)])
            d.wire("LOAD", f"M{i}.LOAD", f"S{i}.-", f"Strap {i + 1} black (−) → module {i + 1} blue LOAD")
    d.esp_box = (esp_x0, esp_y0, esp_x1, esp_y1)
    d.mod_x0, d.top, d.row_h = mod_x0, top, row_h
    return d


# ------------------------------------------------------------------ checks
def check(d):
    errors = []
    parent = {}

    def find(k):
        parent.setdefault(k, k)
        while parent[k] != k:
            parent[k] = parent[parent[k]]
            k = parent[k]
        return k

    used = set()
    for w in d.wires:
        a = w["a"]
        bkey = w["b"] if isinstance(w["b"], str) else "WAGO." + w["b"][1]
        used.add(a)
        if isinstance(w["b"], str):
            used.add(w["b"])
        parent[find(a)] = find(bkey)
        for (x1, y1), (x2, y2) in zip(w["path"], w["path"][1:]):
            if x1 != x2 and y1 != y2:
                errors.append(f"wire {w['num']}: diagonal segment")
    if set(d.pins) - used:
        errors.append(f"pins with no wire: {sorted(set(d.pins) - used)}")
    net = lambda p: find(p)
    power = {net("WAGO.5V") if "WAGO.5V" in parent else None, net("WAGO.12V")}
    if net("WAGO.12V") == net("WAGO.GND"):
        errors.append("12V shorted to GND")
    for p in ("ESP.3V3", "ESP.SDA", "ESP.SCL", *[f"ESP.OUT{i}" for i in range(d.n)]):
        if net(p) in power or net(p) == net("WAGO.GND"):
            errors.append(f"{p} meets a power rail")
    for i in range(d.n):
        if net(f"M{i}.+") != net("WAGO.12V"):
            errors.append(f"module {i + 1} + is not on 12V")
        neg = f"S{i}.GND" if d.strap == "usb" else f"S{i}.-"
        if net(neg) != net(f"M{i}.LOAD") or net(neg) in power or net(neg) == net("WAGO.GND"):
            errors.append(f"strap {i + 1} negative is not switched by LOAD only")
        if net(f"M{i}.-") != net("WAGO.GND") or net(f"M{i}.PGND") != net("WAGO.GND"):
            errors.append(f"module {i + 1} grounds not on GND")
    if net("ESP.VIN") != net("BUCK.OUT+"):
        errors.append("ESP32 VIN not fed from the buck")
    amps = d.b["amps"] + (d.n * USB_STRAP_AMPS if d.strap == "usb" else 0)
    if amps > BUCK_AMPS * 0.9:
        errors.append(f"buck overloaded: {amps:.1f}A")
    return errors


# ------------------------------------------------------------------ drawing
def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=13, anchor="start", weight="normal", fill="#222"):
    return (f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
            f'font-weight="{weight}" fill="{fill}">{esc(s)}</text>')


def box(x0, y0, x1, y1, fill, title, sub=None, ty=None, dashed=False):
    dash = ' stroke-dasharray="8 5"' if dashed else ""
    ty = ty if ty is not None else (y0 + y1) / 2
    out = [f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" rx="10" fill="{fill}" stroke="#333" stroke-width="2"{dash}/>',
           text((x0 + x1) / 2, ty, title, 15, "middle", "bold")]
    if sub:
        out.append(text((x0 + x1) / 2, ty + 18, sub, 11, "middle", "normal", "#444"))
    return out


def flag_svg(wago, x, y):
    bg, fg = FLAG[wago]
    w = 30 + 8 * len(wago)
    return (f'<rect x="{x - w / 2}" y="{y - 11}" width="{w}" height="22" rx="11" fill="{bg}" stroke="#fff" stroke-width="2"/>'
            + text(x, y + 4, wago, 11, "middle", "bold", fg))


def badge(path, num):
    segs = list(zip(path, path[1:]))
    a, b = max(segs, key=lambda s: abs(s[0][0] - s[1][0]) + abs(s[0][1] - s[1][1]))
    x, y = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    if abs(a[0] - b[0]) + abs(a[1] - b[1]) < 44:
        if a[0] == b[0]:
            x += 18
        else:
            y -= 16
    return (f'<circle cx="{x}" cy="{y}" r="11" fill="#fff" stroke="#333" stroke-width="1.5"/>'
            + text(x, y + 4, str(num), 11, "middle", "bold"))


def wago_summary(d):
    groups = {}
    for w in d.wires:
        if not isinstance(w["b"], str):
            groups.setdefault(w["b"][1], []).append(w["num"])
    return groups


def wago_part(k):
    """Wago 221 lever connectors for k wires. Linking two 5-ways with a short
    wire uses one slot in each, so m linked 5-ways hold 3m + 2 wires."""
    if k <= 2:
        return "a 221-412"
    if k <= 3:
        return "a 221-413"
    if k <= 5:
        return "a 221-415"
    m = -(-(k - 2) // 3)
    return f"{m}× 221-415 linked in a chain"


def render(d):
    W = 1220
    rows_bottom = max(d.esp_box[3], d.top + (d.n - 1) * d.row_h + 130)
    list_y = rows_bottom + 70
    nwires = len(d.wires)
    half = (nwires + 1) // 2
    H = rows_bottom + 56   # the wire checklist and rules are on the wiring page, not in the drawing
    strap_word = "USB 5V straps" if d.strap == "usb" else "12V straps"
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="Helvetica, Arial, sans-serif">',
         f'<rect width="{W}" height="{H}" fill="#fff"/>',
         text(30, 40, f"Automatic Dew Controller: {d.n} channel{'s' if d.n > 1 else ''}, {strap_word}, {d.b['title']}", 22, "start", "bold"),
         text(30, 64, "Every wire, numbered. A coloured flag means the wire goes into that Wago; all wires with the same flag share one Wago.", 13)]
    # parts
    o += box(40, 95, 140, 195, "#f4f6f8", "12V in", "DC jack", ty=140, dashed=True)
    o += [text(130, 116, "+", 13, "end", "bold"), text(130, 166, "−", 13, "end", "bold")]
    o += box(400, 95, 600, 195, "#fdf3e4", "5V buck", "12V → 5V, 5A", ty=128)
    o += [text(410, 124, "IN+", 11, "start", "bold"), text(410, 174, "IN−", 11, "start", "bold"),
          text(560, 184, "OUT+", 11, "middle", "bold"),
          text(610, 112, "OUT−: no wire", 11, "start", "normal", "#666"),
          text(610, 126, "(joined to IN− inside)", 11, "start", "normal", "#666")]
    x0, y0, x1, y1 = d.esp_box
    o += box(x0, y0, x1, y1, "#e9edf2", "ESP32", d.b["title"], ty=(y0 + y1) / 2 + 40)
    o += [text(560, y0 + 18, d.b["vin"], 11, "middle", "bold"),
          text(x0 + 8, 334, "3V3", 11, "start", "bold"), text(x0 + 8, 374, f"GPIO {d.b['sda']}", 11, "start", "bold"),
          text(x0 + 8, 414, f"GPIO {d.b['scl']}", 11, "start", "bold"), text(x0 + 8, 454, "GND", 11, "start", "bold")]
    o += box(70, 300, 230, 480, "#f4f6f8", "SHT31-D", "outside the box", ty=395, dashed=True)
    o += [text(222, 334, "VIN", 11, "end", "bold"), text(222, 374, "SDA", 11, "end", "bold"),
          text(222, 414, "SCL", 11, "end", "bold"), text(222, 454, "GND", 11, "end", "bold")]
    for i in range(d.n):
        y = d.top + i * d.row_h
        o.append(text(x1 - 8, y + 34, f"GPIO {d.b['out'][i]}", 11, "end", "bold"))
        mx = d.mod_x0
        o += box(mx, y, mx + 220, y + 110, "#eef3ea", f"Module {i + 1}", f"LR7843 · {CH_NAMES[i]}", ty=y + 52)
        o += [f'<rect x="{mx - 10}" y="{y + 18}" width="20" height="64" rx="3" fill="#3fa34d" stroke="#333" stroke-width="1.5"/>',
              f'<rect x="{mx + 210}" y="{y + 8}" width="20" height="94" rx="3" fill="#3d7cc9" stroke="#333" stroke-width="1.5"/>',
              text(mx + 16, y + 34, "PWM", 11, "start", "bold"), text(mx + 16, y + 74, "GND", 11, "start", "bold"),
              text(mx + 204, y + 24, "−", 12, "end", "bold"), text(mx + 204, y + 54, "+", 12, "end", "bold"),
              text(mx + 204, y + 94, "LOAD", 11, "end", "bold")]
        if d.strap == "usb":
            o += box(1110, y + 25, 1210, y + 115, "#fff", "USB-A", "socket → strap", ty=y + 72, dashed=True)
            o += [text(1118, y + 54, "VBUS", 10, "start", "bold"), text(1118, y + 94, "GND", 10, "start", "bold")]
        else:
            o += box(1110, y + 25, 1210, y + 115, "#fff", f"Strap {i + 1}", "12V heater", ty=y + 72, dashed=True)
            o += [text(1118, y + 54, "red", 10, "start", "bold"), text(1118, y + 94, "black", 10, "start", "bold")]
    # wires
    for w in d.wires:
        pts = " ".join(f"{x},{y}" for x, y in w["path"])
        o.append(f'<polyline points="{pts}" fill="none" stroke="#fff" stroke-width="10" stroke-linejoin="round"/>')
        o.append(f'<polyline points="{pts}" fill="none" stroke="{COLOURS[w["net"]]}" stroke-width="5" stroke-linejoin="round" stroke-linecap="round"/>')
    for w in d.wires:
        x, y = d.pins[w["a"]]
        o.append(f'<circle cx="{x}" cy="{y}" r="5" fill="#fff" stroke="#333" stroke-width="2"/>')
        if isinstance(w["b"], str):
            x, y = d.pins[w["b"]]
            o.append(f'<circle cx="{x}" cy="{y}" r="5" fill="#fff" stroke="#333" stroke-width="2"/>')
        else:
            o.append(flag_svg(w["b"][1], *w["b"][2]))
    for w in d.wires:
        o.append(badge(w["path"], w["num"]))
    # Wago summary
    groups = wago_summary(d)
    sx = 30
    sy = rows_bottom + 30
    parts = []
    for wago in ("12V", "5V", "GND"):
        if wago in groups:
            k = len(groups[wago])
            parts.append(f"{wago} Wago: wires {', '.join(map(str, groups[wago]))} ({k} wires: {wago_part(k)})")
    o.append(text(sx, sy, "  ·  ".join(parts), 12, "start", "bold", "#333"))
    o.append("</svg>")
    return "\n".join(o)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    data, failed = {}, False
    for board, n, strap in variants():
        d = build(board, n, strap)
        errs = check(d)
        name = f"wiring-{board}-{n}ch-{strap}"
        if errs:
            failed = True
            print(f"{name}: FAILED")
            for e in errs:
                print("  -", e)
            continue
        (OUT / f"{name}.svg").write_text(render(d), encoding="utf-8")
        groups = wago_summary(d)
        data[name] = {"wires": [{"n": w["num"], "net": w["net"], "text": w["text"]} for w in d.wires],
                      "wagos": {k: {"wires": v, "part": wago_part(len(v))} for k, v in groups.items()}}
        print(f"{name}: {len(d.wires)} wires, checks passed")
    (OUT / "wiring.json").write_text(json.dumps(data, indent=1, ensure_ascii=False), encoding="utf-8")
    sys.exit(1 if failed else 0)
