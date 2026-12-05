// Master/remote link (ESP-NOW): packet layout and the decisions that don't
// need the radio, so they can be tested on a computer (firmware/test).
//
// A master box broadcasts its air readings every 5 s. A remote box uses them
// in place of its own sensor while they keep arriving, and replies with its
// status so the master can show it. If the master goes quiet for 60 s, the
// remote goes back to its own sensor (or, with none, the fixed fallback).
//
// Packets are broadcast (no pairing by MAC address), and signed with a
// truncated HMAC-SHA256 using a key shared by the boxes (LINK_KEY in
// secrets.h). A boot number and sequence number stop old packets being
// accepted again.
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>

namespace dlink {

const uint8_t VERSION = 1;
const uint8_t TYPE_MASTER = 1;   // master -> remotes: air readings
const uint8_t TYPE_REMOTE = 2;   // remote -> master: status
const int NAME_LEN = 25;         // matches the box name in the settings
const int MAC_LEN = 16;          // bytes of HMAC-SHA256 kept
const uint32_t SEND_EVERY_MS = 5000;
const uint32_t LOST_AFTER_MS = 60000;
const uint32_t HOP_DWELL_MS = 5500;   // a little over one master period per channel

enum class Role : uint8_t { Standalone = 0, Master = 1, Remote = 2 };

inline const char* roleName(Role r) {
  return r == Role::Master ? "master" : r == Role::Remote ? "remote" : "standalone";
}

// State codes carried in packets (the boxes' state names).
enum class State : uint8_t { Wait = 0, Ok = 1, Hold = 2, Drying = 3, Fallback = 4 };

inline const char* stateName(State s) {
  switch (s) {
    case State::Ok:       return "OK";
    case State::Hold:     return "HOLD";
    case State::Drying:   return "DRYING";
    case State::Fallback: return "FALLBACK";
    default:              return "WAIT";
  }
}

inline State stateCode(const char* name) {
  if (!strcmp(name, "OK")) return State::Ok;
  if (!strcmp(name, "HOLD")) return State::Hold;
  if (!strcmp(name, "DRYING")) return State::Drying;
  if (!strcmp(name, "FALLBACK")) return State::Fallback;
  return State::Wait;
}

#pragma pack(push, 1)
struct Header {
  char magic[2];          // 'D','W'
  uint8_t version;
  uint8_t type;
  uint32_t boot;          // random per boot of the sender
  uint32_t seq;           // counts up from 1 each boot
  char from[NAME_LEN];    // sender's box name
  char to[NAME_LEN];      // remote -> master: the master's name; master -> all: empty
};

struct MasterMsg {
  Header h;
  float t, rh, p, dp, spread;   // NaN when not known
  uint8_t state;                // State
  uint8_t haveReading;          // 1 when t/rh/dp/spread are usable
};

struct RemoteChannel {
  uint8_t en;
  uint8_t duty;     // %, rounded
  uint8_t mode;     // dew::Mode
};

struct RemoteMsg {
  Header h;
  int8_t rssi;           // signal of the master's last packet, dBm
  uint8_t usingMaster;   // 1: running on the master's readings
  uint8_t ownState;      // State of the remote's own sensor
  uint8_t nch;
  float ownT, ownRh, ownSpread;   // remote's own sensor, NaN if none
  uint32_t uptime;       // s
  char fw[10];
  RemoteChannel ch[3];
};
#pragma pack(pop)

const int MAX_PACKET = 250;   // ESP-NOW limit
static_assert(sizeof(MasterMsg) + MAC_LEN <= MAX_PACKET, "master packet too big");
static_assert(sizeof(RemoteMsg) + MAC_LEN <= MAX_PACKET, "remote packet too big");

// A received packet waiting to be checked on the main loop.
struct RxPacket { uint8_t data[MAX_PACKET]; int len; int8_t rssi; };

inline void fillHeader(Header& h, uint8_t type, uint32_t boot, uint32_t seq,
                       const char* from, const char* to) {
  memset(&h, 0, sizeof h);
  h.magic[0] = 'D';
  h.magic[1] = 'W';
  h.version = VERSION;
  h.type = type;
  h.boot = boot;
  h.seq = seq;
  strncpy(h.from, from, NAME_LEN - 1);
  strncpy(h.to, to, NAME_LEN - 1);
}

// Shape check before the signature is tested: right magic, version, type and
// length, and names that end inside their fields.
inline bool headerOk(const uint8_t* data, int len, uint8_t& type) {
  if (len < (int)sizeof(Header) + MAC_LEN) return false;
  const Header* h = reinterpret_cast<const Header*>(data);
  if (h->magic[0] != 'D' || h->magic[1] != 'W' || h->version != VERSION) return false;
  if (!memchr(h->from, 0, NAME_LEN) || !memchr(h->to, 0, NAME_LEN) || !h->from[0]) return false;
  int want = h->type == TYPE_MASTER ? sizeof(MasterMsg) : h->type == TYPE_REMOTE ? sizeof(RemoteMsg) : -1;
  if (want < 0 || len != want + MAC_LEN) return false;
  type = h->type;
  return true;
}

// Constant-time compare of the signature.
inline bool macEqual(const uint8_t* a, const uint8_t* b) {
  uint8_t d = 0;
  for (int i = 0; i < MAC_LEN; i++) d |= a[i] ^ b[i];
  return d == 0;
}

// Accepts a packet only if it's newer than the last one from that sender:
// a higher sequence number in the same boot, or a different boot (the sender
// restarted). Replaying an old boot's packets would only repeat genuine old
// readings, and they stop being used within a minute.
struct ReplayGuard {
  bool seen = false;
  uint32_t boot = 0, seq = 0;
  bool accept(uint32_t b, uint32_t s) {
    if (seen && b == boot && s <= seq) return false;
    seen = true;
    boot = b;
    seq = s;
    return true;
  }
};

// Does a remote take this master's packets? Blank setting: any master.
inline bool masterMatches(const char* wanted, const char* from) {
  return !wanted[0] || !strcmp(wanted, from);
}

// Is the link fresh at time now? Handles millis() wrapping.
inline bool fresh(bool heard, uint32_t lastMs, uint32_t nowMs, uint32_t lostAfter = LOST_AFTER_MS) {
  return heard && (uint32_t)(nowMs - lastMs) < lostAfter;
}

// A remote runs on the master's readings only while the link is fresh and the
// master has a reading. Otherwise its own sensor (which may itself be in
// fallback) takes over.
inline bool useMaster(bool linkFresh, bool masterHasReading) {
  return linkFresh && masterHasReading;
}

// Channel search for a remote that isn't on home WiFi (its hotspot sits on
// one channel): try 1..13 in turn, HOP_DWELL_MS each.
inline int hopChannel(uint32_t searchingMs) {
  return 1 + (int)((searchingMs / HOP_DWELL_MS) % 13);
}

}  // namespace dlink
