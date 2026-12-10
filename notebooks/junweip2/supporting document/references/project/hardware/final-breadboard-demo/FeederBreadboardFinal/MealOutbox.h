#pragma once

#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <ctime>
#include <freertos/semphr.h>
#include "FeederConfig.h"

enum class Outcome : uint8_t {
  Consumed, NoApproach, ApproachWithoutConsumption, Inconclusive, HardwareFault
};

inline const char *outcomeName(Outcome event) {
  switch (event) {
    case Outcome::Consumed: return "consumed";
    case Outcome::NoApproach: return "no_approach";
    case Outcome::ApproachWithoutConsumption: return "approach_without_consumption";
    case Outcome::Inconclusive: return "inconclusive";
    case Outcome::HardwareFault: return "hardware_fault";
  }
  return "unknown";
}

struct EventRecord {
  uint32_t sequence = 0, mealDate = 0, uptimeMs = 0;
  int64_t scheduledAt = 0, classifiedAt = 0;
  double initial = 0, target = TARGET_GRAMS, filled = 0, removed = 0;
  Outcome outcome = Outcome::Inconclusive;
  uint8_t ble = 0, vision = 0;
  bool haveInitial = false, haveFilled = false, haveRemoved = false, demo = false;
  char fault[64]{};
};

class MealOutbox {
 public:
  bool begin() {
    lock = xSemaphoreCreateMutex();
    if (!lock || !prefs.begin("feeder-outbox", false)) return false;
    lastSequence = prefs.getUInt("lastseq");
    for (uint32_t slot = 0; slot < CAPACITY; ++slot) {
      char key[8];
      slotKey(slot, key);
      if (!prefs.getBytesLength(key)) continue;
      EventRecord record;
      if (prefs.getBytesLength(key) != sizeof(record) ||
          prefs.getBytes(key, &record, sizeof(record)) != sizeof(record) ||
          !record.sequence || record.sequence % CAPACITY != slot)
        return false;
      sequenceBySlot[slot] = record.sequence;
      if (record.sequence > lastSequence) lastSequence = record.sequence;
      ++pending;
    }
    ready = true;
    if (*BOT_TOKEN && *CHAT_ID)
      senderReady = xTaskCreatePinnedToCore(run, "telegram-outbox", 12288, this, 1, nullptr, 0) == pdPASS;
    return true;
  }

  uint32_t put(EventRecord &record) {
    if (!ready || xSemaphoreTake(lock, pdMS_TO_TICKS(150)) != pdTRUE) return 0;
    // Keep unanswered records in FIFO order. Never overwrite one to make room.
    uint32_t result = 0;
    if (lastSequence <= UINT32_MAX - CAPACITY) {
      for (uint32_t increment = 1; increment <= CAPACITY; ++increment) {
        const uint32_t next = lastSequence + increment;
        if (sequenceBySlot[next % CAPACITY]) continue;
        char key[8];
        slotKey(next % CAPACITY, key);
        record.sequence = next;
        if (prefs.putBytes(key, &record, sizeof(record)) == sizeof(record)) {
          sequenceBySlot[next % CAPACITY] = next;
          lastSequence = result = next;
          ++pending;
        }
        break;
      }
    }
    xSemaphoreGive(lock);
    return result;
  }

  unsigned queued() const { return pending.load(); }
  unsigned delivered() const { return sent.load(); }
  int lastHttpStatus() const { return status.load(); }
  bool networkConfigured() const { return *BOT_TOKEN && *CHAT_ID; }
  bool senderRunning() const { return senderReady; }

 private:
  static constexpr uint32_t CAPACITY = 64;
  Preferences prefs;
  SemaphoreHandle_t lock = nullptr;
  bool ready = false, senderReady = false;
  uint32_t sequenceBySlot[CAPACITY]{}, lastSequence = 0;
  std::atomic<unsigned> pending{0}, sent{0};
  std::atomic<int> status{0};

  static void slotKey(uint32_t slot, char (&key)[8]) {
    snprintf(key, sizeof(key), "ev%u", unsigned(slot));
  }

  static void run(void *service) {
    static_cast<MealOutbox*>(service)->worker();
  }

