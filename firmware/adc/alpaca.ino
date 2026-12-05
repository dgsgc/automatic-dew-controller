// ASCOM Alpaca server, so NINA and other ASCOM software can find the box on the network and use it
// with no driver to install. Two devices, both number 0:
//   Switch: per channel a "power" switch (0-100%, setting it overrides auto) and an "auto" switch
//           (on = automatic dew control), then read-only air temperature, humidity, dew point and,
//           on boards that measure it, the supply voltage.
//   ObservingConditions: air temperature, humidity, dew point (and pressure with a BME280), for FITS
//           headers and sequencer conditions.
// Discovery answers on UDP 32227. The API is described at https://ascom-standards.org/api/.
// Manual settings made here are like the page's buttons: not saved, a restart returns to auto.

namespace alp {
const uint16_t DISCOVERY_PORT = 32227;
const int NOT_IMPLEMENTED = 0x400, INVALID_VALUE = 0x401, VALUE_NOT_SET = 0x402;
enum Dev { SWITCH = 0, OBSCOND = 1 };
WiFiUDP udp;
bool udpUp = false;
uint32_t serverTxn = 0;
bool connected[2] = {false, false};
}  // namespace alp

void alpacaBegin() {
  if (!alp::udpUp) alp::udpUp = alp::udp.begin(alp::DISCOVERY_PORT);
}

void alpacaLoop() {
  if (!alp::udpUp) return;
  int n = alp::udp.parsePacket();
  if (n <= 0) return;
  char buf[32] = {0};
  alp::udp.read(buf, sizeof buf - 1);
  if (strncmp(buf, "alpacadiscovery1", 16) != 0) return;
  alp::udp.beginPacket(alp::udp.remoteIP(), alp::udp.remotePort());
  alp::udp.print("{\"AlpacaPort\":80}");
  alp::udp.endPacket();
}

// Parameter names: any case in a GET query, exact case in a PUT body (the Alpaca rules).
bool alpArg(const char* name, String& out) {
  bool exact = server.method() == HTTP_PUT;
  for (int i = 0; i < server.args(); i++) {
    const String& n = server.argName(i);
    if (exact ? n == name : n.equalsIgnoreCase(name)) {
      out = server.arg(i);
      return true;
    }
  }
  return false;
}

bool alpInt(const char* name, long& v) {
  String s;
  if (!alpArg(name, s)) return false;
  s.trim();
  char* end;
  v = strtol(s.c_str(), &end, 10);
  return s.length() > 0 && *end == 0;
}

bool alpDouble(const char* name, double& v) {
  String s;
  if (!alpArg(name, s)) return false;
  s.trim();
  char* end;
  v = strtod(s.c_str(), &end);
  return s.length() > 0 && *end == 0 && std::isfinite(v);
}

bool alpBool(const char* name, bool& v) {
  String s;
  if (!alpArg(name, s)) return false;
  s.trim();
  if (s.equalsIgnoreCase("true")) v = true;
  else if (s.equalsIgnoreCase("false")) v = false;
  else return false;
  return true;
}

void alpReply(const String& value, int err = 0, const char* msg = "") {
  uint32_t client = 0;
  long c;
  if (alpInt("ClientTransactionID", c) && c > 0) client = (uint32_t)c;
  String j = "{";
  if (value.length()) j += "\"Value\":" + value + ",";
  j += "\"ClientTransactionID\":" + String(client) + ",\"ServerTransactionID\":" + String(++alp::serverTxn);
  j += ",\"ErrorNumber\":" + String(err) + ",\"ErrorMessage\":\"" + msg + "\"}";
  server.send(200, "application/json", j);
}
void alpError(int err, const char* msg) { alpReply("", err, msg); }
void alpBad(const char* msg) { server.send(400, "text/plain", msg); }

String jstr(const String& s) { return "\"" + s + "\""; }   // names are restricted to safe characters
String jnum(double v, int decimals = 2) { return String(v, decimals); }
const char* jbool(bool b) { return b ? "true" : "false"; }

