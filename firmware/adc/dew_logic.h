// Pure control logic for the dew heater: no Arduino dependencies,
// so it can be unit-tested on a computer (see firmware/test/).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dew {

// Magnus coefficients (Sonntag 1990, as used by the WMO).
// Saturation vapour pressure in hPa: es = E0 * exp(A*T / (B+T)).
constexpr float E0 = 6.112f;
constexpr float A_WATER = 17.62f, B_WATER = 243.12f;  // over water
constexpr float A_ICE   = 22.46f, B_ICE   = 272.62f;  // over ice

// A reading is usable only if both values exist and are physically sensible.
// RH <= 0 would make log() blow up; NaN means the read failed.
inline bool readingValid(float tempC, float rh) {
  return !std::isnan(tempC) && !std::isnan(rh) &&
         tempC > -40.0f && tempC < 85.0f &&
         rh > 0.0f && rh <= 100.0f;
}

// Actual water vapour pressure (hPa). The BME280 reports RH relative to
// liquid water at all temperatures, so we always use the water curve here.
inline float vapourPressure(float tempC, float rh) {
  return (rh / 100.0f) * E0 * std::exp(A_WATER * tempC / (B_WATER + tempC));
}

inline float dewPoint(float e) {
  float g = std::log(e / E0);
  return B_WATER * g / (A_WATER - g);
}

inline float frostPoint(float e) {
  float g = std::log(e / E0);
  return B_ICE * g / (A_ICE - g);
}

// Temperature at which moisture settles on the optics: the dew point, or the
// frost point when that is below 0 °C (it is slightly higher there, so the
// heater acts a little earlier). Both curves meet at 0 °C, so there is no jump.
inline float condensationPoint(float tempC, float rh) {
  float e = vapourPressure(tempC, rh);
  float td = dewPoint(e);
  return td < 0.0f ? frostPoint(e) : td;
}

// ---------------------------------------------------------------------------
// Per-channel control
// ---------------------------------------------------------------------------

// Settings for one strap channel. "Spread" is air temperature minus the
// dew/frost point, in °C. With a strap probe, "strap spread" is the strap's
// own temperature minus the dew/frost point, which the channel then holds.
struct ChannelSettings {
  bool  enabled;
  float offSpread;    // 0% at or above this spread
  float fullSpread;   // maxPct at or below this spread (linear in between)
  float maxPct;       // hard ceiling for this channel, also caps override/fallback
  float tricklePct;   // minimum duty while RH is above trickleRh
  float trickleRh;
  // Strap probe: read only when fitted (an unwired ADC pin floats and reads
  // random temperatures), and used only while it reads sensibly.
  bool  probeFitted = false;
  float probeOff = 6.0f;    // 0% when the strap is this far above the dew point
  float probeFull = 2.0f;   // maxPct at or below this (linear in between)
  float maxStrapC = 35.0f;  // overheat: channel off at or above this strap temp
};

inline float clampf(float v, float lo, float hi) {
  if (std::isnan(v)) return lo;
  return v < lo ? lo : (v > hi ? hi : v);
}

// A sensor warmed by the box's own electronics reads the air too warm and too
// dry, but still measures the right amount of moisture. Shift the temperature
// by offsetC (negative for a warm sensor) and give the humidity the same
// moisture has at that temperature: the dew point is unchanged, and the spread
// (air minus dew point) loses the error.
inline void correctAir(float tempC, float rh, float offsetC, float& tOut, float& rhOut) {
  tOut = tempC + offsetC;
  float es = E0 * std::exp(A_WATER * tOut / (B_WATER + tOut));
  rhOut = clampf(100.0f * vapourPressure(tempC, rh) / es, 0.1f, 100.0f);
}

// Force settings into a safe range (values arrive from a web form).
inline void sanitize(ChannelSettings& s) {
  s.maxPct     = clampf(s.maxPct, 0.0f, 100.0f);
  s.tricklePct = clampf(s.tricklePct, 0.0f, 100.0f);
  s.trickleRh  = clampf(s.trickleRh, 50.0f, 100.0f);
  s.offSpread  = clampf(s.offSpread, 1.0f, 20.0f);
  s.fullSpread = clampf(s.fullSpread, 0.0f, s.offSpread - 0.5f);
  s.probeOff   = clampf(s.probeOff, 1.0f, 20.0f);
  s.probeFull  = clampf(s.probeFull, 0.0f, s.probeOff - 0.5f);
  s.maxStrapC  = clampf(s.maxStrapC, 20.0f, 60.0f);
}

