// Automatic Dew Controller (ADC): one, two or three strap channels (a setting; DEW_CHANNELS is the default).
// An ESP32, ESP32-C3, S3 or S2 board + SHT31 or BME280 + one optocoupled MOSFET
// module per channel. Pins are chosen per chip below.
//
// Each channel's duty follows the spread between air temperature and the
// dew/frost point, with a per-channel maximum and an optional trickle when
// it's humid. If a channel is set to have a 10k NTC strap probe fitted, it
// instead holds the strap a set margin above the dew point, with an
// overheat cut-out; a broken probe falls back to air control. Probes are
// off by default. Outputs use slow time-proportional switching (2 s cycle).
// Outputs stay off until the first good reading; if the sensor fails they
// run at a fixed fallback duty, never off or full.
//
// WiFi: joins the home network; if that fails at boot, or none is set yet,
// it starts its own hotspot, ADC-<box name> (192.168.4.1). Until setup is
// done the hotspot is a captive portal that opens the setup page on a phone
// (setup_page.h). Phone page on port 80. Settings, WiFi details and passwords
// are saved on the board; the install web page sends the strap settings over
// USB (improv.ino). Firmware updates over WiFi once an update password is set.
//
// Role (settings, after a restart): standalone (default), master or remote.
// A master broadcasts its air readings over ESP-NOW; a remote uses them in
// place of its own sensor while they arrive, and goes back to its own sensor
// (or the fixed fallback) 60 s after they stop. See link_logic.h.
//
// Board: "ESP32 Dev Module" for the DevKit, "ESP32S3 Dev Module" or "ESP32S2 Dev Module" (USB CDC On Boot: Enabled)
// for an S3 or S2, or "ESP32C3 Dev Module" with USB CDC On Boot: Enabled for the Super Mini.
// (The C6 was dropped in 2.11.0: no gain for this job, and its build was nearest the space limit.)
// Libraries: Adafruit BME280 (2.x), Adafruit Unified Sensor. The SHT31 needs none.
// Sensor: found automatically, an SHT31 (0x44/0x45) first, then a BME280 (0x76/0x77).
// secrets.h is optional (copy secrets.example.h; it's gitignored): its values
// are the defaults until others are saved on the board. Release builds have none.

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <mbedtls/md.h>
#include "dew_logic.h"
#include "link_logic.h"
#include "page_head.h"
#include "web_page.h"
#include "setup_page.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
// Defaults for a box with nothing saved yet (secrets.h overrides them).
#ifndef WIFI_SSID
#define WIFI_SSID ""              // none: start the hotspot for setup
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif
#ifndef AP_PASSWORD
#define AP_PASSWORD "adc-setup"   // the setup hotspot's password until another is set
#endif
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""           // none: no updates over WiFi until one is set
#endif
// Key that signs master/remote packets; every box in a group needs the same
// one. Blank: the update password is used (or a fixed key if that's blank too).
#ifndef LINK_KEY
#define LINK_KEY ""
#endif

#define FW_VERSION "2.14.1"

// ======================= Fixed configuration =======================

// Number of strap channels in use, 1 to 3: a setting (Channels in use, after
// a restart). DEW_CHANNELS is only the default for a box with none saved.
#ifndef DEW_CHANNELS
#define DEW_CHANNELS 2
#endif
#if DEW_CHANNELS < 1 || DEW_CHANNELS > 3
#error "DEW_CHANNELS must be 1, 2 or 3"
#endif
const int MAX_CH = 3;
int NUM_CH = DEW_CHANNELS;      // set from the settings at boot, fixed until a restart
#if CONFIG_IDF_TARGET_ESP32C3
// Super Mini (and the ADC PCB). GPIO 0/1/10 aren't boot pins on the C3; 8/9 work for I2C because
// the sensor board's pull-ups hold them high at boot. The C3 has only five
// ADC1 pins, so CH3 has no strap probe input (-1).
const int PROBE_PIN[MAX_CH] = {3, 4, -1};  // strap thermistors (ADC1)
const int I2C_SDA = 8;
const int I2C_SCL = 9;
// The ADC PCB (hardware/adc-board, ESP32-C3-WROOM-02; build with
// -DDEW_PCB, i.e. BOARD=pcb tools/ota_upload.sh): CH2 moves to GPIO 6 so that
// GPIO 1 (ADC1) can read the 12 V input through a 75k/10k divider.
#ifdef DEW_PCB
const int OUT_PIN[MAX_CH] = {0, 6, 10};    // CH1 (secondary), CH2 (primary), CH3
const int VSENSE_PIN = 1;
const float VSENSE_SCALE = (75.0f + 10.0f) / 10.0f;
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_19_5dBm;   // module's own PCB antenna
#else
const int OUT_PIN[MAX_CH] = {0, 1, 10};    // CH1 (secondary), CH2 (primary), CH3
const int VSENSE_PIN = -1;                 // no supply voltage input
const float VSENSE_SCALE = 1.0f;
// The Super Mini's antenna is poor: it often fails to connect at full power
// (19.5 dBm), and 8.5 dBm gave a weak link on the bench.
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_13dBm;
#endif
#elif CONFIG_IDF_TARGET_ESP32
// Classic ESP32 DevKit. Never use 6-11 (flash) or the boot pins 0, 2, 5,
// 12, 15. GPIO 25/26 float low at boot, so the straps stay off.
// GPIO 27 also stays low at boot. 34 is input only, fine for a probe.
const int OUT_PIN[MAX_CH] = {25, 26, 27};    // CH1 (secondary), CH2 (primary), CH3
const int PROBE_PIN[MAX_CH] = {32, 33, 34};  // strap thermistors (ADC1: works with WiFi on)
const int I2C_SDA = 21;
const int I2C_SCL = 22;
const int VSENSE_PIN = -1;                   // no supply voltage input
const float VSENSE_SCALE = 1.0f;
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_19_5dBm;   // proper antenna
#elif CONFIG_IDF_TARGET_ESP32S3
// ESP32-S3 boards (Espressif DevKitC-1, S3 Super Mini and similar): pins every one
// of them has. Avoids the boot pins (0, 3, 45, 46), USB (19, 20), flash and PSRAM
// (26-37) and the DevKitC-1's RGB LED (38 or 48). 4/5/6 float low at boot, so the
// straps stay off. The probe inputs are on ADC1 (GPIO 1-10), which works with WiFi on.
const int OUT_PIN[MAX_CH] = {4, 5, 6};       // CH1 (secondary), CH2 (primary), CH3
const int PROBE_PIN[MAX_CH] = {1, 2, 7};     // strap thermistors (ADC1)
const int I2C_SDA = 8;
const int I2C_SCL = 9;
const int VSENSE_PIN = -1;                   // no supply voltage input
const float VSENSE_SCALE = 1.0f;
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_19_5dBm;
#elif CONFIG_IDF_TARGET_ESP32S2
// ESP32-S2 boards (LOLIN S2 Mini, Espressif Saola-1 and similar): the same pins as the S3,
// which every one of them has. Avoids the boot pins (0, 45, 46), USB (19, 20), flash
// (26-32), the S2 Mini's LED (15) and the Saola's RGB LED (18). Probes on ADC1 (GPIO 1-10).
const int OUT_PIN[MAX_CH] = {4, 5, 6};       // CH1 (secondary), CH2 (primary), CH3
const int PROBE_PIN[MAX_CH] = {1, 2, 7};     // strap thermistors (ADC1)
const int I2C_SDA = 8;
const int I2C_SCL = 9;
const int VSENSE_PIN = -1;                   // no supply voltage input
const float VSENSE_SCALE = 1.0f;
const wifi_power_t WIFI_TX_POWER = WIFI_POWER_19_5dBm;
#else
#error "Pins not set for this chip: add them here"
#endif

const unsigned long SENSOR_INTERVAL_MS = 5000;
// Strap probe divider: NTC from 3.3V to the pin, this resistor pin to GND.
const float PROBE_FIXED_OHMS = 10000.0f;
const float PROBE_SUPPLY_MV = 3300.0f;
const int PROBE_SAMPLES = 16;
const uint32_t PWM_CYCLE_MS = 2000;
const int FAILS_BEFORE_FALLBACK = 3;   // bad reads in a row before fallback
const float SMOOTHING_ALPHA = 0.3f;
const unsigned long WIFI_TIMEOUT_MS = 20000;      // to join a network
const unsigned long WIFI_LOST_MS = 120000;        // home WiFi gone this long: look again, then the hotspot
const unsigned long WIFI_RETRY_MS = 180000;       // on the hotspot: look for home WiFi this often
const unsigned long LOG_HEADER_EVERY = 60;
// SHT31 drying: if RH sits at 98%+ for 10 min, heat the sensor for 30 s and
// ignore it for 90 s while it cools. Readings stay at their last values.
const float DRY_SAT_RH = 98.0f;
const uint32_t DRY_SAT_MS = 600000, DRY_HEAT_MS = 30000, DRY_COOL_MS = 90000;