String uniqueId(int dev) {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toLowerCase();
  return "d3e0000" + String(dev) + "-0000-4000-8000-" + mac;
}

// ---- Switch device

// Read-only readings after the channel switches.
enum Reading { R_TEMP, R_RH, R_DP, R_VIN, R_COUNT };
const char* READ_NAME[R_COUNT] = {"Air temperature", "Humidity", "Dew point", "Supply voltage"};
const char* READ_DESC[R_COUNT] = {"Air temperature (C)", "Relative humidity (%)",
                                  "Dew point, or frost point below 0 C (C)", "12 V input voltage (V)"};
const double READ_MIN[R_COUNT] = {-50, 0, -80, 0}, READ_MAX[R_COUNT] = {60, 100, 60, 30};
const double READ_STEP[R_COUNT] = {0.1, 0.1, 0.1, 0.01};
int readingCount() { return VSENSE_PIN >= 0 ? R_COUNT : R_VIN; }
int switchCount() { return 2 * NUM_CH + readingCount(); }

float readingValue(int r) {
  switch (r) {
    case R_TEMP: return haveReading ? tempC : NAN;
    case R_RH: return haveReading ? rh : NAN;
    case R_DP: return haveReading ? condenseC : NAN;
    default: return vinV;
  }
}

double swMin(int id) { return id < 2 * NUM_CH ? 0 : READ_MIN[id - 2 * NUM_CH]; }
double swMax(int id) { return id < 2 * NUM_CH ? (id % 2 ? 1 : 100) : READ_MAX[id - 2 * NUM_CH]; }
double swStep(int id) { return id < 2 * NUM_CH ? 1 : READ_STEP[id - 2 * NUM_CH]; }

String swName(int id) {
  if (id < 2 * NUM_CH) return String(cfg.chName[id / 2]) + (id % 2 ? " auto" : " power");
  return READ_NAME[id - 2 * NUM_CH];
}

String swDesc(int id) {
  if (id < 2 * NUM_CH) {
    String ch = "CH" + String(id / 2 + 1) + " (" + cfg.chName[id / 2] + ")";
    return id % 2 ? ch + " automatic dew control: on = auto, off = held at its power setting"
                  : ch + " strap power, %. Setting it turns auto off";
  }
  return READ_DESC[id - 2 * NUM_CH];
}

// Value of a switch, NaN when a reading isn't available yet.
double swValue(int id) {
  if (id < 2 * NUM_CH) {
    int i = id / 2;
    if (id % 2) return overridePct[i] < 0 ? 1 : 0;
    return overridePct[i] >= 0 ? overridePct[i] : duty[i].pct;
  }
  float v = readingValue(id - 2 * NUM_CH);
  if (std::isnan(v)) return NAN;
  return dew::clampf(v, swMin(id), swMax(id));
}

void swSet(int id, double v) {
  int i = id / 2;
  if (id % 2) overridePct[i] = v >= 0.5 ? -1 : (overridePct[i] >= 0 ? overridePct[i] : duty[i].pct);
  else overridePct[i] = dew::clampf(roundf(v), 0, 100);
  updateDuties();
}