// ---------------------------------------------------------------------------
// Strap probe: 10k NTC thermistor (B 3950) from 3.3V to the ADC pin, with a
// fixed resistor from the pin to ground. Unplugged or broken reads 0 V.
// ---------------------------------------------------------------------------

const float OVERHEAT_HYST_C = 3.0f;   // back on once this far below the limit

// Thermistor resistance from the pin voltage. NaN if out of range.
inline float ntcResistance(float vMv, float supplyMv, float rFixed) {
  if (!(vMv > 0.0f) || !(vMv < supplyMv)) return NAN;
  return rFixed * (supplyMv - vMv) / vMv;
}

// Beta-equation temperature. NaN for a non-positive resistance.
inline float ntcTempC(float r, float r25 = 10000.0f, float beta = 3950.0f) {
  if (!(r > 0.0f)) return NAN;
  return 1.0f / (1.0f / 298.15f + std::log(r / r25) / beta) - 273.15f;
}

// A plausible strap temperature. Unplugged probes read far below -40 and
// shorted ones far above 100, so both fail this.
inline bool probeValid(float tC) { return tC >= -40.0f && tC <= 100.0f; }

// A strap can't be much colder than the air around it, so a reading far
// below the air temperature means a floating pin or a missing resistor,
// not a probe. airC may be NaN (no air reading): then only the range counts.
const float PROBE_MAX_BELOW_AIR_C = 10.0f;
inline bool probePlausible(float strapC, float airC) {
  if (!probeValid(strapC)) return false;
  return std::isnan(airC) || strapC > airC - PROBE_MAX_BELOW_AIR_C;
}

// Overheat latch with hysteresis. An invalid reading clears it (the channel
// falls back to air control, still capped at maxPct).
inline bool overheatState(bool was, float strapC, float maxC) {
  if (!probeValid(strapC)) return false;
  return was ? strapC > maxC - OVERHEAT_HYST_C : strapC >= maxC;
}

// 0 at or above offSpread, 1 at or below fullSpread, linear in between.
// Starting the ramp at 0 means sensor noise near the threshold only nudges
// the output, so no hysteresis is needed.
inline float rampFraction(float spread, float offSpread, float fullSpread) {
  float f = (offSpread - spread) / (offSpread - fullSpread);
  if (!(f > 0.0f)) return 0.0f;   // also catches NaN
  return f >= 1.0f ? 1.0f : f;
}

enum class Mode { Off, Override, Fallback, Waiting, Auto, Trickle, Probe, Overheat };

inline const char* modeName(Mode m) {
  switch (m) {
    case Mode::Off:      return "Off";
    case Mode::Override: return "Manual";
    case Mode::Fallback: return "Fallback";
    case Mode::Waiting:  return "Waiting";
    case Mode::Auto:     return "Auto";
    case Mode::Trickle:  return "Trickle";
    case Mode::Probe:    return "Auto (probe)";
    case Mode::Overheat: return "Overheat";
  }
  return "?";
}

struct Duty { float pct; Mode mode; };

// Duty for one channel, in priority order:
//   disabled -> off; strap overheated -> off (beats even manual);
//   manual override; air sensor fault -> fallback; no reading yet since
//   boot -> off; otherwise the ramp on the strap spread if the probe reads,
//   else on the air spread, raised to the trickle level when it's humid.
//   Everything is capped at maxPct.
inline Duty channelDuty(const ChannelSettings& s, float overridePct,
                        bool fault, bool haveReading,
                        float spread, float rh, float fallbackPct,
                        float strapSpread = NAN, bool overheat = false) {
  if (!s.enabled) return {0.0f, Mode::Off};
  if (overheat) return {0.0f, Mode::Overheat};
  if (overridePct >= 0.0f) return {std::min(overridePct, s.maxPct), Mode::Override};
  if (fault) return {std::min(fallbackPct, s.maxPct), Mode::Fallback};
  if (!haveReading) return {0.0f, Mode::Waiting};
  bool probe = !std::isnan(strapSpread);
  float pct = (probe ? rampFraction(strapSpread, s.probeOff, s.probeFull)
                     : rampFraction(spread, s.offSpread, s.fullSpread)) * s.maxPct;
  float trickle = (rh > s.trickleRh) ? std::min(s.tricklePct, s.maxPct) : 0.0f;
  if (trickle > pct) return {trickle, Mode::Trickle};
  return {pct, probe ? Mode::Probe : Mode::Auto};
}

