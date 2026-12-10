#include <Arduino.h>
#include <BLEDevice.h>
#include <host/ble_gap.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "ControlLogic.h"
#include "QueryLogic.h"
#include "VisionLink.h"
#include "WeightService.h"
#include "MealState.h"
#include "MealOutbox.h"
#include "StableMass.h"

#if !ARDUINO_USB_CDC_ON_BOOT || ARDUINO_USB_MODE != 1 || ARDUINO_USB_MSC_ON_BOOT || ARDUINO_USB_DFU_ON_BOOT
#error "Select Hardware CDC and JTAG, USB CDC On Boot Enabled, MSC and DFU Disabled."
#endif

#if !defined(CONFIG_NIMBLE_ENABLED)
#error "Use ESP32-S3 Arduino core 3.3.12 with its bundled NimBLE stack."
#endif

// ESP32-S3 bench firmware: FEEDQ query/passive BLE + direct A4988 control.
// Not the received PCB's inverted/discrete motor interface. No camera GPIO yet.
// Pluto's over-the-air address is displayed in this conventional order.
constexpr char FIRMWARE_VERSION[] = "2026-12-01-breadboard-final";
constexpr char TARGET_ADDRESS[] = "ca:17:9e:8d:57:f0";
constexpr char TARGET_NAME[] = "PET01";
constexpr uint8_t RANDOM_ADDRESS_TYPE = 1;
constexpr uint8_t TARGET_ADDRESS_BYTES[] = {0xCA, 0x17, 0x9E, 0x8D, 0x57, 0xF0};
constexpr uint8_t STEP_PIN = 4, DIR_PIN = 5, ENABLE_N_PIN = 8;
constexpr uint32_t DEMO_STEPS = 200, PULSE_HIGH_US = 5;
constexpr uint16_t DEMO_COARSE_STEPS = 100;
constexpr uint16_t DEMO_FINE_STEPS = 40;
constexpr double DEMO_EMPTY_TOLERANCE_G = 3.0;
constexpr uint32_t DEMO_TARGET_HOLD_MS = 3000;
constexpr uint32_t DEMO_MAX_FILL_MS = 180000;
constexpr uint32_t DEMO_MAX_ON_MS = 30000;
constexpr uint8_t DEMO_MAX_BURSTS = 48;
uint16_t stepsPerSecond = 100;
PetControl::MotorRun motor;
PetControl::ProximityFilter proximity;
PetControl::QueryCycle query;
char commandLine[64];
uint8_t commandLength = 0;
bool commandOverflow = false, discardUntilNewline = false;
uint32_t logDrops = 0, staleSamples = 0, cameraStartRequests = 0;

struct RxSample {
  uint32_t receivedMs;
  int rssi;
  uint32_t sequence;
  uint32_t session;
  uint32_t queryNumber;
};

QueueHandle_t samples = nullptr;
std::atomic<uint32_t> allReports{0}, addressReports{0}, nameReports{0};
std::atomic<uint32_t> targetReports{0}, malformedReports{0}, queueDrops{0};
std::atomic<uint32_t> rxSession{0}, rxQueryNumber{0}, radioEventDrops{0};
uint32_t activeSession = 0, observationSequence = 0, ignoredSamples = 0;
bool scanActive = false, requestedQueryMode = true, modeChangePending = false;
uint32_t requestedPeriodMs = 2000;
bool radioAllowed = false;
VisionLink vision;
WeightService weight(Serial);
MealState schedule;
MealOutbox outbox;

enum class MealPhase : uint8_t { Idle, PreWeigh, Burst, Settle, Observe };
MealPhase mealPhase = MealPhase::Idle;
VoltageSample latestVoltage;
uint32_t mealDate = 0, fillAt = 0, phaseAt = 0, freshAfter = 0;
uint32_t pulseAt = 0, onMs = 0, burstLimitMs = 0, mealEpoch = 0, cameraAt = 0;
uint8_t bursts = 0;
double initialGrams = 0, currentGrams = 0, lastMass = 0, previousBurstGain = 0;
bool haveInitial = false, demoMeal = false, observedNear = false;
bool demoTargetHold = false;
uint32_t demoTargetSince = 0;
int64_t scheduledAt = 0;
StableMass stableMass, idleVolts;
uint32_t lastEligibleSample = 0, idleEpoch = 0, tareAt = 0;
uint32_t lastIdleSample = 0;
double tareVolts = 0;
bool tareReady = false;

struct MealObservation {
  bool sawPresent = false, sawAbsent = false, presentTracking = false, longVisit = false;
  bool haveRemoval = false;
  double removed = 0;
  uint32_t visitStart = 0, lastStableAt = 0;
  uint32_t entries[3]{};
  uint8_t entryCount = 0, entryIndex = 0;
  bool repeatedVisits = false;

  void updateVision(bool present, bool knownAbsent, uint32_t now) {
    if (knownAbsent) {
      sawAbsent = true;
      sawAbsentSinceEntry = true;
      presentTracking = false;
      return;
    }
    if (!present) {
      presentTracking = false;
      return;
    }
    sawPresent = true;
    if (!presentTracking) {
      presentTracking = true;
      visitStart = now;
      // Count verified transitions from absence. The first observed presence
      // also counts, while telemetry gaps cannot create repeat entrances.
      if (!entryCount || sawAbsentSinceEntry) {
        entries[entryIndex] = now;
        entryIndex = (entryIndex + 1) % 3;
        if (entryCount < 3) ++entryCount;
        if (entryCount == 3 && now - entries[entryIndex] <= 15UL * 60 * 1000)
          repeatedVisits = true;
      }
      sawAbsentSinceEntry = false;
    }
    if (now - visitStart >= 15000) longVisit = true;
  }

 private:
  bool sawAbsentSinceEntry = false;
};

MealObservation observation;

enum class RadioPhase : uint8_t {
  Configuring, Idle, StartingAdv, Advertising, StoppingAdv,
  StartingScan, Scanning, StoppingScan, Fault
};
RadioPhase radioPhase = RadioPhase::Configuring;
uint32_t radioPhaseSinceMs = 0, advertisingStartedMs = 0, lastFaultStopMs = 0;
uint8_t configured = 0;
ble_gap_adv_params queryAdvParams{};
ble_gap_disc_params receiveParams{};