// ======================= Settings (saved on the board) =======================

struct Settings {
  char name[dlink::NAME_LEN];     // hostname, also the hotspot name
  float fallbackPct;             // duty when the sensor has failed
  float tempOffset;              // added to the air temperature: corrects a sensor warmed by the box
  dlink::Role role;               // standalone, master or remote (after a restart)
  uint8_t nch;                    // channels in use from the next restart
  char master[dlink::NAME_LEN];   // remote: the master's name, blank = any master
  char chName[MAX_CH][17];
  dew::ChannelSettings ch[MAX_CH];
} cfg;

Preferences prefs;

// WiFi details and passwords, saved on the board in their own namespace.
// Never sent back by the page or the API: only whether each one is set.
// Two home networks (such as the house and the garden): the box joins
// whichever it can see, the strongest if both.
struct Net {
  char ssid[33], pass[65], ssid2[33], pass2[65], ap[65], ota[65], link[65];
} net;

// First-time setup. A new box runs its hotspot as a captive portal: a phone
// that joins it opens the setup page by itself (setup_page.h). setupDone is
// saved once the page is finished; setupCheck means the home WiFi from setup
// hasn't been joined yet: if the box can't join it, setup comes back.
bool setupDone = false, setupCheck = false, joinFailed = false;

void loadNet() {
  strlcpy(net.ssid, WIFI_SSID, sizeof net.ssid);
  strlcpy(net.pass, WIFI_PASS, sizeof net.pass);
  strlcpy(net.ap, AP_PASSWORD, sizeof net.ap);
  strlcpy(net.ota, OTA_PASSWORD, sizeof net.ota);
  strlcpy(net.link, LINK_KEY, sizeof net.link);
  if (prefs.begin("net", true)) {
    strlcpy(net.ssid, prefs.getString("ssid", net.ssid).c_str(), sizeof net.ssid);
    strlcpy(net.pass, prefs.getString("pass", net.pass).c_str(), sizeof net.pass);
    strlcpy(net.ssid2, prefs.getString("ssid2", "").c_str(), sizeof net.ssid2);
    strlcpy(net.pass2, prefs.getString("pass2", "").c_str(), sizeof net.pass2);
    strlcpy(net.ap, prefs.getString("ap", net.ap).c_str(), sizeof net.ap);
    strlcpy(net.ota, prefs.getString("ota", net.ota).c_str(), sizeof net.ota);
    strlcpy(net.link, prefs.getString("link", net.link).c_str(), sizeof net.link);
    // No "done" saved: a box from before 2.11.0, or one whose WiFi was set over USB with
    // 2.14.0, which skipped the setup page. It's set up if it has its own hotspot password.
    setupDone = prefs.isKey("done") ? prefs.getBool("done")
                                    : net.ssid[0] && strlen(net.ap) >= 8 && strcmp(net.ap, "adc-setup") != 0;
    setupCheck = prefs.getBool("chk", false);
    prefs.end();
  } else {
    setupDone = net.ssid[0] != 0;
  }
  if (strlen(net.ap) < 8) strlcpy(net.ap, "adc-setup", sizeof net.ap);   // the hotspot needs 8+
}

void saveNet() {
  prefs.begin("net", false);
  prefs.putString("ssid", net.ssid);
  prefs.putString("pass", net.pass);
  prefs.putString("ssid2", net.ssid2);
  prefs.putString("pass2", net.pass2);
  prefs.putString("ap", net.ap);
  prefs.putString("ota", net.ota);
  prefs.putString("link", net.link);
  prefs.end();
}

void saveSetup() {
  prefs.begin("net", false);
  prefs.putBool("done", setupDone);
  prefs.putBool("chk", setupCheck);
  prefs.end();
}

const char* linkKey() { return net.link[0] ? net.link : net.ota[0] ? net.ota : "adc-link"; }