// Slow time-proportional output: on for pct% of each cycle. offsetMs shifts
// the cycle so two channels don't switch on at the same moment.
inline bool slowPwmOn(uint32_t nowMs, float pct, uint32_t cycleMs, uint32_t offsetMs) {
  if (!(pct > 0.0f)) return false;
  if (pct >= 100.0f) return true;
  uint32_t onMs = (uint32_t)std::lround(pct / 100.0f * (float)cycleMs);
  return (nowMs + offsetMs) % cycleMs < onMs;
}

// Exponential moving average. Seeds itself from the first value.
struct Smoother {
  explicit Smoother(float a) : alpha(a) {}
  float update(float x) {
    value = std::isnan(value) ? x : value + alpha * (x - value);
    return value;
  }
  void reset() { value = NAN; }
  float alpha;
  float value = NAN;
};

// ---------- SHT3x (SHT31) raw data ----------

// CRC-8 used by the SHT3x: polynomial 0x31, start 0xFF. Datasheet example:
// bytes 0xBE 0xEF give 0x92.
inline uint8_t sht3xCrc(uint8_t b0, uint8_t b1) {
  uint8_t crc = 0xFF;
  const uint8_t data[2] = {b0, b1};
  for (uint8_t d : data) {
    crc ^= d;
    for (int bit = 0; bit < 8; bit++)
      crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

inline float sht3xTempC(uint16_t raw) { return -45.0f + 175.0f * raw / 65535.0f; }
inline float sht3xRh(uint16_t raw) { return clampf(100.0f * raw / 65535.0f, 0.0f, 100.0f); }

// Decode a 6-byte measurement (temp MSB, LSB, CRC, RH MSB, LSB, CRC).
// Returns false if either CRC is wrong.
inline bool sht3xDecode(const uint8_t b[6], float& tempC, float& rh) {
  if (sht3xCrc(b[0], b[1]) != b[2] || sht3xCrc(b[3], b[4]) != b[5]) return false;
  tempC = sht3xTempC((uint16_t)((b[0] << 8) | b[1]));
  rh = sht3xRh((uint16_t)((b[3] << 8) | b[4]));
  return true;
}

// ---------- Drying a saturated sensor ----------
// A humidity sensor left in condensing air can get wet and stick at ~100%.
// If RH stays at or above satRh for satMs, run the sensor's heater for heatMs,
// then ignore readings for coolMs while it cools back to air temperature.
// While not Idle, readings are skipped and the last good values are kept.

enum class DryPhase { Idle, Heating, Cooling };

struct SensorDryer {
  float satRh;
  uint32_t satMs, heatMs, coolMs;
  DryPhase phase = DryPhase::Idle;
  bool saturated = false;
  uint32_t since = 0;   // start of saturation (Idle) or of the phase

  SensorDryer(float satRh_, uint32_t satMs_, uint32_t heatMs_, uint32_t coolMs_)
      : satRh(satRh_), satMs(satMs_), heatMs(heatMs_), coolMs(coolMs_) {}

  // Call after each reading (or each cycle while not Idle). rh is the raw
  // reading, NaN if there wasn't a good one. Returns the phase to be in now.
  DryPhase update(uint32_t nowMs, float rh) {
    switch (phase) {
      case DryPhase::Idle:
        if (!std::isnan(rh) && rh >= satRh) {
          if (!saturated) { saturated = true; since = nowMs; }
          else if (nowMs - since >= satMs) { phase = DryPhase::Heating; since = nowMs; }
        } else {
          saturated = false;
        }
        break;
      case DryPhase::Heating:
        if (nowMs - since >= heatMs) { phase = DryPhase::Cooling; since = nowMs; }
        break;
      case DryPhase::Cooling:
        if (nowMs - since >= coolMs) { phase = DryPhase::Idle; saturated = false; }
        break;
    }
    return phase;
  }
};

}  // namespace dew
