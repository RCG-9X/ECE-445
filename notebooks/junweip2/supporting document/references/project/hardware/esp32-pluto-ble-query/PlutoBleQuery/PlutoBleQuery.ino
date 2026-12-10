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

#if !defined(CONFIG_NIMBLE_ENABLED)
#error "Use ESP32-S3 Arduino core 3.3.12 with its bundled NimBLE stack."
#endif

// ESP32-S3 bench firmware: FEEDQ query/passive BLE + direct A4988 control.
// Not the received PCB's inverted/discrete motor interface. No camera GPIO yet.
// Pluto's over-the-air address is displayed in this conventional order.
constexpr char FIRMWARE_VERSION[] = "2026-11-10-query-near3-v3";
constexpr char TARGET_ADDRESS[] = "ca:17:9e:8d:57:f0";
constexpr char TARGET_NAME[] = "PET01";
constexpr uint8_t RANDOM_ADDRESS_TYPE = 1;
constexpr uint8_t TARGET_ADDRESS_BYTES[] = {0xCA, 0x17, 0x9E, 0x8D, 0x57, 0xF0};
constexpr uint8_t STEP_PIN = 4, DIR_PIN = 5, ENABLE_N_PIN = 8;
constexpr uint32_t DEMO_STEPS = 200, PULSE_HIGH_US = 5;
uint16_t stepsPerSecond = 100;
PetControl::MotorRun motor;
PetControl::ProximityFilter proximity;
PetControl::QueryCycle query;
char commandLine[24];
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

// Logging is best effort so an absent/stalled USB host cannot stop motor timing
// or queue draining. The state machine runs even when nothing can be printed.
void logLine(const char* format, ...) {
  if (!Serial) return;
  char line[512];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  if (length <= 0 || length >= static_cast<int>(sizeof(line)) || Serial.availableForWrite() < length) {
    ++logDrops;
    return;
  }
  Serial.write(reinterpret_cast<const uint8_t*>(line), static_cast<size_t>(length));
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
        if (!modeChangePending) requestScanStart(now);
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

void serviceMotor() {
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

void processCommand(const char* line) {
  while (*line == ' ' || *line == '\t') ++line;
  if (*line == '\0') return;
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
    logLine("ERROR: q [2/5/10], p, f [seconds], r [seconds], 1/2/3, s, t. Select New Line.\n");
  }
}

void serviceCommands() {
  // Bound serial work so a continuous input stream cannot starve the motor/BLE.
  for (uint16_t bytes = 0; bytes < 64 && Serial.available() > 0; ++bytes) {
    const char c = static_cast<char>(Serial.read());
    if (c == 's' || c == 'S') {
      stopMotor();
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
        logLine("CAMERA_START_REQUEST pet=PET01 count=%lu action=LOG_ONLY\n",
                static_cast<unsigned long>(cameraStartRequests));
      }
    }
    serviceMotor();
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
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
#endif
  Serial.begin(115200);
  const uint32_t waitStarted = millis();
  while (!Serial && static_cast<uint32_t>(millis() - waitStarted) < 2000) delay(5);
  samples = xQueueCreate(64, sizeof(RxSample));
  radioEvents = xQueueCreate(16, sizeof(RadioEvent));
  radioRequests = xQueueCreate(8, sizeof(RadioOp));
  if (samples == nullptr || radioEvents == nullptr || radioRequests == nullptr) {
    while (true) { Serial.println("ERROR: cannot allocate RX queue"); delay(1000); }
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
  logLine("BLE local_addr=%s type=PUBLIC; default QUERY every 2 s; q/q 2/q 5/q 10=query, p=legacy passive.\n",
          BLEDevice::getAddress().toString().c_str());
  logLine("QUERY: 3 consecutive > -68 dBm => NEAR and radio HOLD; passive: NEAR=5; FAR=5 < -75 dBm. Camera LOG ONLY.\n");
  logLine("f/r=200 steps; f 5/r 3=1..15 s; 1/2/3=50/100/200 steps/s; s=release; t=timeout. New Line.\n");
  radioPhaseSinceMs = millis();
  if (xTaskCreatePinnedToCore(radioWorker, "pet-ble-radio", 4096, nullptr, 1, nullptr, 0) != pdPASS) {
    radioFault("worker allocation", -1);
  } else if (!enqueueRadio(RadioOp::Configure)) radioFault("configure queue", -1);
}

void loop() {
  static uint32_t lastStatusMs = 0;
  serviceCommands();
  serviceMotor();
  serviceSamples();
  serviceRadio();
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastStatusMs) >= 2000) {
    lastStatusMs = now;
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
  serviceMotor();
  delay(1);
}