void setDefaults() {
  // A new box is named after the end of its MAC address, so two new boxes
  // on one network don't clash.
  uint64_t mac = ESP.getEfuseMac();
  snprintf(cfg.name, sizeof cfg.name, "adc-%02x%02x", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  cfg.fallbackPct = 50;
  cfg.tempOffset = 0;
  cfg.role = dlink::Role::Standalone;
  cfg.master[0] = 0;
  cfg.nch = NUM_CH;
  // CH1 is the main strap (a refractor's objective, or an SCT/RC's
  // secondary). CH2 starts disabled and capped at 40%: on an RC or SCT it's
  // the primary, where more heat causes tube currents. CH3 is for a guide
  // scope or finder. Everything can be changed on the settings page.
  const char* names[MAX_CH] = {"Secondary", "Primary", "Guide scope"};
  const dew::ChannelSettings defs[MAX_CH] = {
      {true, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f},
      {false, 7.0f, 2.0f, 40.0f, 0.0f, 85.0f},
      {false, 7.0f, 2.0f, 100.0f, 0.0f, 85.0f}};
  for (int i = 0; i < MAX_CH; i++) {   // all of them, so a channel added later has sensible values
    strlcpy(cfg.chName[i], NUM_CH == 1 && i == 0 ? "Strap" : names[i], sizeof cfg.chName[i]);
    cfg.ch[i] = defs[i];
  }
}

bool probePossible(int i) { return PROBE_PIN[i] >= 0; }

// Hostname: lowercase letters, digits and '-'. Channel names: also spaces.
// Restricting the characters also keeps them safe to put in JSON and HTML.
void cleanName(const String& in, char* out, size_t n, bool hostname) {
  String s;
  for (char c : in) {
    if (hostname) c = tolower(c);
    bool ok = isalnum((unsigned char)c) || c == '-' || (!hostname && (c == ' ' || c == '_'));
    if (ok && s.length() < n - 1) s += c;
  }
  s.trim();
  if (s.length() > 0) strlcpy(out, s.c_str(), n);   // empty: keep the old name
}

void sanitizeAll() {
  cfg.fallbackPct = dew::clampf(cfg.fallbackPct, 0, 100);
  cfg.tempOffset = dew::clampf(cfg.tempOffset, -10, 10);
  if ((uint8_t)cfg.role > (uint8_t)dlink::Role::Remote) cfg.role = dlink::Role::Standalone;
  if (cfg.nch < 1 || cfg.nch > MAX_CH) cfg.nch = NUM_CH;
  for (int i = 0; i < MAX_CH; i++) {
    dew::sanitize(cfg.ch[i]);
    if (!probePossible(i)) cfg.ch[i].probeFitted = false;   // no input pin for it
  }
}

String key(int i, const char* k) { return "c" + String(i) + k; }

void loadSettings() {
  bool saved = prefs.begin("dew", true);   // false: nothing saved yet
  if (saved) NUM_CH = constrain((int)prefs.getUChar("nch", DEW_CHANNELS), 1, MAX_CH);
  setDefaults();
  if (!saved) return;
  if (prefs.isKey("name")) cleanName(prefs.getString("name"), cfg.name, sizeof cfg.name, true);
  cfg.fallbackPct = prefs.getFloat("fallback", cfg.fallbackPct);
  cfg.tempOffset = prefs.getFloat("toff", cfg.tempOffset);
  cfg.role = (dlink::Role)prefs.getUChar("role", (uint8_t)cfg.role);
  if (prefs.isKey("master")) cleanName(prefs.getString("master"), cfg.master, sizeof cfg.master, true);
  for (int i = 0; i < MAX_CH; i++) {
    dew::ChannelSettings& c = cfg.ch[i];
    if (prefs.isKey(key(i, "name").c_str()))
      cleanName(prefs.getString(key(i, "name").c_str()), cfg.chName[i], sizeof cfg.chName[i], false);
    c.enabled    = prefs.getBool(key(i, "en").c_str(), c.enabled);
    c.offSpread  = prefs.getFloat(key(i, "off").c_str(), c.offSpread);
    c.fullSpread = prefs.getFloat(key(i, "full").c_str(), c.fullSpread);
    c.maxPct     = prefs.getFloat(key(i, "max").c_str(), c.maxPct);
    c.tricklePct = prefs.getFloat(key(i, "trk").c_str(), c.tricklePct);
    c.trickleRh  = prefs.getFloat(key(i, "trh").c_str(), c.trickleRh);
    c.probeFitted = prefs.getBool(key(i, "prb").c_str(), c.probeFitted);
    c.probeOff   = prefs.getFloat(key(i, "pof").c_str(), c.probeOff);
    c.probeFull  = prefs.getFloat(key(i, "pfu").c_str(), c.probeFull);
    c.maxStrapC  = prefs.getFloat(key(i, "tmx").c_str(), c.maxStrapC);
  }
  prefs.end();
  sanitizeAll();
}

void saveSettings() {
  prefs.begin("dew", false);
  prefs.putString("name", cfg.name);
  prefs.putFloat("fallback", cfg.fallbackPct);
  prefs.putFloat("toff", cfg.tempOffset);
  prefs.putUChar("role", (uint8_t)cfg.role);
  prefs.putUChar("nch", cfg.nch);
  prefs.putString("master", cfg.master);
  for (int i = 0; i < MAX_CH; i++) {
    const dew::ChannelSettings& c = cfg.ch[i];
    prefs.putString(key(i, "name").c_str(), cfg.chName[i]);
    prefs.putBool(key(i, "en").c_str(), c.enabled);
    prefs.putFloat(key(i, "off").c_str(), c.offSpread);
    prefs.putFloat(key(i, "full").c_str(), c.fullSpread);
    prefs.putFloat(key(i, "max").c_str(), c.maxPct);
    prefs.putFloat(key(i, "trk").c_str(), c.tricklePct);
    prefs.putFloat(key(i, "trh").c_str(), c.trickleRh);
    prefs.putBool(key(i, "prb").c_str(), c.probeFitted);
    prefs.putFloat(key(i, "pof").c_str(), c.probeOff);
    prefs.putFloat(key(i, "pfu").c_str(), c.probeFull);
    prefs.putFloat(key(i, "tmx").c_str(), c.maxStrapC);
  }
  prefs.end();
}

// ======================= Sensor and control state =======================

Adafruit_BME280 bme;
enum SensorType { SENSOR_NONE, SENSOR_SHT31, SENSOR_BME280 } sensorType = SENSOR_NONE;
dew::SensorDryer dryer(DRY_SAT_RH, DRY_SAT_MS, DRY_HEAT_MS, DRY_COOL_MS);
bool sensorFound = false;
uint8_t sensorAddr = 0;
int failCount = 0;
dew::Smoother tempAvg(SMOOTHING_ALPHA), rhAvg(SMOOTHING_ALPHA);

// Air readings and state. "own" is this box's sensor; the plain names below
// are the readings in use, which on a remote are the master's while the
// link is up (selectAir()).
struct Air {
  float t = NAN, rh = NAN, p = NAN, dp = NAN, spread = NAN;
  bool haveReading = false;   // a good reading since boot / since the last fault
  bool fault = false;         // sensor failed FAILS_BEFORE_FALLBACK times in a row
  const char* state = "WAIT";
} own;
bool haveReading = false, fault = false;
const char* stateName = "WAIT";
float tempC = NAN, rh = NAN, pressureHpa = NAN, condenseC = NAN, spread = NAN;

// Per-channel state; set to its starting values in setup().
float strapC[MAX_CH];          // strap probe temperature, NaN if none
bool overheat[MAX_CH];
dew::Smoother strapAvg[MAX_CH] = {dew::Smoother(0.5f), dew::Smoother(0.5f), dew::Smoother(0.5f)};
float overridePct[MAX_CH];     // -1 = auto. Not saved: a restart returns to auto.
dew::Duty duty[MAX_CH];
bool outOn[MAX_CH];
bool otaActive = false;

unsigned long lastSensor = 0;
unsigned long logLines = 0;

void setOutput(int i, bool on) {
  if (on == outOn[i]) return;
  outOn[i] = on;
  digitalWrite(OUT_PIN[i], on ? HIGH : LOW);
}

void allOff() {
  for (int i = 0; i < NUM_CH; i++) {
    duty[i] = {0, dew::Mode::Off};
    setOutput(i, false);
  }
}

const char* sensorName() {
  return sensorType == SENSOR_SHT31 ? "SHT31" : sensorType == SENSOR_BME280 ? "BME280" : "none";
}

// ---- SHT31, driven directly over I2C ----
bool shtCommand(uint8_t addr, uint16_t cmd) {
  Wire.beginTransmission(addr);
  Wire.write((uint8_t)(cmd >> 8));
  Wire.write((uint8_t)(cmd & 0xFF));
  return Wire.endTransmission() == 0;
}

// Single-shot measurement, high repeatability, no clock stretching.
bool shtRead(uint8_t addr, float& t, float& h) {
  if (!shtCommand(addr, 0x2400)) return false;
  delay(16);   // max measurement time 15.5 ms
  if (Wire.requestFrom(addr, (uint8_t)6) != 6) return false;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  return dew::sht3xDecode(b, t, h);
}

void shtHeater(bool on) {
  if (sensorType == SENSOR_SHT31) shtCommand(sensorAddr, on ? 0x306D : 0x3066);
}

bool initSensor() {
  dryer.phase = dew::DryPhase::Idle;
  dryer.saturated = false;
  const uint8_t shtAddrs[] = {0x44, 0x45};
  for (uint8_t addr : shtAddrs) {
    float t, h;
    if (shtCommand(addr, 0x30A2)) {   // soft reset (also turns the heater off)
      delay(2);
      if (shtRead(addr, t, h)) {
        sensorType = SENSOR_SHT31;
        sensorAddr = addr;
        return true;
      }
    }
  }
  const uint8_t bmeAddrs[] = {0x76, 0x77};
  for (uint8_t addr : bmeAddrs) {
    if (bme.begin(addr, &Wire)) {   // begin() also rejects a BMP280 (no humidity)
      // Forced mode, 1x oversampling, no filter: the sensor sleeps between
      // reads, which limits self-heating.
      bme.setSampling(Adafruit_BME280::MODE_FORCED,
                      Adafruit_BME280::SAMPLING_X1,   // temperature
                      Adafruit_BME280::SAMPLING_X1,   // pressure
                      Adafruit_BME280::SAMPLING_X1,   // humidity
                      Adafruit_BME280::FILTER_OFF);
      sensorType = SENSOR_BME280;
      sensorAddr = addr;
      return true;
    }
  }
  sensorType = SENSOR_NONE;
  return false;
}

// Average several ADC reads (calibrated millivolts) into a temperature.
float readProbe(int i) {
  uint32_t sum = 0;
  for (int k = 0; k < PROBE_SAMPLES; k++) sum += analogReadMilliVolts(PROBE_PIN[i]);
  float t = dew::ntcTempC(dew::ntcResistance(sum / (float)PROBE_SAMPLES, PROBE_SUPPLY_MV, PROBE_FIXED_OHMS));
  return dew::probePlausible(t, tempC) ? t : NAN;
}

// Supply voltage (boards with a divider on VSENSE_PIN), NaN otherwise.
float vinV = NAN;
dew::Smoother vinAvg(0.5f);
void readVin() {
  if (VSENSE_PIN < 0) return;
  uint32_t sum = 0;
  for (int k = 0; k < PROBE_SAMPLES; k++) sum += analogReadMilliVolts(VSENSE_PIN);
  vinV = vinAvg.update(sum / (float)PROBE_SAMPLES / 1000.0f * VSENSE_SCALE);
}

void readProbes() {
  for (int i = 0; i < NUM_CH; i++) {
    if (!cfg.ch[i].probeFitted) {   // no probe wired: never read the floating pin
      strapAvg[i].reset();
      strapC[i] = NAN;
      overheat[i] = false;
      continue;
    }
    float t = readProbe(i);
    if (std::isnan(t)) {
      if (!std::isnan(strapC[i])) Serial.printf("# CH%d strap probe lost: air control\n", i + 1);
      strapAvg[i].reset();
      strapC[i] = NAN;
    } else {
      if (std::isnan(strapC[i])) Serial.printf("# CH%d strap probe found\n", i + 1);
      strapC[i] = strapAvg[i].update(t);
    }
    bool was = overheat[i];
    overheat[i] = dew::overheatState(was, strapC[i], cfg.ch[i].maxStrapC);
    if (overheat[i] != was)
      Serial.printf("# CH%d %s (strap %.1f C)\n", i + 1, overheat[i] ? "overheat: off" : "overheat cleared", strapC[i]);
  }
}

void updateDuties() {
  for (int i = 0; i < NUM_CH; i++) {
    float strapSpread = (haveReading && !std::isnan(strapC[i])) ? strapC[i] - condenseC : NAN;
    duty[i] = dew::channelDuty(cfg.ch[i], overridePct[i], fault, haveReading,
                               spread, rh, cfg.fallbackPct, strapSpread, overheat[i]);
  }
}

void logLine(unsigned long now) {
  if (logLines++ % LOG_HEADER_EVERY == 0) {
    Serial.print("ms,temp_c,rh_pct,dew_c,spread_c");
    for (int i = 0; i < NUM_CH; i++) Serial.printf(",strap%d_c", i + 1);
    for (int i = 0; i < NUM_CH; i++) Serial.printf(",ch%d_pct", i + 1);
    Serial.println(",state");
  }
  Serial.printf("%lu,%.1f,%.1f,%.1f,%.1f", now, tempC, rh, condenseC, spread);
  for (int i = 0; i < NUM_CH; i++) Serial.printf(",%.1f", strapC[i]);
  for (int i = 0; i < NUM_CH; i++) Serial.printf(",%.0f", duty[i].pct);
  Serial.printf(",%s\n", stateName);
}

void selectAir(unsigned long now);

void sensorCycle(unsigned long now) {
  readProbes();
  readVin();
  if (!sensorFound) {
    sensorFound = initSensor();
    if (sensorFound) Serial.printf("# %s found at 0x%02X\n", sensorName(), sensorAddr);
  }

  // Drying a saturated SHT31: skip readings, keep the last values.
  if (sensorFound && dryer.phase != dew::DryPhase::Idle) {
    dew::DryPhase ph = dryer.update(now, NAN);
    shtHeater(ph == dew::DryPhase::Heating);
    own.state = ph == dew::DryPhase::Idle ? (own.haveReading ? "OK" : "WAIT") : "DRYING";
  } else {
    float t = NAN, h = NAN, p = NAN;
    bool ok = false;
    if (sensorFound && sensorType == SENSOR_SHT31) {
      ok = shtRead(sensorAddr, t, h) && dew::readingValid(t, h);
    } else if (sensorFound && sensorType == SENSOR_BME280 && bme.takeForcedMeasurement()) {
      t = bme.readTemperature();
      h = bme.readHumidity();
      p = bme.readPressure() / 100.0f;
      ok = dew::readingValid(t, h);
    }

    if (ok) {
      float rawH = h;   // the dryer watches the sensor's own humidity
      dew::correctAir(t, h, cfg.tempOffset, t, h);
      failCount = 0;
      own.fault = false;
      own.haveReading = true;
      own.t = tempAvg.update(t);
      own.rh = rhAvg.update(h);
      own.p = p;
      own.dp = dew::condensationPoint(own.t, own.rh);
      own.spread = own.t - own.dp;
      own.state = "OK";
      if (sensorType == SENSOR_SHT31 && dryer.update(now, rawH) == dew::DryPhase::Heating) {
        shtHeater(true);
        own.state = "DRYING";
        Serial.println("# Sensor saturated: heating it to dry it out");
      }
    } else {
      if (failCount < FAILS_BEFORE_FALLBACK) failCount++;
      if (failCount >= FAILS_BEFORE_FALLBACK) {
        own.fault = true;
        own.haveReading = false;
        tempAvg.reset();
        rhAvg.reset();
        own.t = own.rh = own.p = own.dp = own.spread = NAN;
        sensorFound = false;   // re-initialise next cycle
        own.state = "FALLBACK";
      } else {
        // Brief glitch: keep the last values. Before the first reading, stay off.
        own.state = own.haveReading ? "HOLD" : "WAIT";
      }
    }
  }
  selectAir(now);
  updateDuties();
  logLine(now);
}

void updateOutputs(unsigned long now) {
  for (int i = 0; i < NUM_CH; i++) {
    // Offset each channel by part of the cycle so they don't switch together.
    setOutput(i, dew::slowPwmOn(now, duty[i].pct, PWM_CYCLE_MS, i * PWM_CYCLE_MS / NUM_CH));
  }
}

// ======================= WiFi, web page, OTA =======================

WebServer server(80);
enum WifiState { WIFI_CONNECTING, WIFI_STA_UP, WIFI_AP_UP } wifiState = WIFI_CONNECTING;
int wifiTry = 1;                  // the saved network being joined or in use: 1 or 2
bool triedOther = false;          // this round has tried both
unsigned long wifiLostAt = 0;     // when the home WiFi dropped (0: it hasn't)
unsigned long lastRetry = 0;      // on the hotspot: last look for home WiFi
int retryFails = 0;               // joins from the hotspot that failed: look less often
bool retryScan = false;           // a look is under way
unsigned long wifiStart = 0;
bool servicesStarted = false;
// ASCOM Alpaca (alpaca.ino)
bool alpacaHandle();
void alpacaBegin();
void alpacaLoop();

// ======================= Master/remote link (ESP-NOW) =======================

dlink::Role role = dlink::Role::Standalone;   // as at boot; a new setting needs a restart
bool linkUp = false;
uint32_t linkBoot = 0, linkSeq = 0;
unsigned long lastLinkSend = 0;
const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Packets arrive on the WiFi task: the callback only queues them, and
// linkLoop() checks and uses them on the main loop.
using dlink::RxPacket;
const int RX_SLOTS = 4;
RxPacket rxQueue[RX_SLOTS];
volatile int rxHead = 0, rxTail = 0;
portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;

// Remote: what it last heard from its master.
struct {
  bool heard = false;
  unsigned long lastMs = 0;
  int8_t rssi = 0;
  dlink::MasterMsg msg;
  dlink::ReplayGuard guard;
} fromMaster;
bool usingMaster = false;
bool searching = false;          // remote hotspot hopping channels to find the master
unsigned long searchStart = 0;
int hopCh = 0;

// Master: the remotes it has heard from.
const int MAX_REMOTES = 4;
struct RemoteInfo {
  bool used = false;
  unsigned long lastMs = 0;
  int8_t rssi = 0;             // signal of the remote's packet at the master
  dlink::RemoteMsg msg;
  dlink::ReplayGuard guard;
} remotes[MAX_REMOTES];

void linkSign(const uint8_t* data, size_t len, uint8_t* out) {
  uint8_t full[32];
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                  (const uint8_t*)linkKey(), strlen(linkKey()), data, len, full);
  memcpy(out, full, dlink::MAC_LEN);
}

void onLinkRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len <= 0 || len > dlink::MAX_PACKET) return;
  portENTER_CRITICAL(&rxMux);
  int next = (rxHead + 1) % RX_SLOTS;
  if (next != rxTail) {   // full: drop it, another comes in 5 s
    RxPacket& p = rxQueue[rxHead];
    memcpy(p.data, data, len);
    p.len = len;
    p.rssi = info && info->rx_ctrl ? info->rx_ctrl->rssi : 0;
    rxHead = next;
  }
  portEXIT_CRITICAL(&rxMux);
}

void linkSend(uint8_t* buf, size_t bodyLen) {
  if (!linkUp) return;
  linkSign(buf, bodyLen, buf + bodyLen);
  esp_now_send(BROADCAST, buf, bodyLen + dlink::MAC_LEN);
}

// (Re)start ESP-NOW on the WiFi interface in use. Called whenever the WiFi
// mode changes, since that can stop it.
void linkBegin() {
  if (role == dlink::Role::Standalone) return;
  if (linkUp) esp_now_deinit();
  linkUp = false;
  if (esp_now_init() != ESP_OK) {
    Serial.println("# Link: ESP-NOW failed to start");
    return;
  }
  esp_now_register_recv_cb(onLinkRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6);
  peer.channel = 0;   // whatever channel the radio is on
  peer.ifidx = wifiState == WIFI_AP_UP ? WIFI_IF_AP : WIFI_IF_STA;
  peer.encrypt = false;   // packets are signed instead (broadcast can't be encrypted)
  esp_now_add_peer(&peer);
  linkUp = true;
  Serial.printf("# Link: %s on WiFi channel %d\n", dlink::roleName(role), WiFi.channel());
}

void masterSend() {
  uint8_t buf[sizeof(dlink::MasterMsg) + dlink::MAC_LEN];
  dlink::MasterMsg& m = *reinterpret_cast<dlink::MasterMsg*>(buf);
  dlink::fillHeader(m.h, dlink::TYPE_MASTER, linkBoot, ++linkSeq, cfg.name, "");
  m.t = tempC; m.rh = rh; m.p = pressureHpa; m.dp = condenseC; m.spread = spread;
  m.state = (uint8_t)dlink::stateCode(stateName);
  m.haveReading = haveReading ? 1 : 0;
  linkSend(buf, sizeof m);
}

void remoteReply() {
  uint8_t buf[sizeof(dlink::RemoteMsg) + dlink::MAC_LEN];
  dlink::RemoteMsg& m = *reinterpret_cast<dlink::RemoteMsg*>(buf);
  dlink::fillHeader(m.h, dlink::TYPE_REMOTE, linkBoot, ++linkSeq, cfg.name, fromMaster.msg.h.from);
  m.rssi = fromMaster.rssi;
  m.usingMaster = usingMaster ? 1 : 0;
  m.ownState = (uint8_t)dlink::stateCode(own.state);
  m.ownT = own.t; m.ownRh = own.rh; m.ownSpread = own.spread;
  m.uptime = millis() / 1000;
  memset(m.fw, 0, sizeof m.fw);
  strncpy(m.fw, FW_VERSION, sizeof m.fw - 1);
  m.nch = NUM_CH;
  memset(m.ch, 0, sizeof m.ch);
  for (int i = 0; i < NUM_CH; i++) {
    m.ch[i].en = cfg.ch[i].enabled;
    m.ch[i].duty = (uint8_t)lroundf(duty[i].pct);
    m.ch[i].mode = (uint8_t)duty[i].mode;
  }
  linkSend(buf, sizeof m);
}