enum class RadioEventKind : uint8_t { Configured, AdvStarted, AdvStopped, ScanStarted, ScanStopped, AdvEnded, ScanEnded };
enum class RadioOp : uint8_t { Configure, StartAdv, StopAdv, StartScan, StopScan };
struct RadioEvent {
  RadioEventKind kind;
  int status;
};
QueueHandle_t radioEvents = nullptr;
QueueHandle_t radioRequests = nullptr;

// Only parse/count/enqueue here. No Serial, delays or radio operations in BTC.
constexpr bool reservedForMotorOrUsb(int pin) {
  return pin == STEP_PIN || pin == DIR_PIN || pin == ENABLE_N_PIN ||
         pin == 19 || pin == 20 || pin == 43 || pin == 44;
}
static_assert(VISION_TX != VISION_RX && !reservedForMotorOrUsb(VISION_TX) &&
              !reservedForMotorOrUsb(VISION_RX),
              "Vision UART must avoid motor, native USB and UART0 pins");

int gapEvent(ble_gap_event* event, void*) {
  if (event->type == BLE_GAP_EVENT_DISC) {
    const auto& report = event->disc;
    allReports.fetch_add(1, std::memory_order_relaxed);
    bool nameMatches = false;
    if (report.length_data > 31 ||
        !PetControl::parseCompleteName(report.data, report.length_data, TARGET_NAME, nameMatches)) {
      malformedReports.fetch_add(1, std::memory_order_relaxed);
      return 0;
    }
    // NimBLE stores the six address octets least-significant first.
    bool addressMatches = true;
    for (size_t i = 0; i < sizeof(TARGET_ADDRESS_BYTES); ++i)
      if (report.addr.val[i] != TARGET_ADDRESS_BYTES[5 - i]) addressMatches = false;
    if (addressMatches) addressReports.fetch_add(1, std::memory_order_relaxed);
    if (nameMatches) nameReports.fetch_add(1, std::memory_order_relaxed);
    if (!addressMatches || !nameMatches ||
        report.addr.type != RANDOM_ADDRESS_TYPE || report.rssi == 127) return 0;

    const uint32_t sequence = targetReports.fetch_add(1, std::memory_order_relaxed) + 1;
    const uint32_t session = rxSession.load();
    if (session == 0) return 0;
    const RxSample sample{millis(), report.rssi, sequence, session, rxQueryNumber.load()};
    if (xQueueSend(samples, &sample, 0) != pdTRUE)
      queueDrops.fetch_add(1, std::memory_order_relaxed);
    return 0;
  }
  if (event->type == BLE_GAP_EVENT_ADV_COMPLETE || event->type == BLE_GAP_EVENT_DISC_COMPLETE) {
    const RadioEvent completion{
      event->type == BLE_GAP_EVENT_ADV_COMPLETE ? RadioEventKind::AdvEnded : RadioEventKind::ScanEnded,
      event->type == BLE_GAP_EVENT_ADV_COMPLETE ? event->adv_complete.reason : event->disc_complete.reason};
    if (xQueueSend(radioEvents, &completion, 0) != pdTRUE) ++radioEventDrops;
  }
  return 0;
}

// HCI calls can wait for the controller. Keep them in a separate task so the
// main loop can continue issuing STEP pulses and processing stop commands.
void radioWorker(void*) {
  RadioOp op;
  while (true) {
    if (xQueueReceive(radioRequests, &op, portMAX_DELAY) != pdTRUE) continue;
    RadioEvent completion{RadioEventKind::Configured, 0};
    switch (op) {
      case RadioOp::Configure:
        completion.status = ble_gap_adv_set_data(PetControl::QUERY_ADV_DATA, sizeof(PetControl::QUERY_ADV_DATA));
        break;
      case RadioOp::StartAdv:
        completion.kind = RadioEventKind::AdvStarted;
        completion.status = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, nullptr, BLE_HS_FOREVER,
                                              &queryAdvParams, gapEvent, nullptr);
        break;
      case RadioOp::StopAdv:
        completion.kind = RadioEventKind::AdvStopped;
        completion.status = ble_gap_adv_stop();
        if (completion.status == BLE_HS_EALREADY) completion.status = 0;
        break;
      case RadioOp::StartScan:
        completion.kind = RadioEventKind::ScanStarted;
        completion.status = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, BLE_HS_FOREVER, &receiveParams, gapEvent, nullptr);
        break;
      case RadioOp::StopScan:
        completion.kind = RadioEventKind::ScanStopped;
        completion.status = ble_gap_disc_cancel();
        if (completion.status == BLE_HS_EALREADY) completion.status = 0;
        break;
    }
    if (xQueueSend(radioEvents, &completion, 0) != pdTRUE) ++radioEventDrops;
  }
}

bool enqueueRadio(RadioOp op) {
  return xQueueSend(radioRequests, &op, 0) == pdTRUE;
}

// Logging is best effort on the USB-UART connector so it cannot stop motor timing
// or queue draining. The state machine runs even when nothing can be printed.
void logLine(const char* format, ...) {
  char line[512];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  if (length <= 0 || length >= static_cast<int>(sizeof(line)) || Serial0.availableForWrite() < length) {
    ++logDrops;
    return;
  }
  Serial0.write(reinterpret_cast<const uint8_t*>(line), static_cast<size_t>(length));
}

const char* proximityName() {
  switch (proximity.state) {
    case PetControl::Proximity::Near: return "NEAR";
    case PetControl::Proximity::Far: return "FAR";
    default: return "UNKNOWN";
  }
}

const char* radioName() {
  switch (radioPhase) {
    case RadioPhase::Configuring: return "CONFIGURING";
    case RadioPhase::Idle: return query.enabled && query.nearLatched ? "NEAR_HOLD" : "IDLE";
    case RadioPhase::StartingAdv: return "STARTING_QUERY";
    case RadioPhase::Advertising: return "QUERY_TX";
    case RadioPhase::StoppingAdv: return "STOPPING_QUERY";
    case RadioPhase::StartingScan: return "STARTING_RX";
    case RadioPhase::Scanning: return query.enabled ? "REPLY_WINDOW" : "PASSIVE_RX";
    case RadioPhase::StoppingScan: return "STOPPING_RX";
    default: return "FAULT";
  }
}

void setRadioPhase(RadioPhase phase, uint32_t now) {
  radioPhase = phase;
  radioPhaseSinceMs = now;
}

