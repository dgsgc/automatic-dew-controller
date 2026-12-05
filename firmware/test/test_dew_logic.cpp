// Host-side tests for dew_logic.h. Run from the repo root:
//   c++ -std=c++17 -Wall -Wextra -o /tmp/test_dew firmware/test/test_dew_logic.cpp && /tmp/test_dew
#include <cstdio>
#include <cmath>
#include "../adc/dew_logic.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define NEAR(a, b, tol) CHECK(std::fabs((a) - (b)) <= (tol))

int main() {
  using namespace dew;

  // Validity: catches NaN dropouts and RH <= 0 (log(0)).
  CHECK(readingValid(15.0f, 60.0f));
  CHECK(!readingValid(NAN, 60.0f));
  CHECK(!readingValid(15.0f, NAN));
  CHECK(!readingValid(15.0f, 0.0f));
  CHECK(!readingValid(15.0f, -1.0f));
  CHECK(readingValid(15.0f, 100.0f));

  // Dew point reference values (Magnus/Sonntag).
  NEAR(condensationPoint(20.0f, 50.0f), 9.26f, 0.05f);
  NEAR(condensationPoint(10.0f, 100.0f), 10.0f, 0.01f);
  NEAR(condensationPoint(25.0f, 80.0f), 21.31f, 0.05f);

  // Below 0 °C the frost point is used, and it is above the dew point.
  {
    float e = vapourPressure(-5.0f, 80.0f);
    CHECK(frostPoint(e) > dewPoint(e));
    NEAR(condensationPoint(-5.0f, 80.0f), frostPoint(e), 1e-5f);
  }
  // No jump where the curves meet at 0 °C.
  {
    float e = E0;  // vapour pressure whose dew point is exactly 0 °C
    NEAR(dewPoint(e), 0.0f, 1e-4f);
    NEAR(frostPoint(e), 0.0f, 1e-4f);
  }

  // Ramp fraction: 0 at/above off, 1 at/below full, linear between.
  NEAR(rampFraction(10.0f, 7.0f, 2.0f), 0.0f, 1e-6f);
  NEAR(rampFraction(7.0f, 7.0f, 2.0f), 0.0f, 1e-6f);
  NEAR(rampFraction(4.5f, 7.0f, 2.0f), 0.5f, 1e-6f);
  NEAR(rampFraction(2.0f, 7.0f, 2.0f), 1.0f, 1e-6f);
  NEAR(rampFraction(-1.0f, 7.0f, 2.0f), 1.0f, 1e-6f);
  NEAR(rampFraction(NAN, 7.0f, 2.0f), 0.0f, 1e-6f);

  // Channel duty.
  {
    ChannelSettings sec{true, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f};
    ChannelSettings pri{true, 7.0f, 2.0f, 40.0f, 0.0f, 85.0f};
    ChannelSettings off{false, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f};
    // Auto ramp, and the primary's cap.
    Duty d = channelDuty(sec, -1, false, true, 4.5f, 70.0f, 50.0f);
    NEAR(d.pct, 50.0f, 1e-4f); CHECK(d.mode == Mode::Auto);
    NEAR(channelDuty(pri, -1, false, true, 1.0f, 70.0f, 50.0f).pct, 40.0f, 1e-4f);
    // Clear night: off, unless humid enough for the trickle.
    NEAR(channelDuty(sec, -1, false, true, 9.0f, 80.0f, 50.0f).pct, 0.0f, 1e-6f);
    d = channelDuty(sec, -1, false, true, 9.0f, 88.0f, 50.0f);
    NEAR(d.pct, 10.0f, 1e-6f); CHECK(d.mode == Mode::Trickle);
    // Trickle never lowers the ramp.
    NEAR(channelDuty(sec, -1, false, true, 2.0f, 95.0f, 50.0f).pct, 100.0f, 1e-4f);
    // Disabled wins over everything.
    d = channelDuty(off, 80.0f, true, true, 0.0f, 99.0f, 50.0f);
    NEAR(d.pct, 0.0f, 1e-6f); CHECK(d.mode == Mode::Off);
    // Override is used, but capped at max.
    d = channelDuty(sec, 30.0f, false, true, 0.0f, 99.0f, 50.0f);
    NEAR(d.pct, 30.0f, 1e-6f); CHECK(d.mode == Mode::Override);
    NEAR(channelDuty(pri, 100.0f, false, true, 9.0f, 50.0f, 50.0f).pct, 40.0f, 1e-6f);
    NEAR(channelDuty(sec, 0.0f, false, true, 0.0f, 99.0f, 50.0f).pct, 0.0f, 1e-6f);
    // Sensor fault: fixed fallback, capped at max. Override still beats it.
    d = channelDuty(sec, -1, true, false, NAN, NAN, 50.0f);
    NEAR(d.pct, 50.0f, 1e-6f); CHECK(d.mode == Mode::Fallback);
    NEAR(channelDuty(pri, -1, true, false, NAN, NAN, 50.0f).pct, 40.0f, 1e-6f);
    NEAR(channelDuty(sec, 20.0f, true, false, NAN, NAN, 50.0f).pct, 20.0f, 1e-6f);
    // Boot: off until the first good reading.
    d = channelDuty(sec, -1, false, false, NAN, NAN, 50.0f);
    NEAR(d.pct, 0.0f, 1e-6f); CHECK(d.mode == Mode::Waiting);
  }

  // Settings from the web form are forced into range.
  {
    ChannelSettings s{true, 50.0f, 60.0f, 150.0f, -5.0f, 20.0f};
    sanitize(s);
    NEAR(s.offSpread, 20.0f, 1e-6f);
    NEAR(s.fullSpread, 19.5f, 1e-6f);   // must stay below off
    NEAR(s.maxPct, 100.0f, 1e-6f);
    NEAR(s.tricklePct, 0.0f, 1e-6f);
    NEAR(s.trickleRh, 50.0f, 1e-6f);
    ChannelSettings n{true, NAN, NAN, NAN, NAN, NAN};
    sanitize(n);
    CHECK(n.fullSpread < n.offSpread);
    NEAR(n.maxPct, 0.0f, 1e-6f);       // garbage in -> channel does nothing
  }

  // Slow PWM: 2 s cycle.
  CHECK(!slowPwmOn(0, 0.0f, 2000, 0));
  CHECK(!slowPwmOn(500, NAN, 2000, 0));
  CHECK(slowPwmOn(1999, 100.0f, 2000, 0));
  CHECK(slowPwmOn(0, 25.0f, 2000, 0));
  CHECK(slowPwmOn(499, 25.0f, 2000, 0));
  CHECK(!slowPwmOn(500, 25.0f, 2000, 0));
  CHECK(!slowPwmOn(1999, 25.0f, 2000, 0));
  {
    // Over a whole cycle the on-time matches the duty.
    int on = 0;
    for (uint32_t ms = 0; ms < 2000; ms++) on += slowPwmOn(ms, 37.0f, 2000, 0);
    CHECK(on == 740);
    // Two channels at 50% offset by half a cycle never overlap.
    for (uint32_t ms = 0; ms < 2000; ms++)
      CHECK(!(slowPwmOn(ms, 50.0f, 2000, 0) && slowPwmOn(ms, 50.0f, 2000, 1000)));
  }

  // Smoother seeds from first value, then moves towards new ones.
  {
    Smoother s(0.3f);
    NEAR(s.update(10.0f), 10.0f, 1e-6f);
    NEAR(s.update(20.0f), 13.0f, 1e-5f);
    s.reset();
    NEAR(s.update(5.0f), 5.0f, 1e-6f);
  }

  // Typical cases end to end, with the starting CH1 settings.
  {
    ChannelSettings sec{true, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f};
    // Dry spring morning: 18 °C, 40% RH -> spread ~13.6 °C -> off.
    float t = 18.0f, rh = 40.0f;
    NEAR(channelDuty(sec, -1, false, true, t - condensationPoint(t, rh), rh, 50.0f).pct, 0.0f, 1e-6f);
    // Damp night: 8 °C, 92% RH -> spread ~1.2 °C -> full.
    t = 8.0f; rh = 92.0f;
    NEAR(channelDuty(sec, -1, false, true, t - condensationPoint(t, rh), rh, 50.0f).pct, 100.0f, 1e-4f);
  }

  // SHT3x CRC and conversion (datasheet values).
  {
    CHECK(sht3xCrc(0xBE, 0xEF) == 0x92);
    CHECK(sht3xCrc(0x00, 0x00) == 0x81);
    NEAR(sht3xTempC(0), -45.0f, 1e-4f);
    NEAR(sht3xTempC(65535), 130.0f, 1e-3f);
    NEAR(sht3xRh(32768), 50.0f, 0.01f);
    NEAR(sht3xRh(65535), 100.0f, 1e-3f);
    // 0x6666 -> 25.0 °C, 0x8000 -> 50% RH
    uint8_t b[6] = {0x66, 0x66, sht3xCrc(0x66, 0x66), 0x80, 0x00, sht3xCrc(0x80, 0x00)};
    float t = 0, h = 0;
    CHECK(sht3xDecode(b, t, h));
    NEAR(t, 25.0f, 0.01f); NEAR(h, 50.0f, 0.01f);
    b[5] ^= 1;
    CHECK(!sht3xDecode(b, t, h));
  }

  // Drying a saturated sensor: 99% for 10 min -> heat 30 s -> cool 90 s.
  {
    SensorDryer d(98.0f, 600000, 30000, 90000);
    CHECK(d.update(0, 99.0f) == DryPhase::Idle);
    CHECK(d.update(300000, 99.0f) == DryPhase::Idle);
    CHECK(d.update(305000, 97.0f) == DryPhase::Idle);   // dip resets the timer
    CHECK(d.update(310000, 99.0f) == DryPhase::Idle);
    CHECK(d.update(905000, 99.0f) == DryPhase::Idle);   // 595 s saturated
    CHECK(d.update(910000, 100.0f) == DryPhase::Heating);
    CHECK(d.update(935000, NAN) == DryPhase::Heating);
    CHECK(d.update(940000, NAN) == DryPhase::Cooling);
    CHECK(d.update(1025000, NAN) == DryPhase::Cooling);
    CHECK(d.update(1030000, NAN) == DryPhase::Idle);
    // Must be saturated for a full period again before the next heat.
    CHECK(d.update(1035000, 100.0f) == DryPhase::Idle);
    CHECK(d.update(1600000, 100.0f) == DryPhase::Idle);
    CHECK(d.update(1635000, 100.0f) == DryPhase::Heating);
    // NaN while idle doesn't count as saturated.
    SensorDryer e(98.0f, 1000, 10, 10);
    e.update(0, 99.0f);
    e.update(500, NAN);
    CHECK(e.update(1500, 99.0f) == DryPhase::Idle);
  }

  // Strap probe: NTC maths.
  {
    NEAR(ntcResistance(1650.0f, 3300.0f, 10000.0f), 10000.0f, 0.5f);
    CHECK(std::isnan(ntcResistance(0.0f, 3300.0f, 10000.0f)));      // unplugged
    CHECK(std::isnan(ntcResistance(3300.0f, 3300.0f, 10000.0f)));   // shorted
    NEAR(ntcTempC(10000.0f), 25.0f, 0.01f);
    NEAR(ntcTempC(33620.0f), 0.0f, 0.05f);   // B3950: 0 °C is about 33.6k
    NEAR(ntcTempC(5320.0f), 40.0f, 0.2f);
    CHECK(std::isnan(ntcTempC(NAN)));
    CHECK(!probeValid(ntcTempC(1e9f)));      // nearly open circuit
    CHECK(!probeValid(ntcTempC(1.0f)));      // nearly shorted
    CHECK(probeValid(ntcTempC(20000.0f)));
    CHECK(probePlausible(12.0f, 20.0f));
    CHECK(!probePlausible(-17.0f, 20.0f));   // floating pin
    CHECK(probePlausible(-17.0f, NAN));
    CHECK(!probePlausible(NAN, 20.0f));
  }

  // Overheat latch: trips at the limit, clears 3 °C below it.
  {
    CHECK(!overheatState(false, 34.9f, 35.0f));
    CHECK(overheatState(false, 35.0f, 35.0f));
    CHECK(overheatState(true, 32.5f, 35.0f));
    CHECK(!overheatState(true, 31.9f, 35.0f));
    CHECK(!overheatState(true, NAN, 35.0f));
  }

  // Channel duty with a strap probe.
  {
    ChannelSettings sec{true, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f};   // probe 6 / 2, max 35
    // Strap 4 °C above the dew point: halfway up the probe ramp.
    Duty d = channelDuty(sec, -1, false, true, 9.0f, 70.0f, 50.0f, 4.0f, false);
    NEAR(d.pct, 50.0f, 1e-4f); CHECK(d.mode == Mode::Probe);
    // The probe ramp is used even when the air ramp would say off.
    NEAR(channelDuty(sec, -1, false, true, 12.0f, 70.0f, 50.0f, 1.0f, false).pct, 100.0f, 1e-4f);
    // Warm strap: off (unless the trickle applies).
    NEAR(channelDuty(sec, -1, false, true, 3.0f, 70.0f, 50.0f, 8.0f, false).pct, 0.0f, 1e-6f);
    d = channelDuty(sec, -1, false, true, 3.0f, 90.0f, 50.0f, 8.0f, false);
    NEAR(d.pct, 10.0f, 1e-6f); CHECK(d.mode == Mode::Trickle);
    // No probe reading: back to the air ramp.
    d = channelDuty(sec, -1, false, true, 4.5f, 70.0f, 50.0f, NAN, false);
    NEAR(d.pct, 50.0f, 1e-4f); CHECK(d.mode == Mode::Auto);
    // Overheat beats manual and fallback.
    d = channelDuty(sec, 100.0f, true, true, 0.0f, 99.0f, 50.0f, 0.0f, true);
    NEAR(d.pct, 0.0f, 1e-6f); CHECK(d.mode == Mode::Overheat);
    // Settings range.
    ChannelSettings z{true, 7.0f, 2.0f, 100.0f, 10.0f, 85.0f};
    z.probeOff = 0.0f; z.probeFull = 5.0f; z.maxStrapC = 90.0f;
    sanitize(z);
    NEAR(z.probeOff, 1.0f, 1e-6f); NEAR(z.probeFull, 0.5f, 1e-6f); NEAR(z.maxStrapC, 60.0f, 1e-6f);
  }

  // Air correction for a sensor warmed by the box: dew point unchanged, spread smaller.
  {
    float t, h;
    correctAir(27.7f, 38.3f, 0.0f, t, h);
    NEAR(t, 27.7f, 1e-4f);
    NEAR(h, 38.3f, 0.01f);
    correctAir(27.7f, 38.3f, -2.0f, t, h);
    NEAR(t, 25.7f, 1e-4f);
    CHECK(h > 38.3f);
    NEAR(condensationPoint(t, h), condensationPoint(27.7f, 38.3f), 0.02f);
    correctAir(5.0f, 60.0f, -1.5f, t, h);   // below 0 dew point: frost point still unchanged
    NEAR(condensationPoint(t, h), condensationPoint(5.0f, 60.0f), 0.02f);
    correctAir(10.0f, 95.0f, -3.0f, t, h);  // would be over 100%: capped
    NEAR(h, 100.0f, 1e-4f);
  }

  if (failures == 0) std::printf("All tests passed\n");
  return failures == 0 ? 0 : 1;
}
