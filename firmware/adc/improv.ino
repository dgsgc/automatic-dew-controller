// Improv WiFi over USB serial (https://www.improv-wifi.com/serial/): lets the
// install web page (docs/guide/wifi-usb.js) set the box's home WiFi straight after
// flashing, with no hotspot and no secrets.h. The page and the box swap small
// packets on the same serial line as the log:
//   "IMPROV" | version 1 | type | length | data | checksum (low byte of the sum)
// The box answers: current state, device info, a WiFi scan, and new WiFi
// details (it tries them, saves them if they work, sends its address, restarts).
// A network that isn't in range is saved too, for later; a wrong password isn't.
// The same line also takes the install page's settings as text (ADCSET, below).

// Boards with a USB-serial chip (CP2102, CH340) talk to the computer on UART0, boards with
// the chip's own USB on the USB serial port; with "USB CDC On Boot" both are open, so listen
// on both and answer on the one the bytes came from.
Stream* usbIo = &Serial;

namespace improv {
const uint8_t TYPE_STATE = 0x01, TYPE_ERROR = 0x02, TYPE_RPC = 0x03, TYPE_RESULT = 0x04;
const uint8_t STATE_READY = 0x02, STATE_PROVISIONING = 0x03, STATE_PROVISIONED = 0x04;
const uint8_t ERR_NONE = 0x00, ERR_BAD_PACKET = 0x01, ERR_UNKNOWN_CMD = 0x02, ERR_NO_CONNECT = 0x03, ERR_UNKNOWN = 0xFF;
const uint8_t CMD_WIFI = 0x01, CMD_STATE = 0x02, CMD_INFO = 0x03, CMD_SCAN = 0x04;
const unsigned long CONNECT_MS = 20000;

uint8_t buf[9 + 255 + 1];   // the largest packet
size_t n = 0;

void send(uint8_t type, const uint8_t* data, size_t len) {
  uint8_t head[9] = {'I', 'M', 'P', 'R', 'O', 'V', 1, type, (uint8_t)len};
  uint8_t sum = 0;
  for (uint8_t b : head) sum += b;
  for (size_t i = 0; i < len; i++) sum += data[i];
  usbIo->write(head, sizeof head);
  usbIo->write(data, len);
  usbIo->write(sum);
  usbIo->write('\n');
  usbIo->flush();
}

void sendByte(uint8_t type, uint8_t v) { send(type, &v, 1); }

// An RPC result: the command, then length-prefixed strings.
void sendResult(uint8_t cmd, const String* strs, int count) {
  uint8_t d[250];
  size_t len = 2;
  for (int i = 0; i < count; i++) {
    size_t sl = strs[i].length();
    if (len + 1 + sl > sizeof d) break;
    d[len++] = (uint8_t)sl;
    memcpy(d + len, strs[i].c_str(), sl);
    len += sl;
  }
  d[0] = cmd;
  d[1] = (uint8_t)(len - 2);
  send(TYPE_RESULT, d, len);
}

String url() { return "http://" + WiFi.localIP().toString(); }

bool provisioned() { return wifiState == WIFI_STA_UP && WiFi.status() == WL_CONNECTED; }

void sendState() {
  if (provisioned()) {
    sendByte(TYPE_STATE, STATE_PROVISIONED);
    String u[] = {url()};
    sendResult(CMD_STATE, u, 1);
  } else {
    sendByte(TYPE_STATE, STATE_READY);
  }
}

void sendInfo() {
#if CONFIG_IDF_TARGET_ESP32C3
  const char* chip = "ESP32-C3";
#elif CONFIG_IDF_TARGET_ESP32S3
  const char* chip = "ESP32-S3";
#elif CONFIG_IDF_TARGET_ESP32S2
  const char* chip = "ESP32-S2";
#else
  const char* chip = "ESP32";
#endif
  String info[] = {"Automatic Dew Controller", FW_VERSION, chip, cfg.name};
  sendResult(CMD_INFO, info, 4);
}

// Look for networks (a few seconds, with the loop held up). A new box starts a scan of its
// own as it boots: let that finish first, or this one is refused.
int scanNow() {
  unsigned long t0 = millis();
  while (WiFi.scanComplete() == WIFI_SCAN_RUNNING && millis() - t0 < 10000) delay(50);
  WiFi.scanDelete();
  if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);   // scanning needs the station side
  return WiFi.scanNetworks();
}