void radioFault(const char* reason, int error) {
  rxSession.store(0);
  query.windowOpen = false;
  proximity.clearEvidence();
  setRadioPhase(RadioPhase::Fault, millis());
  logLine("ERROR: BLE %s code=%d; queries halted. Reset board after checking log.\n", reason, error);
  // Best-effort stop, retried by loop even if a start was still pending.
  enqueueRadio(RadioOp::StopAdv);
  enqueueRadio(RadioOp::StopScan);
}

void requestScanStop(uint32_t now) {
  rxSession.store(0);
  setRadioPhase(RadioPhase::StoppingScan, now);
  if (!enqueueRadio(RadioOp::StopScan)) radioFault("stop scan queue", -1);
}

void requestScanStart(uint32_t now) {
  setRadioPhase(RadioPhase::StartingScan, now);
  if (!enqueueRadio(RadioOp::StartScan)) radioFault("start scan queue", -1);
}

void requestAdvStop(uint32_t now) {
  setRadioPhase(RadioPhase::StoppingAdv, now);
  if (!enqueueRadio(RadioOp::StopAdv)) radioFault("stop advertising queue", -1);
}

void selectBleMode(bool queries, uint32_t periodMs) {
  radioAllowed = true;
  requestedQueryMode = queries;
  requestedPeriodMs = periodMs;
  modeChangePending = true;
  logLine("MODE_REQUEST mode=%s period_ms=%lu; takes effect after radio stop.\n",
          queries ? "QUERY" : "PASSIVE", static_cast<unsigned long>(periodMs));
}

void serviceRadio() {
  const uint32_t now = millis();
  if (radioEventDrops.load() != 0 && radioPhase != RadioPhase::Fault)
    radioFault("completion queue overflow", -1);
  RadioEvent event;
  while (xQueueReceive(radioEvents, &event, 0) == pdTRUE) {
    if (radioPhase == RadioPhase::Fault) {
      if (event.kind == RadioEventKind::ScanStopped && event.status == 0)
        scanActive = false;
      continue;
    }
    if (event.kind == RadioEventKind::AdvEnded || event.kind == RadioEventKind::ScanEnded) {
      // The app never requests a finite-duration operation. Host/reset/end
      // events while active invalidate this round; a successful API stop is
      // reported separately by radioWorker.
      if ((event.kind == RadioEventKind::AdvEnded && radioPhase == RadioPhase::Advertising) ||
          (event.kind == RadioEventKind::ScanEnded && radioPhase == RadioPhase::Scanning))
        radioFault("unexpected radio end", event.status);
      continue;
    }
    if (event.status != 0) { radioFault("GAP completion", event.status); break; }
    switch (event.kind) {
      case RadioEventKind::Configured: configured = 3; break;
      case RadioEventKind::AdvStarted:
        if (radioPhase != RadioPhase::StartingAdv) { radioFault("unexpected ADV start", -1); break; }
        advertisingStartedMs = now;
        setRadioPhase(RadioPhase::Advertising, now);
        logLine("QUERY_TX round=%lu name=FEEDQ adv_data=06094645454451 burst_ms=300 period_ms=%lu\n",
                static_cast<unsigned long>(query.number), static_cast<unsigned long>(query.periodMs));
        break;
      case RadioEventKind::AdvStopped:
        if (radioPhase != RadioPhase::StoppingAdv) { radioFault("unexpected ADV stop", -1); break; }
        setRadioPhase(RadioPhase::Idle, now);
        if (!modeChangePending && radioAllowed) requestScanStart(now);
        break;
      case RadioEventKind::ScanStarted:
        if (radioPhase != RadioPhase::StartingScan) { radioFault("unexpected scan start", -1); break; }
        scanActive = true;
        setRadioPhase(RadioPhase::Scanning, now);
        if (query.enabled) query.openWindow(now);
        ++activeSession;
        if (activeSession == 0) ++activeSession;
        rxQueryNumber.store(query.enabled ? query.number : 0);
        rxSession.store(activeSession);
        logLine("RX_READY mode=%s round=%lu window_ms=%lu\n", query.enabled ? "QUERY" : "PASSIVE",
                static_cast<unsigned long>(query.enabled ? query.number : 0),
                static_cast<unsigned long>(query.enabled ? PetControl::QueryCycle::WINDOW_MS : 0));
        break;
      case RadioEventKind::ScanStopped:
        if (radioPhase != RadioPhase::StoppingScan) { radioFault("unexpected scan stop", -1); break; }
        scanActive = false;
        setRadioPhase(RadioPhase::Idle, now);
        break;
      default: break;
    }
  }
  if (radioPhase == RadioPhase::Fault) {
    if (uint32_t(now - lastFaultStopMs) >= 1000) {
      lastFaultStopMs = now;
      enqueueRadio(RadioOp::StopAdv);
      enqueueRadio(RadioOp::StopScan);
    }
    return;
  }
  if (radioPhase == RadioPhase::Configuring && configured == 3)
    setRadioPhase(RadioPhase::Idle, now);
  if ((radioPhase == RadioPhase::Configuring || radioPhase == RadioPhase::StartingAdv ||
       radioPhase == RadioPhase::StoppingAdv || radioPhase == RadioPhase::StartingScan ||
       radioPhase == RadioPhase::StoppingScan) && uint32_t(now - radioPhaseSinceMs) >= 3000) {
    radioFault("completion timeout", -1);
    return;
  }
  if (!radioAllowed) {
    if (radioPhase == RadioPhase::Scanning) requestScanStop(now);
    else if (radioPhase == RadioPhase::Advertising) requestAdvStop(now);
    return;
  }
  if (modeChangePending) {
    if (radioPhase == RadioPhase::Scanning) {
      query.windowOpen = false;
      requestScanStop(now);
    } else if (radioPhase == RadioPhase::Advertising) {
      requestAdvStop(now);
    } else if (radioPhase == RadioPhase::Idle) {
      query = PetControl::QueryCycle{};
      query.enabled = requestedQueryMode;
      query.periodMs = requestedPeriodMs;
      proximity = PetControl::ProximityFilter{};
      observationSequence = 0;
      proximity.maxSampleGapMs = query.enabled ? query.maxSampleGapMs() : 3000;
      proximity.nearSamplesRequired = query.enabled ? PetControl::QueryCycle::NEAR_REPLY_COUNT : 5;
      modeChangePending = false;
      logLine("MODE mode=%s period_ms=%lu proximity=UNKNOWN\n", query.enabled ? "QUERY" : "PASSIVE",
              static_cast<unsigned long>(query.periodMs));
    }
    return;
  }
  if (query.enabled && query.nearLatched) {
    rxSession.store(0);
    if (radioPhase == RadioPhase::Scanning) requestScanStop(now);
    else if (radioPhase == RadioPhase::Advertising) requestAdvStop(now);
    return;
  }
  if (radioPhase == RadioPhase::Advertising &&
      uint32_t(now - advertisingStartedMs) >= PetControl::QueryCycle::BURST_MS) {
    requestAdvStop(now);
  } else if (radioPhase == RadioPhase::Scanning && query.enabled && query.expired(now)) {
    const bool missing = query.closeWindow();
    if (missing) proximity.clearEvidence();
    logLine("QUERY_RESULT round=%lu received=%u result=%s\n", static_cast<unsigned long>(query.number),
            query.accepted ? 1u : 0u, missing ? "NO_REPLY" : "PET01_IN_WINDOW");
    requestScanStop(now);
  } else if (radioPhase == RadioPhase::Idle) {
    if (!query.enabled) requestScanStart(now);
    else if (query.due(now)) {
      query.begin(now);
      setRadioPhase(RadioPhase::StartingAdv, now);
      if (!enqueueRadio(RadioOp::StartAdv)) radioFault("start advertising queue", -1);
    }
  }
}