void handlePacket(const dlink::RxPacket& p, unsigned long now) {
  uint8_t type;
  if (!dlink::headerOk(p.data, p.len, type)) return;
  int body = p.len - dlink::MAC_LEN;
  uint8_t mac[dlink::MAC_LEN];
  linkSign(p.data, body, mac);
  if (!dlink::macEqual(mac, p.data + body)) return;   // wrong key or damaged
  const dlink::Header& h = *reinterpret_cast<const dlink::Header*>(p.data);
  if (!strcmp(h.from, cfg.name)) return;              // our own name: ignore

  if (role == dlink::Role::Remote && type == dlink::TYPE_MASTER) {
    if (!dlink::masterMatches(cfg.master, h.from)) return;
    if (!fromMaster.guard.accept(h.boot, h.seq)) return;
    if (!fromMaster.heard || (uint32_t)(now - fromMaster.lastMs) >= dlink::LOST_AFTER_MS)
      Serial.printf("# Link: hearing master %s (%d dBm, channel %d)\n", h.from, p.rssi, WiFi.channel());
    memcpy(&fromMaster.msg, p.data, sizeof fromMaster.msg);
    fromMaster.heard = true;
    fromMaster.lastMs = now;
    fromMaster.rssi = p.rssi;
    remoteReply();
  } else if (role == dlink::Role::Master && type == dlink::TYPE_REMOTE) {
    if (strcmp(h.to, cfg.name)) return;               // a reply to another master
    int slot = -1;   // this remote's entry, else a free one, else the longest silent
    for (int i = 0; i < MAX_REMOTES && slot < 0; i++)
      if (remotes[i].used && !strcmp(remotes[i].msg.h.from, h.from)) slot = i;
    for (int i = 0; i < MAX_REMOTES && slot < 0; i++)
      if (!remotes[i].used) slot = i;
    if (slot < 0) {
      slot = 0;
      for (int i = 1; i < MAX_REMOTES; i++)
        if ((int32_t)(remotes[i].lastMs - remotes[slot].lastMs) < 0) slot = i;
      remotes[slot] = RemoteInfo();
    }
    RemoteInfo& r = remotes[slot];
    if (!r.guard.accept(h.boot, h.seq)) return;
    if (!r.used || (uint32_t)(now - r.lastMs) >= dlink::LOST_AFTER_MS)
      Serial.printf("# Link: remote %s answering (%d dBm)\n", h.from, p.rssi);
    memcpy(&r.msg, p.data, sizeof r.msg);
    r.used = true;
    r.lastMs = now;
    r.rssi = p.rssi;
  }
}

bool masterFresh(unsigned long now) {
  return dlink::fresh(fromMaster.heard, fromMaster.lastMs, now);
}

// Which readings drive the straps: on a remote, the master's while the link is
// up and the master has a reading; otherwise this box's own sensor.
void selectAir(unsigned long now) {
  bool useM = role == dlink::Role::Remote &&
              dlink::useMaster(masterFresh(now), fromMaster.msg.haveReading);
  if (useM != usingMaster)
    Serial.printf("# Link: %s\n", useM ? "using the master's readings" : "master lost: using own sensor");
  usingMaster = useM;
  if (useM) {
    const dlink::MasterMsg& m = fromMaster.msg;
    tempC = m.t; rh = m.rh; pressureHpa = m.p; condenseC = m.dp; spread = m.spread;
    haveReading = true;
    fault = false;
    stateName = dlink::stateName((dlink::State)m.state);
  } else {
    tempC = own.t; rh = own.rh; pressureHpa = own.p; condenseC = own.dp; spread = own.spread;
    haveReading = own.haveReading;
    fault = own.fault;
    stateName = own.state;
  }
}

void linkLoop(unsigned long now) {
  if (role == dlink::Role::Standalone) return;
  for (;;) {
    RxPacket p;
    bool got = false;
    portENTER_CRITICAL(&rxMux);
    if (rxTail != rxHead) {
      p = rxQueue[rxTail];
      rxTail = (rxTail + 1) % RX_SLOTS;
      got = true;
    }
    portEXIT_CRITICAL(&rxMux);
    if (!got) break;
    handlePacket(p, now);
  }

  if (role == dlink::Role::Master && now - lastLinkSend >= dlink::SEND_EVERY_MS) {
    lastLinkSend = now;
    masterSend();
  }

  // A remote running its own hotspot (no home WiFi) sits on one channel; the
  // master may be on another. With nobody on the hotspot, try each channel
  // in turn until the master is heard. On home WiFi the router sets the
  // channel, and the master on the same router is already on it.
  if (role == dlink::Role::Remote && linkUp) {
    bool hop = wifiState == WIFI_AP_UP && !masterFresh(now) && WiFi.softAPgetStationNum() == 0 && !retryScan;
    if (hop && !searching) {
      searching = true;
      searchStart = now;
      Serial.println("# Link: searching channels for the master");
    }
    if (!hop) searching = false;
    if (searching) {
      int ch = dlink::hopChannel(now - searchStart);
      if (ch != hopCh) {
        hopCh = ch;
        esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      }
    }
  }
}

// A string safe inside JSON quotes (WiFi names can hold any character).
String jsonEsc(const char* in) {
  String o;
  for (const char* c = in; *c; c++) {
    if (*c == '"' || *c == '\\') { o += '\\'; o += *c; }
    else if ((uint8_t)*c < 0x20) { char u[8]; snprintf(u, sizeof u, "\\u%04x", (uint8_t)*c); o += u; }
    else o += *c;
  }
  return o;
}

String num(float v, int decimals = 1) {
  return std::isnan(v) ? String("null") : String(v, decimals);
}

// Link fields for /api/status (added in 2.6.0; nothing existing changed).
// Remote: "link" with the master it hears and its own sensor. Master: "remotes".
String linkStatusJson(unsigned long now) {
  String j = ",\"wch\":" + String(WiFi.channel());
  if (role == dlink::Role::Remote) {
    bool heard = fromMaster.heard;
    j += ",\"link\":{\"master\":\"" + String(heard ? fromMaster.msg.h.from : "") + "\"";
    j += ",\"want\":\"" + String(cfg.master) + "\"";
    j += ",\"up\":" + String(masterFresh(now) ? "true" : "false");
    j += ",\"using\":" + String(usingMaster ? "true" : "false");
    j += ",\"age\":" + (heard ? String((now - fromMaster.lastMs) / 1000) : String("null"));
    j += ",\"rssi\":" + (heard ? String(fromMaster.rssi) : String("null"));
    j += ",\"searching\":" + String(searching ? "true" : "false");
    j += ",\"own\":{\"state\":\"" + String(own.state) + "\",\"t\":" + num(own.t) + ",\"rh\":" + num(own.rh);
    j += ",\"dp\":" + num(own.dp) + ",\"spread\":" + num(own.spread) + "}}";
  } else if (role == dlink::Role::Master) {
    j += ",\"remotes\":[";
    bool first = true;
    for (const RemoteInfo& r : remotes) {
      if (!r.used) continue;
      const dlink::RemoteMsg& m = r.msg;
      j += first ? "" : ",";
      first = false;
      j += "{\"name\":\"" + String(m.h.from) + "\",\"up\":" + (dlink::fresh(true, r.lastMs, now) ? "true" : "false");
      j += ",\"age\":" + String((now - r.lastMs) / 1000) + ",\"rssi\":" + String(r.rssi) + ",\"rrssi\":" + String(m.rssi);
      j += ",\"using\":" + String(m.usingMaster ? "true" : "false");
      j += ",\"own\":\"" + String(dlink::stateName((dlink::State)m.ownState)) + "\",\"ownspread\":" + num(m.ownSpread);
      j += ",\"fw\":\"" + String(m.fw) + "\",\"uptime\":" + String(m.uptime) + ",\"ch\":[";
      for (int i = 0; i < m.nch && i < 3; i++) {
        j += i ? "," : "";
        j += "{\"en\":" + String(m.ch[i].en ? "true" : "false") + ",\"duty\":" + String(m.ch[i].duty);
        j += ",\"mode\":\"" + String(dew::modeName((dew::Mode)m.ch[i].mode)) + "\"}";
      }
      j += "]}";
    }
    j += "]";
  }
  return j;
}

