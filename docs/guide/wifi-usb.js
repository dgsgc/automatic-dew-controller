// Wi-Fi setup over the USB lead, for the install pages: the board looks for networks, you pick one and type its
// password, and it joins, so nobody has to switch their phone to the board's own Wi-Fi.
// Speaks Improv serial (https://www.improv-wifi.com/serial/) with the firmware. Nothing leaves the computer except
// down the USB lead: the password is never sent to a website, stored or logged. MIT licence, no dependencies.
//
//   WifiUsb(box, { getPort, name: "finder", onDone })
//     box      an empty element; the button, the list and the messages go in it
//     getPort  async () => SerialPort (not open)
//     before   optional async () => {}: let go of the port if the page is listening on it
//     name     what to call the board in the messages
//     onFail   optional: the board didn't answer (ask for the port again next time)
//     text     optional { joined(url), saved(ssid) }: the closing messages, as plain text
//     onDone   ({ url, ssid, joined }) after it joined, or saved a network that isn't in range here
(() => {
  const TYPE = { STATE: 1, ERROR: 2, RPC: 3, RESULT: 4 }, CMD = { WIFI: 1, STATE: 2, INFO: 3, SCAN: 4 };
  const HEAD = [73, 77, 80, 82, 79, 86, 1];  // "IMPROV", version 1
  const enc = new TextEncoder(), sleep = ms => new Promise(r => setTimeout(r, ms));

  function packet(cmd, data = []) {
    const b = [...HEAD, TYPE.RPC, data.length + 2, cmd, data.length, ...data];
    return new Uint8Array([...b, b.reduce((a, x) => a + x, 0) & 255, 10]);
  }
  function strings(d) {
    const out = [], dec = new TextDecoder();
    for (let i = 2; i < d.length; i += 1 + d[i]) out.push(dec.decode(new Uint8Array(d.slice(i + 1, i + 1 + d[i]))));
    return out;
  }

  class Board {
    constructor(port) { this.port = port; this.buf = []; this.got = []; this.wake = null; this.text = ""; }
    async open() {
      await this.port.open({ baudRate: 115200, bufferSize: 4096 });
      try { await this.port.setSignals({ dataTerminalReady: false, requestToSend: false }); } catch (e) {}
      this.reader = this.port.readable.getReader();
      this.pump = (async () => {
        try { for (;;) { const { value, done } = await this.reader.read(); if (done) break; this.feed(value); } } catch (e) {}
        this.gone = true; this.ring();
      })();
    }
    ring() { if (this.wake) { this.wake(); this.wake = null; } }
    feed(bytes) {
      this.text = (this.text + new TextDecoder().decode(bytes)).slice(-4000);
      const b = this.buf; for (const x of bytes) b.push(x);
      for (;;) {
        let i = 0;
        while (i < b.length && !HEAD.every((h, k) => i + k >= b.length || b[i + k] === h)) i++;
        b.splice(0, i);
        if (b.length < 10 || b.length < b[8] + 10) break;
        const n = b[8] + 9, ok = (b.slice(0, n).reduce((a, x) => a + x, 0) & 255) === b[n];
        if (ok) { this.got.push({ type: b[7], data: b.slice(9, n) }); b.splice(0, n + 1); } else b.splice(0, 7);
      }
      this.ring();
    }
    async send(cmd, data) { const w = this.port.writable.getWriter(); try { await w.write(packet(cmd, data)); } finally { w.releaseLock(); } }
    // The next packet `want` accepts, or null after `ms`
    async next(want, ms) {
      const end = Date.now() + ms;
      for (;;) {
        while (this.got.length) { const p = this.got.shift(); if (want(p)) return p; }
        if (this.gone) throw new Error("The board was unplugged or restarted");
        const left = end - Date.now(); if (left <= 0) return null;
        await Promise.race([new Promise(r => { this.wake = r; }), sleep(left)]);
      }
    }
    async info() {
      for (let k = 0; k < 10; k++) {  // some boards restart when the port opens: give them time
        await this.send(CMD.INFO);
        const p = await this.next(p => p.type === TYPE.RESULT && p.data[0] === CMD.INFO, 1500);
        if (p) return strings(p.data);
      }
      return null;
    }
    // Its address if it's already on a network, else ""
    async state() {
      this.got = []; await this.send(CMD.STATE);
      const p = await this.next(p => p.type === TYPE.STATE, 2000);
      if (!p || p.data[0] !== 4) return "";
      const r = await this.next(p => p.type === TYPE.RESULT, 2000);
      return r ? strings(r.data)[0] || "" : "";
    }
    async scan() {
      const nets = new Map(); this.got = []; await this.send(CMD.SCAN);
      for (;;) {
        const p = await this.next(p => p.type === TYPE.RESULT && p.data[0] === CMD.SCAN || p.type === TYPE.ERROR && p.data[0], 30000);
        if (!p || p.type === TYPE.ERROR) throw new Error("It couldn't look for networks. Is it busy? Try again");
        const [ssid, rssi, lock] = strings(p.data);
        if (ssid === undefined) return [...nets.values()].sort((a, b) => b.rssi - a.rssi);
        if (!nets.has(ssid) || nets.get(ssid).rssi < +rssi) nets.set(ssid, { ssid, rssi: +rssi, lock: lock !== "NO" });
      }
    }
    // Its address once it has joined, or null if it couldn't
    async join(ssid, pass) {
      const s = [...enc.encode(ssid)], w = [...enc.encode(pass)];
      this.got = []; this.text = "";
      await this.send(CMD.WIFI, [s.length, ...s, w.length, ...w]);
      const p = await this.next(p => p.type === TYPE.RESULT && p.data[0] === CMD.WIFI || p.type === TYPE.ERROR && p.data[0], 60000);
      return p && p.type === TYPE.RESULT ? strings(p.data)[0] || "" : null;
    }
    async close() {
      try { await this.reader.cancel(); } catch (e) {}
      try { await this.pump; this.reader.releaseLock(); } catch (e) {}
      try { await this.port.close(); } catch (e) {}
    }
  }

  function el(tag, props = {}, ...kids) { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; }
  const CSS = ".wusb{margin-top:8px;max-width:420px}.wusb label{display:block;margin:10px 0 4px;font-size:14px}" +
    ".wusb select,.wusb input[type=text],.wusb input[type=password]{width:100%;box-sizing:border-box;font:inherit;font-size:16px;min-height:44px;padding:8px 10px;border-radius:6px;border:1px solid var(--line,#2a3038);background:var(--bg,#0f1216);color:var(--text,#e6e9ee)}" +
    ".wusb .wshow{display:flex;align-items:center;gap:8px;margin:8px 0 12px}.wusb .wshow input{width:18px;height:18px}.wusb .wmsg{margin:8px 0}.wusb .wmsg.bad{color:var(--alert,#ef6a62)}.wusb .wmsg.ok{color:var(--ok,#4fb06d)}.wusb .wbtns{display:flex;flex-wrap:wrap;gap:10px}";

  window.WifiUsb = function (box, o) {
    if (!document.getElementById("wusb-css")) document.head.append(el("style", { id: "wusb-css", textContent: CSS }));
    const name = o.name || "board"; let board = null;
    const start = el("button", { type: "button", className: "ibtn", textContent: "Choose its Wi-Fi" });
    const msg = el("p", { className: "wmsg small" }), form = el("div");
    msg.setAttribute("aria-live", "polite");
    box.classList.add("wusb"); box.replaceChildren(start, msg, form);
    const say = (t, kind = "") => { msg.textContent = t; msg.className = "wmsg small " + kind; };
    const end = async () => { const b = board; board = null; if (b) await b.close(); };

    start.addEventListener("click", async () => {
      if (!("serial" in navigator)) { say("This browser can't reach USB devices: use Chrome or Edge on a computer.", "bad"); return; }
      start.disabled = true; form.replaceChildren(); say("");
      try {
        await end(); if (o.before) await o.before();
        let port; try { port = await o.getPort(); } catch (e) { say("No port chosen."); return; }
        say("Talking to the " + name + "…");
        board = new Board(port);
        try { await board.open(); } catch (e) { board = null; throw new Error("The USB port is in use. Close any other page or program using it, then try again"); }
        if (!await board.info()) throw new Error("The " + name + " didn't answer. Unplug it, plug it back in, then try again. If it has two USB sockets, try the other one");
        const url = await board.state();
        say("Looking for Wi-Fi networks, about 10 seconds…");
        show(await board.scan(), url);
      } catch (e) { await end(); if (o.onFail) o.onFail(); say((e && e.message || e) + ".", "bad"); }
      finally { start.disabled = false; }
    });

    function show(nets, url) {
      const other = "\u0000other";
      const pick = el("select", { id: "wusb-net" }, ...nets.map(n => el("option", { value: n.ssid, textContent: n.ssid + "  (" + (n.rssi > -60 ? "strong" : n.rssi > -72 ? "good" : "weak") + (n.lock ? "" : ", no password") + ")" })), el("option", { value: other, textContent: "Another network…" }));
      const typed = el("input", { type: "text", id: "wusb-name", maxLength: 32, autocomplete: "off", spellcheck: false }); typed.setAttribute("autocapitalize", "off");
      const pass = el("input", { type: "password", id: "wusb-pass", maxLength: 63, autocomplete: "off" });
      const see = el("input", { type: "checkbox" }); see.addEventListener("change", () => { pass.type = see.checked ? "text" : "password"; });
      const nameRow = el("div", {}, el("label", { htmlFor: "wusb-name", textContent: "Its name, exactly as it's written (capitals matter)" }), typed);
      const passRow = el("div", {}, el("label", { htmlFor: "wusb-pass", textContent: "Its password" }), pass, el("label", { className: "wshow" }, see, "Show the password"));
      const go = el("button", { type: "submit", className: "ibtn", textContent: "Join" });
      const f = el("form", {}, el("label", { htmlFor: "wusb-net", textContent: "Wi-Fi network" }), pick, nameRow, passRow, el("div", { className: "wbtns" }, go));
      const sync = () => { const n = nets.find(x => x.ssid === pick.value); nameRow.hidden = pick.value !== other; passRow.hidden = !!n && !n.lock; };
      pick.addEventListener("change", sync); sync();
      say((url ? "It's already on a Wi-Fi network, at " + url + ". To change it, pick another. " : "") + (nets.length ? "Pick the network it will use. 5 GHz-only networks aren't listed: it can't use them." : "It can't see any networks here. You can still type a name."));
      f.addEventListener("submit", async e => {
        e.preventDefault();
        const n = nets.find(x => x.ssid === pick.value), ssid = n ? n.ssid : typed.value, pw = passRow.hidden ? "" : pass.value;
        if (!ssid || enc.encode(ssid).length > 32) { say("Type the network's name (32 characters at most).", "bad"); return; }
        if (n && n.lock || pw) if (enc.encode(pw).length < 8 || enc.encode(pw).length > 63) { say("A Wi-Fi password has 8 to 63 characters.", "bad"); return; }
        go.disabled = start.disabled = true; say("Joining " + ssid + ", up to 40 seconds…");
        try {
          const at = await board.join(ssid, pw);
          await sleep(200);  // the log line that says which kind of "no" it was
          const saved = at === null && /isn't in range here\. Saved/.test(board.text);
          if (at === null && !saved) { say("It couldn't join " + ssid + ". Check the password and try again. Nothing was changed.", "bad"); go.disabled = false; return; }
          pass.value = ""; form.replaceChildren(); await end();
          const t = o.text || {};
          say(saved ? (t.saved ? t.saved(ssid) : ssid + " isn't in range here, so its password can't be checked. It's saved: the " + name + " joins it where it is.")
                    : (t.joined ? t.joined(at) : "It's on " + ssid + ", at " + at), "ok");
          start.textContent = "Change its Wi-Fi";
          if (o.onDone) o.onDone({ url: at, ssid, joined: !saved });
        } catch (err) { await end(); form.replaceChildren(); say((err && err.message || err) + ".", "bad"); }
        finally { start.disabled = false; }
      });
      form.replaceChildren(f); (nets.length ? pick : typed).focus();
    }
    return { close: end };
  };
})();