void releaseMotorOutputs() {
  digitalWrite(ENABLE_N_PIN, HIGH);
  pinMode(ENABLE_N_PIN, OUTPUT);
  digitalWrite(STEP_PIN, LOW);
}

void stopMotor() {
  motor.halt(millis());
  releaseMotorOutputs();
  logLine("RELEASED commanded_steps=%lu elapsed_ms=%lu\n",
          static_cast<unsigned long>(motor.sent), static_cast<unsigned long>(motor.elapsed(millis())));
}

void startMotor(bool direction, uint32_t steps, uint32_t durationMs) {
  if (motor.active) return;
  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, direction ? HIGH : LOW);
  delayMicroseconds(5);  // DIR setup; the scheduler adds 2 ms for current settling.
  if (!motor.start(direction, steps, stepsPerSecond, durationMs, micros(), millis())) {
    logLine("ERROR: motor busy or invalid motion request.\n");
    return;
  }
  digitalWrite(ENABLE_N_PIN, LOW);
  pinMode(ENABLE_N_PIN, OUTPUT);
  logLine("MOTOR START direction=%s steps=%lu duration_ms=%lu requested_steps_s=%u\n",
          direction ? "f" : "r", static_cast<unsigned long>(steps),
          static_cast<unsigned long>(durationMs), stepsPerSecond);
}

bool calibratedMass(uint32_t now, double &grams, uint32_t reserveMs);
bool validFillMass(uint32_t now, double &grams, bool demo, uint32_t reserveMs = 0);
void faultMeal(const char *reason);

void serviceMotor() {
  if (mealPhase == MealPhase::Burst && motor.active) {
    const uint32_t elapsed = millis() - pulseAt;
    const uint32_t onLimitMs = demoMeal ? DEMO_MAX_ON_MS : MAX_ON_MS;
    if (elapsed >= burstLimitMs || elapsed + onMs >= onLimitMs) {
      faultMeal("motor time budget");
      return;
    }
    double grams = 0;
    if (mealEpoch != weight.generation() || !validFillMass(millis(), grams, demoMeal)) {
      faultMeal("weight invalid before STEP");
      return;
    }
  }
  const PetControl::MotorEvent event = motor.tick(micros(), millis());
  if (event == PetControl::MotorEvent::Pulse) {
    digitalWrite(STEP_PIN, HIGH);
    delayMicroseconds(PULSE_HIGH_US);
    digitalWrite(STEP_PIN, LOW);
  } else if (event == PetControl::MotorEvent::Done || event == PetControl::MotorEvent::Timeout) {
    releaseMotorOutputs();
    logLine("%s commanded_steps=%lu elapsed_ms=%lu\n",
            event == PetControl::MotorEvent::Done ? "DONE" : "TIMEOUT",
            static_cast<unsigned long>(motor.sent), static_cast<unsigned long>(motor.elapsed(millis())));
  }
}

bool calibratedMass(uint32_t now, double &grams, uint32_t reserveMs = 0) {
  const Calibration &cal = schedule.calibration;
  if (!weight.healthy(latestVoltage, now, reserveMs)) return false;
  const bool calibrated = cal.valid() && cal.instrument == latestVoltage.instrument;
  grams = (latestVoltage.volts - (calibrated ? cal.offset : NOMINAL_TARE_VOLTS)) /
          (calibrated ? cal.slope : NOMINAL_VOLTS_PER_GRAM);
  return std::isfinite(grams) && grams >= -100 && grams <= 5000;
}

bool validFillMass(uint32_t now, double &grams, bool demo, uint32_t reserveMs) {
  if (!calibratedMass(now, grams, reserveMs)) return false;
  const double emptyTolerance = demo ? DEMO_EMPTY_TOLERANCE_G : STABILITY_SPAN_G;
  return grams >= -emptyTolerance && grams <= 100;
}

void endObservation() {
  radioAllowed = false;
  rxSession.store(0);
  vision.setMode(VisionLink::Sleep);
  mealPhase = MealPhase::Idle;
}

void reportMeal(Outcome outcome, const char *fault = "") {
  EventRecord record;
  record.demo = demoMeal;
  record.mealDate = mealDate;
  record.scheduledAt = scheduledAt;
  record.uptimeMs = millis();
  record.classifiedAt = schedule.timeReady(record.uptimeMs) ? time(nullptr) : 0;
  record.initial = initialGrams;
  record.filled = currentGrams;
  record.haveInitial = haveInitial;
  record.haveFilled = mealPhase == MealPhase::Observe;
  record.haveRemoved = observation.haveRemoval;
  record.removed = observation.removed;
  record.ble = observedNear ? 2 : proximity.state == PetControl::Proximity::Far ? 1 : 0;
  record.vision = observation.sawPresent ? 2 : observation.sawAbsent ? 1 : 0;
  record.outcome = outcome;
  snprintf(record.fault, sizeof(record.fault), "%s", fault);
  const uint32_t queued = outbox.put(record);
  logLine("CLASSIFICATION=%s sequence=%lu pre=%.2f post=%.2f removed=%.2f evidence=%u/%u/%u fault=%s\n",
          outcomeName(outcome), (unsigned long)queued, record.initial, record.filled, record.removed,
          record.haveInitial, record.haveFilled, record.haveRemoved, *fault ? fault : "none");
  if (!queued) logLine("REPORT ERROR: outbox full or NVS unavailable.\n");
}