void handleStatus() {
  String j;
  j.reserve(1200);
  j += "{\"name\":\"" + String(cfg.name) + "\",\"fw\":\"" FW_VERSION "\",\"state\":\"" + stateName + "\"";
  j += ",\"sensor\":\"" + String(sensorName()) + "\"";
  j += ",\"t\":" + num(tempC) + ",\"rh\":" + num(rh) + ",\"p\":" + num(pressureHpa);
  j += ",\"dp\":" + num(condenseC) + ",\"spread\":" + num(spread);
  j += ",\"uptime\":" + String(millis() / 1000);
  j += ",\"wifi\":\"" + String(wifiState == WIFI_AP_UP ? "AP" : "STA") + "\"";
  j += ",\"ip\":\"" + (wifiState == WIFI_AP_UP ? WiFi.softAPIP() : WiFi.localIP()).toString() + "\"";
  j += ",\"rssi\":" + String(WiFi.RSSI());
  j += ",\"vin\":" + num(vinV, 2);
  j += ",\"role\":\"" + String(dlink::roleName(role)) + "\"";
  if (role != dlink::Role::Standalone) j += linkStatusJson(millis());
  j += ",\"ch\":[";
  for (int i = 0; i < NUM_CH; i++) {
    if (i) j += ",";
    j += "{\"name\":\"" + String(cfg.chName[i]) + "\",\"en\":" + (cfg.ch[i].enabled ? "true" : "false");
    j += ",\"duty\":" + num(duty[i].pct, 0) + ",\"mode\":\"" + dew::modeName(duty[i].mode) + "\"";
    j += ",\"ovr\":" + String((int)overridePct[i]) + ",\"max\":" + num(cfg.ch[i].maxPct, 0);
    j += ",\"prb\":" + String(cfg.ch[i].probeFitted ? "true" : "false");
    j += ",\"st\":" + num(strapC[i]) + ",\"hot\":" + (overheat[i] ? "true" : "false") + "}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

// The hotspot's name: ADC-<box name>, so it stands out in a phone's WiFi list,
// or the box name alone if it already starts with "adc" (adc-rc6, not ADC-adc-rc6).
String apName() {
  return strncasecmp(cfg.name, "adc", 3) == 0 ? String(cfg.name) : "ADC-" + String(cfg.name);
}

String settingsJson() {
  String j = "{\"name\":\"" + String(cfg.name) + "\",\"fallback\":" + num(cfg.fallbackPct, 0);
  j += ",\"toff\":" + num(cfg.tempOffset);
  j += ",\"nch\":" + String(cfg.nch) + ",\"nchnow\":" + String(NUM_CH) + ",\"maxch\":" + String(MAX_CH);
  j += ",\"setup\":" + String(setupDone ? "true" : "false") + ",\"apdefault\":" + String(strcmp(net.ap, "adc-setup") == 0 ? "true" : "false");
  j += ",\"hotspot\":\"" + jsonEsc(apName().c_str()) + "\"";
  j += ",\"role\":\"" + String(dlink::roleName(cfg.role)) + "\",\"master\":\"" + String(cfg.master) + "\",\"ch\":[";
  for (int i = 0; i < NUM_CH; i++) {
    const dew::ChannelSettings& c = cfg.ch[i];
    if (i) j += ",";
    j += "{\"name\":\"" + String(cfg.chName[i]) + "\",\"en\":" + (c.enabled ? "true" : "false");
    j += ",\"off\":" + num(c.offSpread) + ",\"full\":" + num(c.fullSpread);
    j += ",\"max\":" + num(c.maxPct, 0) + ",\"trk\":" + num(c.tricklePct, 0) + ",\"trh\":" + num(c.trickleRh, 0);
    j += ",\"prb\":" + String(c.probeFitted ? "true" : "false");
    j += ",\"pin\":" + String(probePossible(i) ? "true" : "false");
    j += ",\"pof\":" + num(c.probeOff) + ",\"pfu\":" + num(c.probeFull) + ",\"tmx\":" + num(c.maxStrapC, 0) + "}";
  }
  return j + "]}";
}

void handleGetSettings() { server.send(200, "application/json", settingsJson()); }

// Applies any settings given by name (the page's form, or the install page over
// USB, see adcset in improv.ino). has(k) says whether k was given, arg(k) is its value.
template <typename Has, typename Arg>
void applySettings(Has has, Arg arg) {
  if (has("name")) cleanName(arg("name"), cfg.name, sizeof cfg.name, true);
  if (has("fallback")) cfg.fallbackPct = arg("fallback").toFloat();
  if (has("toff")) cfg.tempOffset = arg("toff").toFloat();
  if (has("nch")) cfg.nch = arg("nch").toInt();
  if (has("role")) {
    String r = arg("role");
    cfg.role = r == "master" ? dlink::Role::Master : r == "remote" ? dlink::Role::Remote : dlink::Role::Standalone;
  }
  if (has("master")) {
    String m = arg("master");
    m.trim();
    if (m.length() == 0) cfg.master[0] = 0;   // blank: any master
    else cleanName(m, cfg.master, sizeof cfg.master, true);
  }
  for (int i = 0; i < MAX_CH; i++) {   // also channels not in use yet (the installer sets them before a restart)
    dew::ChannelSettings& c = cfg.ch[i];
    String p = "c" + String(i);
    if (has(p + "name")) cleanName(arg(p + "name"), cfg.chName[i], sizeof cfg.chName[i], false);
    if (has(p + "en"))   c.enabled = arg(p + "en") == "1";
    if (has(p + "off"))  c.offSpread = arg(p + "off").toFloat();
    if (has(p + "full")) c.fullSpread = arg(p + "full").toFloat();
    if (has(p + "max"))  c.maxPct = arg(p + "max").toFloat();
    if (has(p + "trk"))  c.tricklePct = arg(p + "trk").toFloat();
    if (has(p + "trh"))  c.trickleRh = arg(p + "trh").toFloat();
    if (has(p + "prb"))  c.probeFitted = arg(p + "prb") == "1";
    if (has(p + "pof"))  c.probeOff = arg(p + "pof").toFloat();
    if (has(p + "pfu"))  c.probeFull = arg(p + "pfu").toFloat();
    if (has(p + "tmx"))  c.maxStrapC = arg(p + "tmx").toFloat();
  }
  sanitizeAll();
  saveSettings();
  updateDuties();
  Serial.println("# Settings saved");
}

void handlePostSettings() {
  applySettings([](const String& k) { return server.hasArg(k); }, [](const String& k) { return server.arg(k); });
  server.send(200, "application/json", settingsJson());
}

// Network settings. Passwords are never sent back, only whether each is set.
// Once an update password is set, every change here needs it ("cur"), so
// nobody on the network can take over the box's updates or WiFi.
String netJson() {
  String j = "{\"ssid\":\"" + jsonEsc(net.ssid) + "\",\"pass\":" + (net.pass[0] ? "true" : "false");
  j += ",\"ssid2\":\"" + jsonEsc(net.ssid2) + "\",\"pass2\":" + (net.pass2[0] ? "true" : "false");
  j += ",\"on\":\"" + jsonEsc(wifiState == WIFI_STA_UP ? WiFi.SSID().c_str() : "") + "\"";
  j += ",\"apdefault\":" + String(strcmp(net.ap, "adc-setup") == 0 ? "true" : "false");
  j += ",\"ota\":" + String(net.ota[0] ? "true" : "false");
  j += ",\"link\":" + String(net.link[0] ? "true" : "false") + "}";
  return j;
}

void handleGetNet() { server.send(200, "application/json", netJson()); }

void handlePostNet() {
  if (net.ota[0] && server.arg("cur") != net.ota) {
    server.send(403, "text/plain", "The current update password is needed to change these");
    return;
  }
  String ap = server.arg("ap");
  if (ap.length() && (ap.length() < 8 || ap.length() > 64)) {
    server.send(400, "text/plain", "The hotspot password needs 8 to 64 characters");
    return;
  }
  if (server.hasArg("ssid")) {
    String ssid = server.arg("ssid");
    ssid.trim();
    strlcpy(net.ssid, ssid.c_str(), sizeof net.ssid);
    if (ssid.length() == 0) net.pass[0] = 0;
  }
  if (server.arg("pass").length()) strlcpy(net.pass, server.arg("pass").c_str(), sizeof net.pass);
  if (server.hasArg("ssid2")) {
    String ssid = server.arg("ssid2");
    ssid.trim();
    strlcpy(net.ssid2, ssid.c_str(), sizeof net.ssid2);
    if (ssid.length() == 0) net.pass2[0] = 0;
  }
  if (server.arg("pass2").length()) strlcpy(net.pass2, server.arg("pass2").c_str(), sizeof net.pass2);
  if (ap.length()) strlcpy(net.ap, ap.c_str(), sizeof net.ap);
  if (server.arg("ota").length()) strlcpy(net.ota, server.arg("ota").c_str(), sizeof net.ota);
  if (server.arg("link").length()) strlcpy(net.link, server.arg("link").c_str(), sizeof net.link);
  saveNet();
  Serial.println("# Network settings saved: restart to use them");
  server.send(200, "application/json", netJson());
}

// ---- First-time setup (setup_page.h)
unsigned long restartAt = 0;   // a restart asked for by a page, once its reply has gone
DNSServer dns;
bool dnsOn = false;

bool updatePasswordOk() {
  if (!net.ota[0] || server.arg("cur") == net.ota) return true;
  server.send(403, "text/plain", "The current update password is needed");
  return false;
}

void handleGetSetup() {
  String j = "{\"done\":" + String(setupDone ? "true" : "false") + ",\"failed\":" + (joinFailed ? "true" : "false");
  j += ",\"wifi\":\"" + String(wifiState == WIFI_AP_UP ? "AP" : "STA") + "\"";
  j += ",\"net\":" + netJson() + ",\"set\":" + settingsJson() + "}";
  server.send(200, "application/json", j);
}

// Home WiFi networks nearby. The scan runs in the background: the page asks
// again while it answers {"busy":true}.
void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { server.send(200, "application/json", "{\"busy\":true}"); return; }
  if (n < 0 || server.hasArg("again")) {
    WiFi.scanDelete();
    if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);   // scanning needs the station side
    WiFi.scanNetworks(true);
    server.send(200, "application/json", "{\"busy\":true}");
    return;
  }
  String j = "{\"nets\":[";
  int shown = 0;
  for (int i = 0; i < n && shown < 25; i++) {
    String ss = WiFi.SSID(i);
    if (!ss.length()) continue;
    bool dup = false;   // one entry per name: the strongest (they come strongest first)
    for (int k = 0; k < i && !dup; k++) dup = WiFi.SSID(k) == ss && WiFi.RSSI(k) >= WiFi.RSSI(i);
    if (dup) continue;
    j += String(shown++ ? "," : "") + "{\"s\":\"" + jsonEsc(ss.c_str()) + "\",\"r\":" + String(WiFi.RSSI(i));
    j += ",\"o\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  server.send(200, "application/json", j + "]}");
}

