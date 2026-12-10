#pragma once

#include <Arduino.h>
#include <esp_random.h>
#include <cstring>
#include "FeederConfig.h"

class VisionLink {
 public:
  enum Mode : uint8_t { Sleep, LowDuty, Active };
  enum State : uint8_t { Unknown, Absent, Present };

  void begin() {
    Serial1.begin(115200, SERIAL_8N1, VISION_RX, VISION_TX);
    seq = static_cast<uint16_t>(esp_random());
    setMode(Sleep, true);
  }

  void setMode(Mode mode, bool force = false) {
    if (!force && desired == mode) return;
    desired = mode;
    modeConfirmed = false;
    resultValid = false;
    reported = Unknown;
    // Finish or exhaust the one command in flight before starting another.
    queued = true;
  }

  void tick(uint32_t now) {
    if (resultValid && now - resultAt >= (desired == Active ? 2000UL : 7000UL)) {
      resultValid = false;
      reported = Unknown;
    }
    if (online && now - lastSeen >= 2000) {
      online = haveTelemetry = resultValid = false;
      modeConfirmed = false;
      reported = Unknown;
    }
    if (used && now - lastByte > 30) used = 0;
    for (uint8_t n = 0; n < 64 && Serial1.available() > 0; ++n) {
      lastByte = now;
      feed(static_cast<uint8_t>(Serial1.read()), now);
    }
    if (pending && attempts && now - sentAt >= 500 && attempts >= 3) {
      pending = false;
      modeConfirmed = false;
      ++failed;
    }
    if (!pending && queued) {
      requested = desired;
      ++seq;
      attempts = 0;
      pending = true;
      queued = false;
      modeConfirmed = false;
    }
    // Refresh the peer's lease without dropping a confirmed result.
    if (!pending && desired != Sleep && now - sentAt >= 2000) {
      requested = desired;
      ++seq;
      attempts = 0;
      pending = true;
    }
    if (!pending || (attempts && now - sentAt < 500) || Serial1.availableForWrite() < 10) return;

    uint8_t frame[] = {0xa5, 0x5a, 1, 0x02, uint8_t(seq), uint8_t(seq >> 8), 1, requested, 0, 0};
    const uint16_t check = crc(frame + 2, 6);
    frame[8] = uint8_t(check);
    frame[9] = uint8_t(check >> 8);
    Serial1.write(frame, sizeof(frame));
    ++attempts;
    sentAt = now;
  }

  bool online = false, modeConfirmed = false, resultValid = false;
  Mode desired = Sleep;
  State reported = Unknown;
  uint8_t confidence = 0;
  uint32_t resultAt = 0, results = 0, acks = 0, failed = 0, badFrames = 0;

  static uint16_t crc(const uint8_t* data, size_t count) {
    uint16_t result = 0xffff;
    for (size_t i = 0; i < count; ++i) {
      result ^= uint16_t(data[i]) << 8;
      for (int bit = 0; bit < 8; ++bit)
        result = (result & 0x8000) ? uint16_t((result << 1) ^ 0x1021) : uint16_t(result << 1);
    }
    return result;
  }

 private:
  uint8_t input[11]{}, used = 0, attempts = 0;
  bool pending = false, queued = false, haveTelemetry = false;
  Mode requested = Sleep;
  uint16_t seq = 0, telemetrySeq = 0;
  uint32_t lastByte = 0, lastSeen = 0, sentAt = 0;

  void dropFirst() {
    --used;
    memmove(input, input + 1, used);
  }

  void feed(uint8_t next, uint32_t now) {
    input[used++] = next;
    while (used) {
      if (input[0] != 0xa5 || (used > 1 && input[1] != 0x5a)) {
        dropFirst();
        continue;
      }
      if (used < 7) return;
      const uint8_t type = input[3], len = input[6];
      if (input[2] != 1 || !((type == 0x81 && len == 2) ||
                             ((type == 0x80 || type == 0x82) && len == 1))) {
        ++badFrames;
        dropFirst();
        continue;
      }
      if (used < 9 + len) return;
      const uint16_t check = uint16_t(input[7 + len]) | (uint16_t(input[8 + len]) << 8);
      if (check != crc(input + 2, 5 + len)) {
        ++badFrames;
        dropFirst();
        continue;
      }
      handle(type, uint16_t(input[4]) | (uint16_t(input[5]) << 8), input + 7, now);
      used -= 9 + len;
      memmove(input, input + 9 + len, used);
    }
  }

  void handle(uint8_t type, uint16_t number, const uint8_t* data, uint32_t now) {
    if (type == 0x80) {
      if (!pending || !attempts || number != seq || data[0] > 1) return;
      pending = false;
      if (data[0] == 0) {
        modeConfirmed = requested == desired;
        ++acks;
      } else {
        modeConfirmed = false;
        ++failed;
      }
    } else {
      if (data[0] > 2 || (type == 0x81 && (data[1] > 100 || (!data[0] && data[1])))) return;
      const uint16_t delta = uint16_t(number - telemetrySeq);
      if (haveTelemetry && (delta == 0 || delta >= 0x8000)) return;
      haveTelemetry = true;
      telemetrySeq = number;
      if (type == 0x82) {
        const bool restore = !online && (data[0] != desired || desired != Sleep);
        if (!pending && (restore || (modeConfirmed && data[0] != desired))) {
          setMode(desired, true);
          modeConfirmed = false;
        }
      } else if (desired != Sleep && modeConfirmed) {
        reported = static_cast<State>(data[0]);
        confidence = data[1];
        resultAt = now;
        resultValid = true;
        ++results;
      }
    }
    lastSeen = now;
    online = true;
  }
};