void faultMeal(const char *reason) {
  stopMotor();
  const bool persisted = demoMeal || schedule.commit(mealDate, MealStatus::Fault, initialGrams, currentGrams);
  reportMeal(Outcome::HardwareFault, reason);
  endObservation();
  logLine("MEAL FAULT date=%lu reason=%s saved=%u\n",
          static_cast<unsigned long>(mealDate), reason, persisted);
}

void finishFill(MealStatus result, uint32_t now) {
  if (!demoMeal && !schedule.commit(mealDate, result, initialGrams, currentGrams)) {
    faultMeal("write completion");
    return;
  }
  mealPhase = MealPhase::Observe;
  phaseAt = now;
  freshAfter = now;
  stableMass.reset();
  lastEligibleSample = 0;
  selectBleMode(true, 2000);
  vision.setMode(VisionLink::LowDuty);
  logLine("MEAL date=%lu state=%s initial=%.2f final=%.2f\n",
          static_cast<unsigned long>(mealDate), result == MealStatus::Done ? "DONE" : "SKIPPED",
          initialGrams, currentGrams);
}

void beginMeal(uint32_t date, uint32_t now, bool demo) {
  demoMeal = demo;
  mealDate = date;
  scheduledAt = schedule.timeReady(now) ? time(nullptr) : 0;
  initialGrams = currentGrams = lastMass = previousBurstGain = 0;
  haveInitial = observedNear = false;
  demoTargetHold = false;
  observation = MealObservation{};
  proximity = PetControl::ProximityFilter{};
  onMs = bursts = 0;
  fillAt = freshAfter = now;
  mealEpoch = weight.generation();
  stableMass.reset();
  lastEligibleSample = 0;
  radioAllowed = false;
  rxSession.store(0);
  vision.setMode(VisionLink::Sleep);
  mealPhase = MealPhase::PreWeigh;
  logLine("PRE_WEIGH demo=%u date=%lu target=%.1f ms=%lu\n", demoMeal,
          (unsigned long)mealDate, TARGET_GRAMS, (unsigned long)now);
}

bool addMealSample(double grams, double &median) {
  if (lastEligibleSample && latestVoltage.sequence != lastEligibleSample + 1) stableMass.reset();
  lastEligibleSample = latestVoltage.sequence;
  return stableMass.add(grams, STABILITY_SPAN_G, median);
}

void observeMeal(uint32_t now, bool received) {
  if (observedNear && now - cameraAt >= ACTIVE_VISION_MS) vision.setMode(VisionLink::LowDuty);
  const bool known = vision.online && vision.modeConfirmed && vision.resultValid;
  observation.updateVision(known && vision.reported == VisionLink::Present,
                           known && vision.reported == VisionLink::Absent, now);
  double grams = 0, median = 0;
  const bool valid = validFillMass(now, grams, demoMeal);
  if (!valid) {
    stableMass.reset();
    lastEligibleSample = 0;
  } else if (received && int32_t(latestVoltage.startedAt - freshAfter) >= 0 && addMealSample(grams, median)) {
    observation.haveRemoval = true;
    observation.lastStableAt = now;
    observation.removed = std::max(0.0, currentGrams - median);
  }
  const bool freshRemoval = observation.haveRemoval && valid &&
                            now - observation.lastStableAt < WEIGHT_MAX_AGE_MS;
  if (freshRemoval && observation.sawPresent && observation.removed >= 5.0) {
    reportMeal(Outcome::Consumed);
  } else if (now - phaseAt >= (demoMeal ? DEMO_OBSERVE_MS : OBSERVE_MS)) {
    Outcome outcome = Outcome::Inconclusive;
    if (freshRemoval && observation.removed < 5.0) {
      if (observation.longVisit || observation.repeatedVisits) outcome = Outcome::ApproachWithoutConsumption;
      else if (!observedNear && !observation.sawPresent && observation.sawAbsent && known &&
               radioPhase != RadioPhase::Fault)
        outcome = Outcome::NoApproach;
    }
    observation.haveRemoval = freshRemoval;
    reportMeal(outcome);
  } else {
    return;
  }
  endObservation();
}

