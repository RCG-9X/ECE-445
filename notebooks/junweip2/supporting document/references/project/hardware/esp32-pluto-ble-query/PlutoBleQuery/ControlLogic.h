#pragma once
#include <stdint.h>

namespace PetControl {
enum class Proximity : uint8_t { Unknown, Far, Near };

// Counts only fresh, ordered target reports. RSSI boundaries are strict.
class ProximityFilter {
 public:
  static constexpr uint32_t MAX_SAMPLE_AGE_MS = 3000;
  Proximity state = Proximity::Unknown;
  uint8_t nearCount = 0, farCount = 0;
  uint32_t lastMs = 0, lastSequence = 0;
  uint32_t maxSampleGapMs = MAX_SAMPLE_AGE_MS;
  uint8_t nearSamplesRequired = 5; // Query mode selects 3; passive mode keeps 5.
  bool haveSample = false;

  void clearEvidence() { nearCount = farCount = 0; }
  bool fresh(uint32_t nowMs) const {
    return haveSample && uint32_t(nowMs - lastMs) <= maxSampleGapMs;
  }
  void expire(uint32_t nowMs) {
    if (!fresh(nowMs)) clearEvidence();
  }
  bool observe(int rssi, uint32_t receivedMs, uint32_t sequence, uint32_t nowMs) {
    if (uint32_t(nowMs - receivedMs) > MAX_SAMPLE_AGE_MS) {
      clearEvidence();
      return false;
    }
    if (haveSample && int32_t(receivedMs - lastMs) < 0) return false;
    if (haveSample && (uint32_t(receivedMs - lastMs) > maxSampleGapMs ||
                       sequence != uint32_t(lastSequence + 1))) clearEvidence();
    haveSample = true;
    lastMs = receivedMs;
    lastSequence = sequence;
    nearCount = rssi > -68 ? (nearCount < nearSamplesRequired ? nearCount + 1 : nearSamplesRequired) : 0;
    farCount = rssi < -75 ? (farCount < 5 ? farCount + 1 : 5) : 0;
    const Proximity previous = state;
    if (nearCount == nearSamplesRequired) state = Proximity::Near;
    else if (farCount == 5) state = Proximity::Far;
    return state != previous;
  }
};

enum class MotorEvent : uint8_t { None, Pulse, Done, Timeout };

// Cooperative low-speed STEP scheduler. Missed deadlines slow motion; they do
// not cause a burst of catch-up pulses. GPIO pulse width is applied by caller.
class MotorRun {
 public:
  static constexpr uint32_t MAX_RUN_MS = 15000;
  bool active = false, forward = true, timed = false, settled = false;
  uint32_t sent = 0;

  bool start(bool direction, uint32_t steps, uint16_t frequency,
             uint32_t durationMs, uint32_t nowUs, uint32_t nowMs) {
    if (active || frequency < 50 || frequency > 200 || durationMs > MAX_RUN_MS ||
        (!durationMs && !steps)) return false;
    active = true;
    forward = direction;
    timed = durationMs != 0;
    settled = false;
    havePulse = false;
    sent = elapsedWhenStopped = 0;
    target = steps;
    limitMs = timed ? durationMs : MAX_RUN_MS;
    periodUs = 1000000UL / frequency;
    enabledUs = lastPulseUs = nowUs;
    startedMs = nowMs;
    return true;
  }
  uint32_t elapsed(uint32_t nowMs) const {
    return active ? (settled ? uint32_t(nowMs - startedMs) : 0) : elapsedWhenStopped;
  }
  void halt(uint32_t nowMs) {
    elapsedWhenStopped = elapsed(nowMs);
    active = false;
  }
  MotorEvent tick(uint32_t nowUs, uint32_t nowMs) {
    if (!active) return MotorEvent::None;
    if (!settled) {
      if (uint32_t(nowUs - enabledUs) < 2000) return MotorEvent::None;
      settled = true;
      startedMs = nowMs;
    }
    if (uint32_t(nowMs - startedMs) >= limitMs) {
      halt(nowMs);
      return timed ? MotorEvent::Done : MotorEvent::Timeout;
    }
    if (havePulse && uint32_t(nowUs - lastPulseUs) < periodUs) return MotorEvent::None;
    // Keep the final commanded position energized for its step interval.
    if (!timed && sent >= target) {
      halt(nowMs);
      return MotorEvent::Done;
    }
    lastPulseUs = nowUs;
    havePulse = true;
    ++sent;
    return MotorEvent::Pulse;
  }

 private:
  uint32_t target = 0, limitMs = MAX_RUN_MS, periodUs = 10000;
  uint32_t enabledUs = 0, lastPulseUs = 0, startedMs = 0, elapsedWhenStopped = 0;
  bool havePulse = false;
};

// Whole seconds, 1..15. Bounded before multiplication; no integer overflow.
inline bool parseSeconds(const char* value, uint32_t& seconds) {
  seconds = 0;
  if (*value < '0' || *value > '9') return false;
  while (*value >= '0' && *value <= '9') {
    seconds = seconds * 10 + uint32_t(*value++ - '0');
    if (seconds > MotorRun::MAX_RUN_MS / 1000) return false;
  }
  while (*value == ' ' || *value == '\t') ++value;
  return *value == '\0' && seconds > 0;
}
}  // namespace PetControl
