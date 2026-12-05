// Host-side tests for link_logic.h. Run from the repo root:
//   c++ -std=c++17 -Wall -Wextra -o /tmp/test_link firmware/test/test_link_logic.cpp && /tmp/test_link
#include <cstdio>
#include "../adc/link_logic.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main() {
  using namespace dlink;

  // Packets fit in one ESP-NOW frame.
  CHECK(sizeof(MasterMsg) + MAC_LEN <= 250);
  CHECK(sizeof(RemoteMsg) + MAC_LEN <= 250);

  // Header shape checks.
  {
    uint8_t buf[sizeof(MasterMsg) + MAC_LEN] = {};
    MasterMsg& m = *reinterpret_cast<MasterMsg*>(buf);
    fillHeader(m.h, TYPE_MASTER, 7, 1, "adc-rc6", "");
    uint8_t type = 0;
    CHECK(headerOk(buf, sizeof buf, type) && type == TYPE_MASTER);
    CHECK(!headerOk(buf, sizeof buf - 1, type));            // wrong length
    CHECK(!headerOk(buf, sizeof(RemoteMsg) + MAC_LEN, type)); // length of the other type
    m.h.version = 2;
    CHECK(!headerOk(buf, sizeof buf, type));                // unknown version
    m.h.version = VERSION;
    m.h.magic[0] = 'X';
    CHECK(!headerOk(buf, sizeof buf, type));
    m.h.magic[0] = 'D';
    memset(m.h.from, 'a', NAME_LEN);                         // name not ended
    CHECK(!headerOk(buf, sizeof buf, type));
    m.h.from[0] = 0;                                         // empty sender
    CHECK(!headerOk(buf, sizeof buf, type));
    m.h.type = 9;
    strcpy(m.h.from, "x");
    CHECK(!headerOk(buf, sizeof buf, type));                // unknown type
    CHECK(!headerOk(buf, 4, type));                         // too short
  }
  {
    uint8_t buf[sizeof(RemoteMsg) + MAC_LEN] = {};
    RemoteMsg& m = *reinterpret_cast<RemoteMsg*>(buf);
    // A name longer than the field is cut short and still ends inside it.
    fillHeader(m.h, TYPE_REMOTE, 1, 1, "a-very-long-box-name-that-goes-on", "adc-rc6");
    uint8_t type = 0;
    CHECK(headerOk(buf, sizeof buf, type) && type == TYPE_REMOTE);
    CHECK(strlen(m.h.from) == NAME_LEN - 1);
  }

  // Signature compare.
  {
    uint8_t a[MAC_LEN] = {1, 2, 3}, b[MAC_LEN] = {1, 2, 3};
    CHECK(macEqual(a, b));
    b[15] = 1;
    CHECK(!macEqual(a, b));
  }

  // Replay guard: newer sequence only, a new boot restarts the count.
  {
    ReplayGuard g;
    CHECK(g.accept(100, 1));
    CHECK(g.accept(100, 2));
    CHECK(!g.accept(100, 2));   // repeat
    CHECK(!g.accept(100, 1));   // older
    CHECK(g.accept(100, 50));   // gaps are fine (lost packets)
    CHECK(g.accept(200, 1));    // sender restarted
    CHECK(!g.accept(200, 1));
  }

  // Which master a remote follows.
  CHECK(masterMatches("", "adc-rc6"));
  CHECK(masterMatches("adc-rc6", "adc-rc6"));
  CHECK(!masterMatches("adc-rc6", "adc-other"));

  // Freshness, including millis() wrapping.
  CHECK(!fresh(false, 0, 0));
  CHECK(fresh(true, 1000, 1000));
  CHECK(fresh(true, 1000, 60999));
  CHECK(!fresh(true, 1000, 61000));
  CHECK(fresh(true, 0xFFFFF000u, 0x00001000u));   // 8 s across the wrap
  CHECK(!fresh(true, 0xFFFFF000u, 0x00010000u));  // 69 s across the wrap

  // Readings source.
  CHECK(useMaster(true, true));
  CHECK(!useMaster(true, false));   // master has no reading: own sensor
  CHECK(!useMaster(false, true));   // link lost: own sensor

  // Channel search covers 1..13 and dwells long enough to hear one packet.
  CHECK(HOP_DWELL_MS > SEND_EVERY_MS);
  CHECK(hopChannel(0) == 1);
  CHECK(hopChannel(HOP_DWELL_MS - 1) == 1);
  CHECK(hopChannel(HOP_DWELL_MS) == 2);
  CHECK(hopChannel(12 * HOP_DWELL_MS) == 13);
  CHECK(hopChannel(13 * HOP_DWELL_MS) == 1);

  // State names round-trip.
  const char* names[] = {"WAIT", "OK", "HOLD", "DRYING", "FALLBACK"};
  for (const char* n : names) CHECK(!strcmp(stateName(stateCode(n)), n));
  CHECK(stateCode("nonsense") == State::Wait);
  CHECK(!strcmp(roleName(Role::Remote), "remote"));

  if (failures) {
    std::printf("%d failure(s)\n", failures);
    return 1;
  }
  std::printf("All link tests passed\n");
  return 0;
}