void serviceMeal() {
  const bool received = weight.take(latestVoltage);
  const uint32_t now = millis();
  const uint32_t due = schedule.tick(now);
  if (mealPhase == MealPhase::Idle) {
    if (idleEpoch != weight.generation() || motor.active || !weight.healthy(latestVoltage, now)) {
      idleEpoch = weight.generation();
      idleVolts.reset();
      lastIdleSample = 0;
      tareReady = false;
    } else if (received) {
      if (lastIdleSample && latestVoltage.sequence != lastIdleSample + 1) idleVolts.reset();
      lastIdleSample = latestVoltage.sequence;
      const auto &cal = schedule.calibration;
      const double span = STABILITY_SPAN_G * std::abs(cal.valid() && cal.instrument == latestVoltage.instrument
                                                     ? cal.slope : NOMINAL_VOLTS_PER_GRAM);
      tareReady = idleVolts.add(latestVoltage.volts, span, tareVolts);
      tareAt = now;
    }
    if (!due || motor.active) return;
    beginMeal(due, now, false);
  }
  if (mealPhase == MealPhase::Observe) {
    observeMeal(now, received);
    return;
  }

  double grams = 0;
  const uint32_t fillLimitMs = demoMeal ? DEMO_MAX_FILL_MS : MAX_FILL_MS;
  const uint32_t onLimitMs = demoMeal ? DEMO_MAX_ON_MS : MAX_ON_MS;
  const uint8_t burstLimit = demoMeal ? DEMO_MAX_BURSTS : MAX_BURSTS;
  if (mealEpoch != weight.generation() || now - fillAt >= fillLimitMs ||
      (mealPhase == MealPhase::PreWeigh && now - fillAt >= 15000)) {
    faultMeal("DMM disconnected or weighing/fill timeout");
    return;
  }
  if (!validFillMass(now, grams, demoMeal)) {
    stableMass.reset();
    lastEligibleSample = 0;
    demoTargetHold = false;
    if (mealPhase != MealPhase::PreWeigh || weight.healthy(latestVoltage, now))
      faultMeal("missing or out-of-range fill weight");
    return;
  }
  if (mealPhase == MealPhase::Burst) {
    const uint32_t elapsed = now - pulseAt;
    if (elapsed >= burstLimitMs || elapsed + onMs >= onLimitMs) {
      faultMeal("motor time budget");
    } else if (!motor.active) {
      onMs += elapsed;
      freshAfter = now + SETTLE_MS;
      stableMass.reset();
      lastEligibleSample = 0;
      mealPhase = MealPhase::Settle;
    }
    return;
  }
  // A conversion may have started during motion. Only use post-settle starts.
  if (!received || int32_t(latestVoltage.startedAt - freshAfter) < 0) return;
  if (demoMeal) {
    if (grams < TARGET_GRAMS || latestVoltage.sequence - lastEligibleSample != 1) {
      demoTargetHold = false;
    }
    if (grams >= TARGET_GRAMS && !demoTargetHold) {
      demoTargetHold = true;
      demoTargetSince = latestVoltage.startedAt;
      logLine("TARGET HOLD grams=%.2f required_ms=%lu\n", grams,
              static_cast<unsigned long>(DEMO_TARGET_HOLD_MS));
    }
  }
  double median = 0;
  if (!addMealSample(grams, median)) return;
  currentGrams = std::max(0.0, median);
  const double deficit = TARGET_GRAMS - currentGrams;
  if (demoMeal && demoTargetHold &&
      (deficit > 0 || latestVoltage.startedAt - demoTargetSince < DEMO_TARGET_HOLD_MS)) return;
  if (demoMeal && !demoTargetHold && deficit <= 0) return;
  if (mealPhase == MealPhase::PreWeigh) {
    initialGrams = currentGrams;
    haveInitial = true;
    if (deficit <= 0) {
      finishFill(MealStatus::Skipped, now);
      return;
    }
    if (!demoMeal && !schedule.commit(mealDate, MealStatus::Started, initialGrams, currentGrams)) {
      faultMeal("write STARTED");
      return;
    }
  } else {
    if (deficit <= 0) {
      finishFill(MealStatus::Done, now);
      return;
    }
    const double gain = currentGrams - lastMass;
    // During the supervised demo the operator may load the hopper after motion starts.
    if (!demoMeal && bursts >= 2 && gain + previousBurstGain < MIN_PAIR_GAIN_G) {
      faultMeal("less than 0.5 g gained over two bursts");
      return;
    }
    previousBurstGain = gain;
  }
  lastMass = currentGrams;
  const uint16_t coarseSteps = demoMeal ? DEMO_COARSE_STEPS : COARSE_STEPS;
  const uint16_t fineSteps = demoMeal ? DEMO_FINE_STEPS : FINE_STEPS;
  const uint16_t steps = deficit > 5 ? coarseSteps : fineSteps;
  burstLimitMs = (1000UL * steps + stepsPerSecond - 1) / stepsPerSecond + 100;
  // Demo bursts can span multiple DMM samples; serviceMotor checks freshness before stepping.
  const uint32_t sampleReserveMs = demoMeal ? 0 : burstLimitMs;
  if (!steps || bursts >= burstLimit || onMs + burstLimitMs > onLimitMs ||
      !validFillMass(millis(), grams, demoMeal, sampleReserveMs)) {
    faultMeal("insufficient motor budget or sample lifetime");
    return;
  }
  pulseAt = millis();
  mealPhase = MealPhase::Burst;
  ++bursts;
  startMotor(true, steps, 0);
  if (!motor.active) faultMeal("could not start motor");
}

void serviceVision(uint32_t now) {
  vision.tick(now);
  static uint32_t previous = 0;
  if (previous == vision.results) return;
  previous = vision.results;
  logLine("VISION state=%u confidence=%u ms=%lu\n",
          vision.reported, vision.confidence, static_cast<unsigned long>(vision.resultAt));
}

void processCommand(const char* line) {
  while (*line == ' ' || *line == '\t') ++line;
  if (*line == '\0') return;
  if (mealPhase != MealPhase::Idle) {
    logLine("ERROR: automatic meal active; s stops it.\n");
    return;
  }
  if (std::strncmp(line, "cam ", 4) == 0 && line[4] >= '0' && line[4] <= '2' && !line[5]) {
    vision.setMode(static_cast<VisionLink::Mode>(line[4] - '0'), true);
    return;
  }
  if (std::strcmp(line, "demo") == 0) {
    double grams = 0;
    const uint32_t now = millis();
    if (!validFillMass(now, grams, true)) {
      logLine("DEMO REJECTED: need live DMM and bowl in range. Check tare and slope direction.\n");
      return;
    }
    beginMeal(0, now, true);
    return;
  }
  if (std::strncmp(line, "at ", 3) == 0) {
    unsigned hour, minute;
    char extra;
    if (sscanf(line + 3, "%2u:%2u %c", &hour, &minute, &extra) != 2 || hour > 23 || minute > 59 ||
        !schedule.storageReady || !*WIFI_SSID) {
      logLine("ERROR: at HH:MM requires configured Wi-Fi, working NVS and a valid local time.\n");
      return;
    }
    schedule.setSchedule(true, uint8_t(hour), uint8_t(minute));
    logLine("SCHEDULE session armed %02u:%02u local. NTP synced=%u.\n", hour, minute, schedule.timeReady(millis()));
    return;
  }
  if (std::strcmp(line, "off") == 0) {
    schedule.setSchedule(false, 0, 0);
    logLine("SCHEDULE session disabled.\n");
    return;
  }
  if (std::strcmp(line, "tare") == 0) {
    const uint32_t now = millis();
    const auto &previous = schedule.calibration;
    Calibration next;
    next.instrument = latestVoltage.instrument;
    next.version = 1;
    next.slope = previous.valid() && previous.instrument == next.instrument ? previous.slope : NOMINAL_VOLTS_PER_GRAM;
    next.offset = tareVolts;
    if (!tareReady || now - tareAt >= WEIGHT_MAX_AGE_MS ||
        !weight.healthy(latestVoltage, now) || !schedule.saveCalibration(next)) {
      logLine("TARE REJECTED: need five stable fresh samples with empty bowl installed.\n");
      return;
    }
    logLine("TARE SAVED offset_mV=%.6f slope_uV_per_g=%.4f\n", next.offset * 1000.0, next.slope * 1e6);
    idleVolts.reset();
    tareReady = false;
    return;
  }
  if (std::strncmp(line, "cal ", 4) == 0) {
    Calibration next;
    char extra;
    if (sscanf(line + 4, "%lf %lf %c", &next.slope, &next.offset, &extra) != 2) {
      logLine("ERROR: cal <V_per_g> <V_offset>\n");
      return;
    }
    const uint32_t now = millis();
    next.instrument = latestVoltage.instrument;
    next.version = 1;
    const bool saved = weight.healthy(latestVoltage, now) && schedule.saveCalibration(next);
    if (saved) {
      idleVolts.reset();
      tareReady = false;
    }
    logLine("CAL %s\n", saved ? "SAVED" : "REJECTED");
    return;
  }
  const char command = *line++;
  while (*line == ' ' || *line == '\t') ++line;
  if (command == 'p' && *line == '\0') {
    selectBleMode(false, 2000);
  } else if (command == 'q') {
    if (*line == '\0' || std::strcmp(line, "2") == 0) selectBleMode(true, 2000);
    else if (std::strcmp(line, "5") == 0) selectBleMode(true, 5000);
    else if (std::strcmp(line, "10") == 0) selectBleMode(true, 10000);
    else logLine("ERROR: use q, q 2, q 5, q 10, or p.\n");
  } else if (command == 'f' || command == 'r') {
    if (*line == '\0') startMotor(command == 'f', DEMO_STEPS, 0);
    else {
      uint32_t seconds = 0;
      if (PetControl::parseSeconds(line, seconds)) startMotor(command == 'f', 0, seconds * 1000UL);
      else logLine("ERROR: use f 5 or r 3; whole seconds must be 1..15.\n");
    }
  } else if (command == 't' && *line == '\0') {
    startMotor(true, 100000UL, 0);
  } else if (command >= '1' && command <= '3' && *line == '\0') {
    stepsPerSecond = command == '1' ? 50 : (command == '2' ? 100 : 200);
    logLine("Requested steps/s=%u\n", stepsPerSecond);
  } else {
    logLine("Use demo | tare | cal <V/g> <V> | at HH:MM | off | cam 0/1/2 | q [2/5/10] | p | f/r [s] | 1/2/3 | s | t.\n");
  }
}