// Saves the whole setup page in one go, then restarts to use it.
void handlePostSetup() {
  if (setupDone) { server.send(409, "text/plain", "This box is already set up"); return; }
  if (!updatePasswordOk()) return;
  String ap = server.arg("ap");
  if (ap.length() && (ap.length() < 8 || ap.length() > 64)) {
    server.send(400, "text/plain", "The hotspot password needs 8 to 64 characters");
    return;
  }
  if (!ap.length() && strcmp(net.ap, "adc-setup") == 0) {
    server.send(400, "text/plain", "Choose your own hotspot password");
    return;
  }
  String ssid = server.arg("ssid");
  ssid.trim();
  if (ssid.length() > 32 || server.arg("pass").length() > 64) {
    server.send(400, "text/plain", "The WiFi name or password is too long");
    return;
  }
  if (ssid != net.ssid || server.arg("pass").length()) {   // blank password, same WiFi: keep the saved one
    strlcpy(net.ssid, ssid.c_str(), sizeof net.ssid);
    strlcpy(net.pass, server.arg("pass").c_str(), sizeof net.pass);
  }
  if (ap.length()) strlcpy(net.ap, ap.c_str(), sizeof net.ap);
  if (server.arg("ota").length()) strlcpy(net.ota, server.arg("ota").c_str(), sizeof net.ota);
  saveNet();
  applySettings([](const String& k) { return server.hasArg(k); }, [](const String& k) { return server.arg(k); });
  setupDone = true;
  setupCheck = net.ssid[0] != 0;
  saveSetup();
  Serial.printf("# Setup saved: %s, %s\n", cfg.name, net.ssid[0] ? net.ssid : "hotspot only");
  server.send(200, "application/json", "{\"name\":\"" + String(cfg.name) + "\",\"hotspot\":\"" + jsonEsc(apName().c_str()) + "\",\"ssid\":\"" + jsonEsc(net.ssid) + "\"}");
  // The page shows what to do next, then its Restart button calls /api/restart.
  // If nobody taps it, restart anyway after 3 minutes.
  restartAt = millis() + 180000UL;
}

// "Run setup again" on the box's page: the setup page comes back at "/".
void handlePostRerun() {
  if (!updatePasswordOk()) return;
  setupDone = false;
  setupCheck = false;
  joinFailed = false;
  saveSetup();
  Serial.println("# Setup page back on");
  server.send(200, "text/plain", "ok");
}

// A phone checking for internet on the setup hotspot gets sent to the setup page.
void sendToSetup() {
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

// Both pages start with PAGE_HEAD (their look and shared helpers).
void sendPage(const char* body) {
  server.setContentLength(strlen(PAGE_HEAD) + strlen(body));
  server.send(200, "text/html", "");
  server.sendContent(PAGE_HEAD, strlen(PAGE_HEAD));
  server.sendContent(body, strlen(body));
}

void handleOverride() {
  int ch = server.arg("ch").toInt();
  if (!server.hasArg("ch") || !server.hasArg("pct") || ch < 0 || ch >= NUM_CH) {
    server.send(400, "text/plain", "need ch and pct");
    return;
  }
  float pct = server.arg("pct").toFloat();
  overridePct[ch] = pct < 0 ? -1 : dew::clampf(pct, 0, 100);
  updateDuties();
  server.send(200, "text/plain", "ok");
}

void handleRestart() {
  server.send(200, "text/plain", "restarting");
  allOff();
  delay(300);
  ESP.restart();
}

// Lists every I2C address that answers, for checking sensor wiring.
void handleI2cScan() {
  String out = "{\"sda\":" + String(I2C_SDA) + ",\"scl\":" + String(I2C_SCL) + ",\"found\":[";
  int n = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      char hex[8];
      snprintf(hex, sizeof hex, "\"0x%02X\"", a);
      out += (n++ ? "," : "") + String(hex);
    }
  }
  out += "]}";
  server.send(200, "application/json", out);
}

void startServices() {
  if (servicesStarted) return;
  servicesStarted = true;

  server.on("/", HTTP_GET, [] { sendPage(setupDone ? PAGE_HTML : SETUP_HTML); });
  server.on("/api/setup", HTTP_GET, handleGetSetup);
  server.on("/api/setup", HTTP_POST, handlePostSetup);
  server.on("/api/rerun", HTTP_POST, handlePostRerun);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handlePostSettings);
  server.on("/api/override", HTTP_POST, handleOverride);
  server.on("/api/restart", HTTP_POST, handleRestart);
  server.on("/api/i2c", HTTP_GET, handleI2cScan);
  server.on("/api/net", HTTP_GET, handleGetNet);
  server.on("/api/net", HTTP_POST, handlePostNet);
  server.onNotFound([] {
    if (alpacaHandle()) return;   // ASCOM Alpaca: alpaca.ino
    // Setting up on the hotspot: phones' "am I online?" checks (Apple's hotspot-detect,
    // Android's generate_204, Windows' connecttest) and every other address go to setup.
    if (dnsOn) sendToSetup();
    else server.send(404, "text/plain", "not found");
  });
  server.begin();

  if (!net.ota[0]) {   // no update password yet: no updates over WiFi
    MDNS.begin(cfg.name);
    MDNS.addService("http", "tcp", 80);
    MDNS.addServiceTxt("http", "tcp", "adc", FW_VERSION);   // how Astro Rig Monitor finds boxes
    alpacaBegin();
    Serial.println("# No update password set: updates over WiFi are off");
    return;
  }
  ArduinoOTA.setHostname(cfg.name);
  ArduinoOTA.setPassword(net.ota);
  ArduinoOTA.onStart([] {
    otaActive = true;
    allOff();   // straps off while the update runs
    Serial.println("# OTA update starting, outputs off");
  });
  ArduinoOTA.onEnd([] { Serial.println("# OTA update done, restarting"); });
  ArduinoOTA.onError([](ota_error_t e) {
    otaActive = false;
    Serial.printf("# OTA error %u, carrying on\n", e);
  });
  ArduinoOTA.begin();   // also starts mDNS as <name>.local
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "adc", FW_VERSION);   // how Astro Rig Monitor finds boxes
  alpacaBegin();
}

void startAp();

// Joining home WiFi. Up to two networks are saved (net.ssid, net.ssid2). At
// boot the box scans and joins the strongest one it can see. If the WiFi it's
// on drops for WIFI_LOST_MS it tries the other one, then its own hotspot.
// On the hotspot it looks for a saved network every few minutes (when nobody
// is using the hotspot) and goes back to it when one shows up.

const char* netSsid(int n) { return n == 2 ? net.ssid2 : net.ssid; }
const char* netPass(int n) { return n == 2 ? net.pass2 : net.pass; }
bool haveHomeWifi() { return net.ssid[0] || net.ssid2[0]; }
// The other saved network, or 0 if there's only one.
int otherNet(int n) {
  int o = n == 2 ? 1 : 2;
  return netSsid(o)[0] ? o : 0;
}