void sendScan() {
  bool joining = wifiState == WIFI_CONNECTING;
  if (joining) WiFi.disconnect();   // it can't scan while it's joining
  int found = scanNow();
  if (found < 0) {
    if (joining) joinNetwork(wifiTry);
    sendByte(TYPE_ERROR, ERR_UNKNOWN);
    return;
  }
  for (int i = 0, sent = 0; i < found && sent < 20; i++) {
    if (!WiFi.SSID(i).length()) continue;   // hidden
    sent++;
    String r[] = {WiFi.SSID(i), String(WiFi.RSSI(i)), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"};
    sendResult(CMD_SCAN, r, 3);
  }
  WiFi.scanDelete();
  if (joining) joinNetwork(wifiTry);
  sendResult(CMD_SCAN, nullptr, 0);   // an empty result ends the list
}

void keepWifi(const String& ssid, const String& pass) {
  strlcpy(net.ssid, ssid.c_str(), sizeof net.ssid);
  strlcpy(net.pass, pass.c_str(), sizeof net.pass);
  saveNet();
  saveSetup();   // WiFi alone isn't the whole setup: a new box still shows its setup page
}

// Try the new WiFi details; keep them if they work, or if that network isn't in
// range here (a garden or a field). The straps are switched off while it tries
// (up to 20 s, then a scan if it couldn't join, with the loop held up).
void setWifi(const uint8_t* d, size_t len) {
  if (len < 1 || d[0] + 1u > len || d[0] > 32) { sendByte(TYPE_ERROR, ERR_BAD_PACKET); return; }
  String ssid((const char*)d + 1, d[0]);
  size_t p = 1 + d[0];
  if (p >= len || p + 1 + d[p] > len || d[p] > 64) { sendByte(TYPE_ERROR, ERR_BAD_PACKET); return; }
  String pass((const char*)d + p + 1, d[p]);

  sendByte(TYPE_STATE, STATE_PROVISIONING);
  allOff();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfg.name);
  WiFi.begin(ssid.c_str(), pass.c_str());
  WiFi.setTxPower(WIFI_TX_POWER);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < CONNECT_MS) delay(100);

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect();
    int found = scanNow();
    bool here = found < 0;   // the scan failed: don't guess that it's away
    for (int i = 0; i < found; i++) here = here || WiFi.SSID(i) == ssid;
    WiFi.scanDelete();
    if (here) {
      usbIo->println("# Improv: couldn't join that WiFi, details not saved");
      startWifi();   // back to how it was (its saved WiFi or the hotspot), ready for another try
      sendByte(TYPE_ERROR, ERR_NO_CONNECT);
      return;
    }
    keepWifi(ssid, pass);
    // The install page looks for "isn't in range here. Saved"
    usbIo->printf("# Improv: '%s' isn't in range here. Saved: the box joins it when it is\n", net.ssid);
    sendByte(TYPE_ERROR, ERR_NO_CONNECT);
    usbIo->flush();
    delay(500);
    ESP.restart();
  }
  keepWifi(ssid, pass);
  usbIo->printf("# Improv: joined %s, saved. http://%s.local or %s\n", net.ssid, cfg.name, url().c_str());
  sendByte(TYPE_STATE, STATE_PROVISIONED);
  String u[] = {url()};
  sendResult(CMD_WIFI, u, 1);
  delay(500);
  ESP.restart();   // start cleanly on the new WiFi (services, mDNS, link)
}