  bool oldest(EventRecord &record) {
    if (xSemaphoreTake(lock, pdMS_TO_TICKS(100)) != pdTRUE) return false;
    uint32_t first = 0;
    for (const uint32_t sequence : sequenceBySlot) {
      if (sequence && (!first || sequence < first)) first = sequence;
    }
    char key[8];
    slotKey(first % CAPACITY, key);
    const bool found = first && prefs.getBytes(key, &record, sizeof(record)) == sizeof(record) &&
                       record.sequence == first;
    xSemaphoreGive(lock);
    return found;
  }

  void acknowledge(uint32_t seq) {
    if (xSemaphoreTake(lock, pdMS_TO_TICKS(250)) != pdTRUE) return;
    const uint32_t slot = seq % CAPACITY;
    char key[8];
    slotKey(slot, key);
    // Commit the sequence before deleting its last durable copy.
    if (sequenceBySlot[slot] == seq &&
        (prefs.getUInt("lastseq") >= seq || prefs.putUInt("lastseq", seq) == sizeof(seq)) &&
        prefs.remove(key)) {
      sequenceBySlot[slot] = 0;
      --pending;
      ++sent;
    }
    xSemaphoreGive(lock);
  }

  static String escapeForm(const String &value) {
    const char digits[] = "0123456789ABCDEF";
    String encoded;
    encoded.reserve(value.length() * 3);
    for (const unsigned char c : value) {
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') encoded += char(c);
      else {
        encoded += '%';
        encoded += digits[c >> 4];
        encoded += digits[c & 15];
      }
    }
    return encoded;
  }

  static void massText(char (&out)[24], bool known, double grams) {
    if (known) snprintf(out, sizeof(out), "%.2f", grams);
    else strcpy(out, "unknown");
  }

  bool send(const EventRecord &record) {
    char before[24], after[24], removal[24];
    massText(before, record.haveInitial, record.initial);
    massText(after, record.haveFilled, record.filled);
    massText(removal, record.haveRemoved, record.removed);
    char message[640];
    snprintf(message, sizeof(message),
             "Feeder %s\nsequence=%lu meal_id=%s-%lu\nscheduled_unix=%lld classified_unix=%lld uptime_ms=%lu"
             "\npre_g=%s target_g=%.2f post_g=%s removed_g=%s\nble=%s vision=%s\nclassification=%s fault=%s",
             record.demo ? "DEMO" : "MEAL", (unsigned long)record.sequence,
             record.demo ? "demo" : "scheduled",
             (unsigned long)(record.demo ? record.sequence : record.mealDate),
             (long long)record.scheduledAt, (long long)record.classifiedAt, (unsigned long)record.uptimeMs,
             before, record.target, after, removal,
             record.ble == 2 ? "near" : record.ble == 1 ? "far" : "unknown",
             record.vision == 2 ? "present" : record.vision == 1 ? "absent" : "unknown",
             outcomeName(record.outcome), *record.fault ? record.fault : "none");
    NetworkClientSecure tls;
    tls.useBuiltinCACertBundle();
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(5500);
    if (!http.begin(tls, String("https://api.telegram.org/bot") + BOT_TOKEN + "/sendMessage")) return false;
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    const String body = String("chat_id=") + escapeForm(CHAT_ID) + "&text=" + escapeForm(message);
    const int code = http.POST(body);
    status.store(code);
    String reply = code == 200 ? http.getString() : String();
    http.end();
    reply.replace(" ", "");
    reply.replace("\n", "");
    reply.replace("\t", "");
    reply.replace("\r", "");
    return code == 200 && reply.indexOf("\"ok\":true") >= 0;
  }

  void worker() {
    unsigned backoff = 1000;
    for (;;) {
      EventRecord record;
      if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1767225600 || !oldest(record)) {
        vTaskDelay(pdMS_TO_TICKS(250));
      } else if (send(record)) {
        acknowledge(record.sequence);
        backoff = 1000;
        vTaskDelay(pdMS_TO_TICKS(800));
      } else {
        vTaskDelay(pdMS_TO_TICKS(backoff));
        if (backoff < 16000) backoff *= 2;
      }
    }
  }
};
