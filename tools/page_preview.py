#!/usr/bin/env python3
"""Serve the box's web pages with pretend readings, to work on them without a box.

  tools/page_preview.py            the phone page, at http://localhost:8768
  tools/page_preview.py --setup    the first-time setup page
  tools/page_preview.py --setup --joined    the same, with its WiFi already set over USB

Change what the pretend box is doing by opening /mock?is=NAME, where NAME is one of
damp, dry, trickle, close, wait, drying, hold, fallback, hot, gone, remote, master.
The pages are read from firmware/adc/*.h on every load. Nothing is saved."""
import json, re, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

FW = Path(__file__).resolve().parent.parent / "firmware/adc"
AIR = {"damp": (7.2, 3.8, 79), "dry": (14, 2, 44), "trickle": (12, 2.5, 52), "close": (5.4, 3.8, 89)}
is_ = "damp"
done = "--setup" not in sys.argv
start = time.time()
CH = dict(en=True, off=7.0, full=2.0, trh=50, prb=False, pin=True, pof=6.0, pfu=2.0, tmx=35)
SET = dict(name="adc-rc6", fallback=50, toff=-4.0, nch=2, nchnow=2, maxch=2, setup=True, apdefault=False, hotspot="ADC-rc6",
           role="standalone", master="", ch=[dict(CH, name="Secondary", max=100, trk=10), dict(CH, name="Primary", max=40, trk=0)])
NET = dict(ssid="Home WiFi", ssid2="Garden", on="Home WiFi", apdefault=False, ota=True, link=False, **{"pass": True, "pass2": True})
if not done:
    NET.update(ssid="", ssid2="", on="", apdefault=True, ota=False, **{"pass": False, "pass2": False})
if "--joined" in sys.argv:
    NET.update(ssid="Home WiFi", on="Home WiFi", **{"pass": True})
OTA, ovr, posts = "test-update", [-1, -1, -1], []
scans = 0


def page(name):
    return re.search(r'R"HTML\((.*)\)HTML"', (FW / name).read_text(), re.S).group(1)


def status():
    t, dp, rh = AIR.get(is_, AIR["damp"])
    st = {"wait": "WAIT", "drying": "DRYING", "hold": "HOLD", "fallback": "FALLBACK"}.get(is_, "OK")
    none = st in ("WAIT", "FALLBACK")
    ch = []
    for i, c in enumerate(SET["ch"][: SET["nchnow"]]):
        g = t - dp
        duty = max(0, min(1, (c["off"] - g) / (c["off"] - c["full"]))) * 100
        mode = "Auto" if duty else "Off"
        if rh > c["trh"] and c["trk"] > duty:
            duty, mode = c["trk"], "Trickle"
        if st == "WAIT":
            duty, mode = 0, "Waiting"
        elif ovr[i] >= 0:
            duty, mode = ovr[i], "Override"
        elif st == "FALLBACK":
            duty, mode = SET["fallback"], "Fallback"
        hot = is_ == "hot" and i == 0
        if hot:
            duty, mode = 0, "Overheat"
        if not c["en"]:
            duty, mode = 0, "Off"
        ch.append(dict(name=c["name"], en=c["en"], duty=round(min(duty, c["max"])), mode=mode, ovr=ovr[i], max=c["max"],
                       prb=c["prb"] or hot, st=36.2 if hot else 9.1 if c["prb"] else None, hot=hot))
    s = dict(name=SET["name"], fw="preview", state=st, sensor="SHT31", t=None if none else t, rh=None if none else rh, p=None,
             dp=None if none else dp, spread=None if none else round(t - dp, 1), uptime=int(22320 + time.time() - start),
             wifi="STA" if NET["on"] else "AP", ip="192.0.2.10", rssi=-58, vin=None, role=SET["role"], ch=ch)
    if is_ == "remote":
        s["link"] = dict(master="adc-main", want="", up=True, using=True, age=3, rssi=-60, searching=False, own=dict(state="OK"))
    if is_ == "master":
        s["remotes"] = [dict(name="adc-guide", up=True, age=4, using=True, own="OK", fw="preview", ch=[dict(en=True, duty=72, mode="Auto")])]
    return s


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def out(self, body, code=200, kind="application/json"):
        body = (body if isinstance(body, str) else json.dumps(body)).encode()
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        global is_, scans, done
        u = urlparse(self.path)
        q = parse_qs(u.query)
        if u.path == "/mock":
            if "is" in q:
                is_ = q["is"][0]
                SET["role"] = is_ if is_ in ("remote", "master") else "standalone"
            return self.out(dict(state=is_, posts=posts, set=SET, net=NET))
        if is_ == "gone" and u.path.startswith("/api/"):
            return self.out("", 503)
        if u.path == "/":
            return self.out(page("page_head.h") + page("web_page.h" if done else "setup_page.h"), kind="text/html")
        if u.path == "/api/status":
            return self.out(status())
        if u.path == "/api/settings":
            return self.out(SET)
        if u.path == "/api/net":
            return self.out(NET)
        if u.path == "/api/setup":
            return self.out(dict(done=done, failed="failed" in sys.argv, wifi="STA" if NET["on"] else "AP", net=NET, set=SET))
        if u.path == "/api/scan":
            scans += 1
            if "again" in q or scans % 2:
                return self.out(dict(busy=True))
            return self.out(dict(nets=[dict(s="Home WiFi", r=-51, o=False), dict(s="Garden", r=-70, o=False), dict(s='A "B" <i>&', r=-78, o=False), dict(s="Cafe", r=-85, o=True)]))
        self.out("not found", 404, "text/plain")

    def do_POST(self):
        global done
        d = {k: v[0] for k, v in parse_qs(self.rfile.read(int(self.headers.get("Content-Length", 0))).decode(), keep_blank_values=True).items()}
        p = self.path
        posts.append([p, d])
        text = lambda t, c=200: self.out(t, c, "text/plain")
        if p in ("/api/net", "/api/rerun") and NET["ota"] and d.get("cur") != OTA:
            return text("The current update password is needed to change these", 403)
        if p == "/api/override":
            ovr[int(d["ch"])] = int(d["pct"])
            return text("ok")
        if p in ("/api/settings", "/api/setup"):
            for k, v in d.items():
                m = re.match(r"c(\d)(\w+)$", k)
                if m and int(m[1]) < len(SET["ch"]):
                    c = SET["ch"][int(m[1])]
                    c[m[2]] = v if m[2] == "name" else v == "1" if m[2] in ("en", "prb") else float(v)
                elif k in ("name", "role", "master"):
                    SET[k] = v
                elif k in ("fallback", "toff", "nch"):
                    SET[k] = float(v) if k == "toff" else int(v)
            if p == "/api/setup":
                done = True
                return self.out(dict(name=SET["name"], hotspot="ADC-" + SET["name"], ssid=d["ssid"]))
            return self.out(SET)
        if p == "/api/net":
            for k in ("ssid", "ssid2"):
                if k in d:
                    NET[k] = d[k]
                    if not d[k]:
                        NET[k.replace("ssid", "pass")] = False
            for k in ("pass", "pass2", "ota", "link"):
                if d.get(k):
                    NET[k] = True
            if d.get("ap"):
                NET["apdefault"] = False
            return self.out(NET)
        if p == "/api/rerun":
            done = False
        if p == "/api/restart":
            SET["nchnow"] = SET["nch"]
        text("ok")


print("http://localhost:8768")
ThreadingHTTPServer(("127.0.0.1", 8768), H).serve_forever()