void handleSwitch(const String& m, bool get) {
  if (get && m == "maxswitch") return alpReply(String(switchCount()));
  long id;
  bool perSwitch = m == "canwrite" || m == "getswitch" || m == "getswitchdescription" || m == "getswitchname" ||
                   m == "getswitchvalue" || m == "minswitchvalue" || m == "maxswitchvalue" || m == "switchstep" ||
                   m == "setswitch" || m == "setswitchname" || m == "setswitchvalue";
  bool putMethod = m == "setswitch" || m == "setswitchname" || m == "setswitchvalue";
  if (!perSwitch) return alpBad("unknown method");
  if (get == putMethod) return alpBad("wrong HTTP method");
  if (!alpInt("Id", id)) return alpBad("Id missing or not a number");
  if (id < 0 || id >= switchCount()) return alpError(alp::INVALID_VALUE, "no switch with that Id");
  bool writable = id < 2 * NUM_CH;
  if (m == "canwrite") return alpReply(jbool(writable));
  if (m == "getswitchname") return alpReply(jstr(swName(id)));
  if (m == "getswitchdescription") return alpReply(jstr(swDesc(id)));
  if (m == "minswitchvalue") return alpReply(jnum(swMin(id)));
  if (m == "maxswitchvalue") return alpReply(jnum(swMax(id)));
  if (m == "switchstep") return alpReply(jnum(swStep(id)));
  if (m == "getswitchvalue" || m == "getswitch") {
    double v = swValue(id);
    if (std::isnan(v)) return alpError(alp::VALUE_NOT_SET, "no reading yet");
    return alpReply(m == "getswitch" ? String(jbool(v > swMin(id))) : jnum(v));
  }
  if (m == "setswitchname") return alpError(alp::NOT_IMPLEMENTED, "rename channels on the box's page");
  if (m == "setswitch") {
    bool state;
    if (!alpBool("State", state)) return alpBad("State missing or not true/false");
    if (!writable) return alpError(alp::NOT_IMPLEMENTED, "read-only");
    swSet(id, state ? swMax(id) : swMin(id));
    return alpReply("");
  }
  double v;   // setswitchvalue
  if (!alpDouble("Value", v)) return alpBad("Value missing or not a number");
  if (!writable) return alpError(alp::NOT_IMPLEMENTED, "read-only");
  if (v < swMin(id) || v > swMax(id)) return alpError(alp::INVALID_VALUE, "value out of range");
  swSet(id, v);
  alpReply("");
}

// ---- ObservingConditions device

const char* OC_DONE[] = {"temperature", "humidity", "dewpoint", "pressure"};
const char* OC_NONE[] = {"cloudcover", "rainrate", "skybrightness", "skyquality", "skytemperature",
                         "starfwhm", "winddirection", "windgust", "windspeed"};

bool ocImplemented(const String& s) {
  if (s == "pressure") return !std::isnan(pressureHpa);
  for (const char* n : OC_DONE)
    if (s == n) return true;
  return false;
}
bool ocKnown(const String& s) {
  for (const char* n : OC_DONE)
    if (s == n) return true;
  for (const char* n : OC_NONE)
    if (s == n) return true;
  return false;
}

void handleObsCond(const String& m, bool get) {
  if (m == "refresh") return get ? alpBad("wrong HTTP method") : alpReply("");
  if (m == "averageperiod") {
    if (get) return alpReply("0.0");
    double v;
    if (!alpDouble("AveragePeriod", v)) return alpBad("AveragePeriod missing or not a number");
    if (v != 0) return alpError(alp::INVALID_VALUE, "readings are not averaged: only 0 is allowed");
    return alpReply("");
  }
  if (!get) return alpBad("wrong HTTP method");
  if (m == "sensordescription" || m == "timesincelastupdate") {
    String s;
    if (!alpArg("SensorName", s)) return alpBad("SensorName missing");
    s.trim();
    s.toLowerCase();
    bool any = m == "timesincelastupdate" && s.length() == 0;
    if (!any && !ocKnown(s)) return alpError(alp::INVALID_VALUE, "unknown sensor name");
    if (!any && !ocImplemented(s)) return alpError(alp::NOT_IMPLEMENTED, "not measured");
    if (m == "sensordescription")
      return alpReply(jstr(s == "pressure" ? "BME280" : usingMaster ? "Master box's sensor" : sensorName()));
    unsigned long last = usingMaster ? fromMaster.lastMs : lastSensor;
    return alpReply(jnum((millis() - last) / 1000.0, 1));
  }
  if (ocKnown(m)) {
    if (!ocImplemented(m)) return alpError(alp::NOT_IMPLEMENTED, "not measured");
    float v = m == "temperature" ? tempC : m == "humidity" ? rh : m == "dewpoint" ? condenseC : pressureHpa;
    if (!haveReading || std::isnan(v)) return alpError(alp::VALUE_NOT_SET, "no reading yet");
    return alpReply(jnum(v));
  }
  alpBad("unknown method");
}