void serviceCommands() {
  // Bound serial work so a continuous input stream cannot starve the motor/BLE.
  for (uint16_t bytes = 0; bytes < 64 && Serial0.available() > 0; ++bytes) {
    const char c = static_cast<char>(Serial0.read());
    if ((c == 's' || c == 'S') && (motor.active || !commandLength) && !discardUntilNewline) {
      if (mealPhase == MealPhase::Observe) {
        reportMeal(Outcome::Inconclusive, "operator ended observation");
        endObservation();
      } else if (mealPhase != MealPhase::Idle) faultMeal("operator stop");
      else {
        stopMotor();
        endObservation();
      }
      commandLength = 0;
      commandOverflow = false;
      discardUntilNewline = true;
    } else if (discardUntilNewline) {
      if (c == '\r' || c == '\n') discardUntilNewline = false;
    } else if (motor.active) {
      commandLength = 0;
      commandOverflow = false;  // While moving, other commands are discarded.
    } else if (c == '\r' || c == '\n') {
      commandLine[commandLength] = '\0';
      const bool overflow = commandOverflow;
      commandLength = 0;
      commandOverflow = false;
      if (overflow) logLine("ERROR: command too long.\n");
      else processCommand(commandLine);
    } else if (!commandOverflow) {
      if (commandLength < sizeof(commandLine) - 1) commandLine[commandLength++] = c;
      else commandOverflow = true;
    }
  }
}

void serviceSamples() {
  if (!radioAllowed) return;
  RxSample sample;
  for (uint8_t drained = 0; drained < 64 && xQueueReceive(samples, &sample, 0) == pdTRUE; ++drained) {
    const uint32_t now = millis();
    if (modeChangePending || !scanActive || sample.session != activeSession || rxSession.load() == 0) {
      ++ignoredSamples; continue;
    }
    const bool stale = static_cast<uint32_t>(now - sample.receivedMs) > PetControl::ProximityFilter::MAX_SAMPLE_AGE_MS;
    if (stale) { ++staleSamples; proximity.clearEvidence(); continue; }
    if (query.enabled && !query.takeReply(sample.queryNumber, sample.receivedMs, now)) { ++ignoredSamples; continue; }
    const uint32_t sequence = query.enabled ? ++observationSequence : sample.sequence;
    const bool changed = proximity.observe(sample.rssi, sample.receivedMs, sequence, now);
    logLine("RX ms=%lu name=PET01 addr=CA:17:9E:8D:57:F0 rssi_dbm=%d near_count=%u far_count=%u proximity=%s round=%lu mode=%s\n",
            static_cast<unsigned long>(sample.receivedMs), sample.rssi,
            proximity.nearCount, proximity.farCount, proximityName(),
            static_cast<unsigned long>(sample.queryNumber), query.enabled ? "QUERY" : "PASSIVE");
    if (changed) {
      logLine("STATE tag_name=PET01 state=%s\n", proximityName());
      if (proximity.state == PetControl::Proximity::Near) {
        if (query.enabled) {
          query.latchNear();
          rxSession.store(0);
          logLine("QUERY_STOP reason=NEAR near_samples=3 action=HOLD; q re-arms manually.\n");
        }
        ++cameraStartRequests;
        vision.setMode(VisionLink::Active);
        observedNear = true;
        cameraAt = now;
        logLine("CAMERA_START_REQUEST pet=PET01 count=%lu action=UART\n",
                static_cast<unsigned long>(cameraStartRequests));
      }
    }
  }
  if (!(query.enabled && query.nearLatched)) proximity.expire(millis());
}

