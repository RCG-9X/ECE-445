#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace PetControl {
// One Complete Local Name AD structure: length=6, type=0x09, UTF-8 FEEDQ.
// The controller supplies AdvA, PDU header, CRC, whitening and LE 1M GFSK.
static constexpr char QUERY_NAME[] = "FEEDQ";
static constexpr uint8_t QUERY_ADV_DATA[] = {0x06, 0x09, 'F', 'E', 'E', 'D', 'Q'};

inline bool parseCompleteName(const uint8_t* payload, size_t length,
                              const char* expected, bool& matches) {
  matches = false;
  if (payload == nullptr) return length == 0;
  bool sawName = false;
  size_t offset = 0;
  while (offset < length) {
    const uint8_t fieldLength = payload[offset++];
    if (fieldLength == 0) {
      while (offset < length) if (payload[offset++] != 0) return false;
      return true;
    }
    if (fieldLength > length - offset) return false;
    if (payload[offset] == 0x09) {
      if (sawName) return false;
      sawName = true;
      matches = fieldLength == strlen(expected) + 1 &&
                memcmp(payload + offset + 1, expected, fieldLength - 1) == 0;
    }
    offset += fieldLength;
  }
  return true;
}

// Radio API completions open the window; a submitted start request does not.
// All methods are called by loop(), not the Bluetooth callback task.
class QueryCycle {
 public:
  static constexpr uint32_t BURST_MS = 300;
  static constexpr uint32_t WINDOW_MS = 1200;
  static constexpr uint8_t NEAR_REPLY_COUNT = 3;
  bool enabled = true, haveQuery = false, windowOpen = false, accepted = false;
  bool nearLatched = false;
  uint32_t periodMs = 2000, number = 0, queryStartedMs = 0, windowStartedMs = 0;
  uint32_t windows = 0, successes = 0, misses = 0, duplicateReplies = 0;

  bool due(uint32_t now) const {
    return enabled && !nearLatched && !windowOpen &&
           (!haveQuery || uint32_t(now - queryStartedMs) >= periodMs);
  }
  void begin(uint32_t now) {
    ++number;
    if (number == 0) ++number;
    queryStartedMs = now;
    haveQuery = true;
    windowOpen = accepted = false;
  }
  void openWindow(uint32_t now) {
    windowStartedMs = now;
    windowOpen = true;
    ++windows;
  }
  bool takeReply(uint32_t cycle, uint32_t receivedMs, uint32_t now) {
    if (!enabled || nearLatched || !windowOpen || cycle != number ||
        uint32_t(receivedMs - windowStartedMs) >= WINDOW_MS ||
        uint32_t(now - receivedMs) > 3000) return false;
    if (accepted) { ++duplicateReplies; return false; }
    accepted = true;
    ++successes;
    return true;
  }
  bool expired(uint32_t now) const {
    return windowOpen && uint32_t(now - windowStartedMs) >= WINDOW_MS;
  }
  bool closeWindow() {
    const bool missing = !accepted;
    if (windowOpen && missing) ++misses;
    windowOpen = false;
    return missing;
  }
  // Detection is latched for this run: no further queries or RSSI updates.
  // A manual q command/reboot can re-arm; meal scheduling is not implemented.
  void latchNear() { nearLatched = true; windowOpen = false; }
  uint32_t maxSampleGapMs() const { return periodMs + WINDOW_MS + 1000; }
};
}  // namespace PetControl