// ---- requests

String deviceJson(const char* name, const char* type, int dev) {
  return "{\"DeviceName\":" + jstr(String(cfg.name) + " " + name) + ",\"DeviceType\":\"" + type +
         "\",\"DeviceNumber\":0,\"UniqueID\":\"" + uniqueId(dev) + "\"}";
}

// Called for any URL the page's own handlers don't take; false if it isn't an Alpaca one.
bool alpacaHandle() {
  String u = server.uri();
  u.toLowerCase();
  bool get = server.method() == HTTP_GET, put = server.method() == HTTP_PUT;
  if (u.startsWith("/management/")) {
    if (!get) alpBad("wrong HTTP method");
    else if (u == "/management/apiversions") alpReply("[1]");
    else if (u == "/management/v1/description")
      alpReply("{\"ServerName\":\"Automatic Dew Controller (ADC)\",\"Manufacturer\":\"Astro imaging tools\","
               "\"ManufacturerVersion\":\"" FW_VERSION "\",\"Location\":" + jstr(cfg.name) + "}");
    else if (u == "/management/v1/configureddevices")
      alpReply("[" + deviceJson("straps", "Switch", alp::SWITCH) + "," +
               deviceJson("conditions", "ObservingConditions", alp::OBSCOND) + "]");
    else alpBad("unknown management request");
    return true;
  }
  if (!u.startsWith("/api/v1/")) return false;
  if (!get && !put) {
    alpBad("wrong HTTP method");
    return true;
  }
  int a = 8, b = u.indexOf('/', a), c = b < 0 ? -1 : u.indexOf('/', b + 1);
  if (c < 0) {
    alpBad("expected /api/v1/<device type>/<number>/<method>");
    return true;
  }
  String type = u.substring(a, b), number = u.substring(b + 1, c), m = u.substring(c + 1);
  int dev = type == "switch" ? alp::SWITCH : type == "observingconditions" ? alp::OBSCOND : -1;
  if (dev < 0 || number != "0") {
    alpBad("no such device");
    return true;
  }

  // methods every device has
  if (m == "connected") {
    if (get) return alpReply(jbool(alp::connected[dev])), true;
    bool v;
    if (!alpBool("Connected", v)) return alpBad("Connected missing or not true/false"), true;
    alp::connected[dev] = v;
    return alpReply(""), true;
  }
  if (m == "connect" || m == "disconnect") {
    if (get) return alpBad("wrong HTTP method"), true;
    alp::connected[dev] = m == "connect";
    return alpReply(""), true;
  }
  if (get && m == "connecting") return alpReply("false"), true;
  if (get && m == "description")
    return alpReply(dev == alp::SWITCH ? "\"Dew heater straps and readings\"" : "\"Automatic Dew Controller air sensor\""), true;
  if (get && m == "driverinfo") return alpReply("\"Automatic Dew Controller (ADC) firmware, built-in Alpaca server\""), true;
  if (get && m == "driverversion") return alpReply("\"" FW_VERSION "\""), true;
  if (get && m == "interfaceversion") return alpReply(dev == alp::SWITCH ? "2" : "1"), true;
  if (get && m == "name") return alpReply(jstr(String(cfg.name) + (dev == alp::SWITCH ? " straps" : " conditions"))), true;
  if (get && m == "supportedactions") return alpReply("[]"), true;
  if (put && (m == "action" || m == "commandblind" || m == "commandbool" || m == "commandstring"))
    return alpError(alp::NOT_IMPLEMENTED, "no custom actions"), true;

  // Readings and switches work whether or not a client has said Connected: after the box restarts
  // (an update, a power cut) the client still thinks it is connected and would otherwise be refused.
  if (dev == alp::SWITCH) handleSwitch(m, get);
  else handleObsCond(m, get);
  return true;
}