void handle(const uint8_t* pkt, size_t len) {
  uint8_t type = pkt[7];
  const uint8_t* data = pkt + 9;
  size_t dlen = pkt[8];
  if (type != TYPE_RPC) return;
  if (dlen < 2 || data[1] + 2u > dlen) { sendByte(TYPE_ERROR, ERR_BAD_PACKET); return; }
  const uint8_t* arg = data + 2;
  switch (data[0]) {
    case CMD_WIFI:  setWifi(arg, data[1]); break;
    case CMD_STATE: sendState(); break;
    case CMD_INFO:  sendInfo(); break;
    case CMD_SCAN:  sendScan(); break;
    default:        sendByte(TYPE_ERROR, ERR_UNKNOWN_CMD); break;
  }
}

// Feed one byte; anything that isn't a valid packet is dropped.
void feed(uint8_t b) {
  static const char HDR[] = "IMPROV";
  if (n < 6) {
    if (b == (uint8_t)HDR[n]) buf[n++] = b;
    else n = (b == 'I') ? (buf[0] = b, 1) : 0;
    return;
  }
  buf[n++] = b;
  if (n == 7 && b != 1) { n = 0; return; }          // version
  if (n < 9) return;
  size_t total = 9 + buf[8] + 1;                     // header, data, checksum
  if (n < total) return;
  uint8_t sum = 0;
  for (size_t i = 0; i < total - 1; i++) sum += buf[i];
  size_t got = n;
  n = 0;
  if (sum == buf[got - 1]) handle(buf, got);
  else sendByte(TYPE_ERROR, ERR_BAD_PACKET);
}
}  // namespace improv

// ---- Settings over USB from the install page: one text line
//   ADCSET name=adc-rc6&nch=2&c0name=Secondary&c0max=100 ...
// with the same names as the page's settings form (URL-encoded). The box
// answers "ADCSET OK {settings}" and restarts if the name or channel count
// changed. "ADCINFO" answers "ADCINFO {settings}" without changing anything.
namespace adcset {
String line;

String decode(const String& in) {
  String o;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '+') o += ' ';
    else if (c == '%' && i + 2 < in.length()) { o += (char)strtol(in.substring(i + 1, i + 3).c_str(), nullptr, 16); i += 2; }
    else o += c;
  }
  return o;
}

void run(const String& cmd) {
  if (cmd == "ADCINFO") { usbIo->println("ADCINFO " + settingsJson()); return; }
  String q = cmd.substring(7);   // after "ADCSET "
  std::vector<std::pair<String, String>> kv;
  int start = 0;
  while (start < (int)q.length()) {
    int amp = q.indexOf('&', start);
    if (amp < 0) amp = q.length();
    String part = q.substring(start, amp);
    int eq = part.indexOf('=');
    if (eq > 0) kv.push_back({decode(part.substring(0, eq)), decode(part.substring(eq + 1))});
    start = amp + 1;
  }
  String oldName = cfg.name;
  uint8_t oldN = cfg.nch;
  applySettings(
      [&](const String& k) { for (auto& p : kv) if (p.first == k) return true; return false; },
      [&](const String& k) { for (auto& p : kv) if (p.first == k) return p.second; return String(); });
  usbIo->println("ADCSET OK " + settingsJson());
  if (oldName != cfg.name || oldN != cfg.nch || cfg.nch != NUM_CH) {
    usbIo->println("# Restarting to use the new name or channel count");
    usbIo->flush();
    delay(300);
    allOff();
    ESP.restart();
  }
}

void feed(uint8_t b) {
  if (b == '\n' || b == '\r') {
    if (line.startsWith("ADCSET ") || line == "ADCINFO") run(line);
    line = "";
  } else if (b >= 0x20 && b < 0x7f && line.length() < 1024) {
    line += (char)b;
  } else {
    line = "";   // binary (an Improv packet): not a command line
  }
}
}  // namespace adcset

void improvLoop() {
  int avail = Serial.available();
  while (avail-- > 0) {
    uint8_t b = (uint8_t)Serial.read();
    usbIo = &Serial;
    improv::feed(b);
    adcset::feed(b);
  }
#if ARDUINO_USB_CDC_ON_BOOT
  avail = Serial0.available();
  while (avail-- > 0) {
    uint8_t b = (uint8_t)Serial0.read();
    usbIo = &Serial0;
    improv::feed(b);
    adcset::feed(b);
  }
#endif
}