// Of the networks in the last scan, the saved one with the best signal (0: none).
int pickNetwork(int found) {
  int best = 0, bestRssi = -1000;
  for (int i = 0; i < found; i++) {
    String ss = WiFi.SSID(i);
    for (int k = 1; k <= 2; k++)
      if (netSsid(k)[0] && ss == netSsid(k) && WiFi.RSSI(i) > bestRssi) { best = k; bestRssi = WiFi.RSSI(i); }
  }
  return best;
}

void joinNetwork(int which) {
  WiFi.persistent(false);
  if (wifiState == WIFI_AP_UP) WiFi.softAPdisconnect(true);
  if (dnsOn) { dns.stop(); dnsOn = false; }   // the setup hotspot's
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfg.name);
  WiFi.setAutoReconnect(true);
  WiFi.begin(netSsid(which), netPass(which));
  WiFi.setTxPower(WIFI_TX_POWER);   // set per board above
  // No WiFi power saving: it makes replies slow and erratic and breaks
  // updates over WiFi. The box is mains powered, so it costs nothing.
  WiFi.setSleep(false);
  wifiTry = which;
  wifiStart = millis();
  wifiLostAt = 0;
  wifiState = WIFI_CONNECTING;
  linkBegin();
  Serial.printf("# Joining WiFi %s as %s\n", netSsid(which), cfg.name);
}

void startWifi() {
  WiFi.persistent(false);
  if (!haveHomeWifi()) {   // no home WiFi set yet: straight to the setup hotspot
    startAp();
    return;
  }
  int first = net.ssid[0] ? 1 : 2;
  if (net.ssid[0] && net.ssid2[0]) {   // two saved: see which is here (a few seconds, at boot only)
    WiFi.mode(WIFI_STA);
    int found = WiFi.scanNetworks();
    int best = pickNetwork(found > 0 ? found : 0);
    WiFi.scanDelete();
    if (best) first = best;
  }
  triedOther = false;
  joinNetwork(first);
}

void startAp() {
  WiFi.disconnect(true);
  WiFi.mode(setupDone ? WIFI_AP : WIFI_AP_STA);   // setting up: the station side scans for home WiFi
  WiFi.softAP(apName().c_str(), net.ap);   // ADC-<box name>
  WiFi.setTxPower(WIFI_TX_POWER);
  wifiState = WIFI_AP_UP;
  lastRetry = millis();
  retryScan = false;
  if (!setupDone) {   // captive portal: every name looked up on the hotspot is the box
    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dnsOn = dns.start(53, "*", WiFi.softAPIP());
    WiFi.scanNetworks(true);   // ready by the time the page asks
  }
  linkBegin();   // the mode change stops ESP-NOW: start it on the hotspot
  Serial.printf("# %s: hotspot %s, page at http://%s\n", setupDone ? "No home WiFi" : "Not set up yet",
                apName().c_str(), WiFi.softAPIP().toString().c_str());
  startServices();
}

// On the hotspot: every few minutes, with nobody on the hotspot, scan for the
// saved networks and join one that's in range. After failed joins (such as a
// wrong password) look less often, so the hotspot stays up to fix it. Also
// before setup is done, for a WiFi set over USB that wasn't in range then; not
// once the WiFi from the setup page has failed (joinFailed): that needs fixing.
void apRetry(unsigned long now) {
  if ((!setupDone && joinFailed) || !haveHomeWifi()) return;
  if (retryScan) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    retryScan = false;
    lastRetry = now;
    int best = n > 0 ? pickNetwork(n) : 0;
    WiFi.scanDelete();
    if (WiFi.softAPgetStationNum() == 0 && best) {
      Serial.printf("# Home WiFi %s is back in range\n", netSsid(best));
      triedOther = true;   // a failed join goes straight back to the hotspot
      joinNetwork(best);
    } else {
      WiFi.mode(WIFI_AP);
      linkBegin();
    }
    return;
  }
  unsigned long every = WIFI_RETRY_MS * (unsigned long)min(retryFails + 1, 10);
  if (now - lastRetry < every || WiFi.softAPgetStationNum() > 0) return;
  WiFi.mode(WIFI_AP_STA);   // scanning needs the station side
  WiFi.scanDelete();
  if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) { lastRetry = now; WiFi.mode(WIFI_AP); linkBegin(); return; }
  retryScan = true;
}

void wifiLoop(unsigned long now) {
  if (wifiState == WIFI_AP_UP) { apRetry(now); return; }
  if (wifiState == WIFI_STA_UP) {
    if (WiFi.status() == WL_CONNECTED) { wifiLostAt = 0; return; }
    if (!wifiLostAt) {   // WiFi rejoins by itself after a short drop
      wifiLostAt = now ? now : 1;
      Serial.printf("# Lost WiFi %s\n", netSsid(wifiTry));
      return;
    }
    if (now - wifiLostAt < WIFI_LOST_MS) return;
    int o = otherNet(wifiTry);   // gone for a while: try the other network, then the same one
    triedOther = o == 0;
    joinNetwork(o ? o : wifiTry);
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifiState = WIFI_STA_UP;
    retryFails = 0;
    if (setupCheck) { setupCheck = false; saveSetup(); }   // the WiFi from setup works
    Serial.printf("# WiFi %s connected: http://%s.local or http://%s\n", netSsid(wifiTry), cfg.name,
                  WiFi.localIP().toString().c_str());
    startServices();
  } else if (now - wifiStart > WIFI_TIMEOUT_MS) {
    Serial.printf("# Couldn't join %s\n", netSsid(wifiTry));
    if (setupCheck) {   // the WiFi from setup didn't work: setup again, saying so
      Serial.println("# Setup page back on");
      setupCheck = false;
      setupDone = false;
      joinFailed = true;
      saveSetup();
      startAp();
      return;
    }
    int o = otherNet(wifiTry);
    if (o && !triedOther) {
      triedOther = true;
      joinNetwork(o);
      return;
    }
    if (servicesStarted) retryFails++;   // not the first try since boot
    startAp();
  }
}

// ======================= Main =======================

void setup() {
  // 80 MHz is plenty for this job and WiFi works at it; the default 240 MHz
  // warms the box, and the sensor beside it reads high. Not on the S2: its single
  // core at 80 MHz is too slow for the WiFi password handshake, so it never joins.
#ifndef CONFIG_IDF_TARGET_ESP32S2
  setCpuFrequencyMhz(80);
#endif
  // The channel count is a setting, so read the settings first (a few ms; the
  // outputs float until then, which leaves the optocouplers off), then set
  // the outputs low.
  loadSettings();
  if (!prefs.begin("dew", true) || !prefs.isKey("nch")) { prefs.end(); saveSettings(); }   // keep the count
  else prefs.end();
  loadNet();
  for (int i = 0; i < NUM_CH; i++) {
    pinMode(OUT_PIN[i], OUTPUT);
    digitalWrite(OUT_PIN[i], LOW);
    outOn[i] = false;
    strapC[i] = NAN;
    overheat[i] = false;
    overridePct[i] = -1;
    duty[i] = {0, dew::Mode::Waiting};
  }

  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200);   // also the UART, for boards whose USB socket goes through a USB-serial chip (improv.ino)
#endif
  Serial.println("# Automatic Dew Controller (ADC) " FW_VERSION " starting");
  Serial.printf("# %d channel%s\n", NUM_CH, NUM_CH == 1 ? "" : "s");
  role = cfg.role;
  linkBoot = esp_random();
  Serial.printf("# Role: %s\n", dlink::roleName(role));
  Wire.begin(I2C_SDA, I2C_SCL);
  analogReadResolution(12);
  for (int i = 0; i < NUM_CH; i++)
    if (probePossible(i)) analogSetPinAttenuation(PROBE_PIN[i], ADC_11db);
  if (VSENSE_PIN >= 0) analogSetPinAttenuation(VSENSE_PIN, ADC_11db);

  sensorFound = initSensor();
  if (sensorFound) Serial.printf("# %s found at 0x%02X\n", sensorName(), sensorAddr);
  else Serial.println("# No SHT31 or BME280 found, retrying");

  startWifi();
  lastSensor = millis() - SENSOR_INTERVAL_MS;   // first reading straight away
}

void loop() {
  unsigned long now = millis();

  wifiLoop(now);
  if (dnsOn) dns.processNextRequest();
  if (restartAt && (long)(now - restartAt) >= 0) {
    allOff();
    ESP.restart();
  }
  improvLoop();   // WiFi setup over USB from the install page (improv.ino)
  if (servicesStarted) {
    if (net.ota[0]) ArduinoOTA.handle();
    if (otaActive) return;   // keep outputs off while an update runs
    server.handleClient();
    alpacaLoop();
  }

  if (now - lastSensor >= SENSOR_INTERVAL_MS) {
    lastSensor = now;
    sensorCycle(now);
  }
  linkLoop(now);
  updateOutputs(now);
  delay(2);
}