void setup() {
  // Direct A4988 EN requires a physical 10 kOhm pull-up to 3.3 V.
  // STEP/DIR each require a separate 10 kOhm pull-down. No automatic motion.
  pinMode(ENABLE_N_PIN, INPUT_PULLUP);
  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, LOW);
  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  Serial0.setTxBufferSize(2048);
  Serial0.begin(115200);
  Serial.setRxBufferSize(4096);
  Serial.setTxTimeoutMs(50);
  Serial.begin(115200);
  vision.begin();
  schedule.begin();
  if (!outbox.begin()) logLine("ERROR: event outbox unavailable.\n");
  if (!weight.begin()) logLine("ERROR: DMM task could not start.\n");
  samples = xQueueCreate(64, sizeof(RxSample));
  radioEvents = xQueueCreate(16, sizeof(RadioEvent));
  radioRequests = xQueueCreate(8, sizeof(RadioOp));
  if (samples == nullptr || radioEvents == nullptr || radioRequests == nullptr) {
    while (true) { Serial0.println("ERROR: cannot allocate RX queue"); delay(1000); }
  }
  BLEDevice::init(PetControl::QUERY_NAME);
  queryAdvParams.itvl_min = queryAdvParams.itvl_max = 0x00A0; // 100 ms plus advDelay.
  queryAdvParams.conn_mode = BLE_GAP_CONN_MODE_NON;
  queryAdvParams.disc_mode = BLE_GAP_DISC_MODE_NON;
  queryAdvParams.channel_map = 7; // legacy LE 1M, channels 37/38/39
  queryAdvParams.filter_policy = 0;
  receiveParams.passive = 1;
  receiveParams.itvl = 160; // 100 ms
  receiveParams.window = 158; // 98.75 ms
  receiveParams.filter_duplicates = 0;
  proximity.maxSampleGapMs = query.maxSampleGapMs();
  proximity.nearSamplesRequired = PetControl::QueryCycle::NEAR_REPLY_COUNT;
  logLine("Firmware %s: PET01 BLE + direct A4988, STEP=4 DIR=5 EN_N=8.\n", FIRMWARE_VERSION);
  logLine("BLE local_addr=%s type=PUBLIC; schedules gate radio; q/q 2/q 5/q 10=query, p=legacy passive.\n",
          BLEDevice::getAddress().toString().c_str());
  logLine("VISION UART1 115200 8N1 TX=%d RX=%d protocol=A55A/CRC16. cam 0/1/2; cal slope offset.\n",
          VISION_TX, VISION_RX);
  logLine("Right USB: 34461A relay. Left UART: this console. schedule=%u WiFi=%u Telegram=%u sender=%u\n",
          schedule.enabled(), *WIFI_SSID != '\0', outbox.networkConfigured(), outbox.senderRunning());
  logLine("demo starts one 20g meal and a 60s observation; tare with empty bowl; at HH:MM arms schedule.\n");
  logLine("f/r=200 steps; f 5/r 3=1..15 s; 1/2/3=50/100/200 steps/s; s=release; t=timeout. New Line.\n");
  radioPhaseSinceMs = millis();
  if (xTaskCreatePinnedToCore(radioWorker, "pet-ble-radio", 4096, nullptr, 1, nullptr, 0) != pdPASS) {
    radioFault("worker allocation", -1);
  } else if (!enqueueRadio(RadioOp::Configure)) radioFault("configure queue", -1);
}

void loop() {
  static uint32_t lastStatusMs = 0;
  serviceCommands();
  serviceVision(millis());
  serviceMeal();
  serviceMotor();
  serviceSamples();
  serviceRadio();
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastStatusMs) >= 2000) {
    lastStatusMs = now;
    double grams = 0;
    const bool valid = calibratedMass(now, grams);
    const bool voltageValid = weight.healthy(latestVoltage, now);
    const auto &cal = schedule.calibration;
    logLine("DMM stage=%u failures=%lu id=%08lx fresh=%u voltage_mV=%.6f mass_valid=%u grams=%.3f curve=%s NTP=%u meal=%u last_date=%lu\n",
            weight.stageCode(), (unsigned long)weight.errors(), (unsigned long)weight.configuredInstrument(),
            voltageValid, latestVoltage.volts * 1000.0, valid, grams,
            cal.valid() && cal.instrument == latestVoltage.instrument ? "stored" : "nominal",
            schedule.timeReady(now), unsigned(mealPhase), (unsigned long)schedule.record.date);
    logLine("REPORT queued=%u delivered=%u http=%d\n", outbox.queued(), outbox.delivered(), outbox.lastHttpStatus());
    logLine("VISION online=%u mode=%u confirmed=%u ack=%lu fail=%lu result=%lu crc_or_frame_error=%lu\n",
            vision.online, vision.desired, vision.modeConfirmed,
            static_cast<unsigned long>(vision.acks), static_cast<unsigned long>(vision.failed),
            static_cast<unsigned long>(vision.results), static_cast<unsigned long>(vision.badFrames));
    const uint32_t age = proximity.haveSample ? now - proximity.lastMs : 0;
    const char* state = query.enabled && query.nearLatched ? "NEAR_LATCHED" :
                        (!proximity.haveSample ? "WAITING" : (proximity.fresh(now) ? "RECEIVING" : "NO_RECENT_TARGET"));
    logLine("STATUS ms=%lu scan=%u reports=%lu addr_hits=%lu name_hits=%lu target=%lu bad_ad=%lu dropped=%lu state=%s last_age_ms=%lu proximity=%s near_count=%u far_count=%u motor=%s camera_requests=%lu stale=%lu log_dropped=%lu\n",
                  static_cast<unsigned long>(now), scanActive ? 1u : 0u,
                  static_cast<unsigned long>(allReports.load()), static_cast<unsigned long>(addressReports.load()),
                  static_cast<unsigned long>(nameReports.load()), static_cast<unsigned long>(targetReports.load()),
                  static_cast<unsigned long>(malformedReports.load()), static_cast<unsigned long>(queueDrops.load()), state,
                  static_cast<unsigned long>(age), proximityName(), proximity.nearCount, proximity.farCount,
                  motor.active ? "RUNNING" : "IDLE", static_cast<unsigned long>(cameraStartRequests),
                  static_cast<unsigned long>(staleSamples), static_cast<unsigned long>(logDrops));
    logLine("RADIO mode=%s phase=%s period_ms=%lu round=%lu windows=%lu received=%lu missed=%lu duplicates=%lu ignored=%lu event_drops=%lu\n",
            query.enabled ? "QUERY" : "PASSIVE", radioName(), static_cast<unsigned long>(query.periodMs),
            static_cast<unsigned long>(query.number), static_cast<unsigned long>(query.windows),
            static_cast<unsigned long>(query.successes), static_cast<unsigned long>(query.misses),
            static_cast<unsigned long>(query.duplicateReplies), static_cast<unsigned long>(ignoredSamples),
            static_cast<unsigned long>(radioEventDrops.load()));
  }
  delay(1);
}
