// ECE 445 Fall 2026 — Smart Pet Feeder Breadboard Demo
// Hardware: ESP32-S3 development board + A4988 carrier + optional HX711 breakout.
// NOTE: THIS IS A BENCH PROTOTYPE, NOT FIRMWARE FOR THE FINAL BARE-A4988 PCB.
// The PCB schematic drives EN through an inverting transistor. This breadboard
// controls the A4988 carrier's ACTIVE-LOW EN pin DIRECTLY.
//
// Physical SAFETY:
//  1. A4988 RESET and SLEEP share GPIO6 with an external 10k pulldown.
//  2. A4988 EN has an external 10k pullup to 3.3V; GPIO8 LOW = enabled.
//  3. VMOT from a current-limited 12V bench supply; >=47uF electrolytic near VMOT/GND.
//  4. Set A4988 current limit according to YOUR carrier sense resistors (do not guess).
//  5. NEVER plug/unplug motor windings while powered.
//  6. An emergency shutdown is bench supply OFF; serial '!' is an additional soft abort.
//
// Install 'HX711' library by Bogdan Necula (bogde) if USE_HX711=1.

#include <Arduino.h>
#include <cmath>
#define USE_HX711 1  // Change to 0 if the HX711 is not physically present.
#if USE_HX711
#include <HX711.h>
#endif

static const uint8_t PIN_STEP = 4;
static const uint8_t PIN_DIR = 5;
static const uint8_t PIN_WAKE = 6;  // Connected to both carrier RST and SLP.
static const uint8_t PIN_EN_N = 8;  // Direct carrier EN, ACTIVE LOW (different from final PCB signal).
static const uint8_t PIN_HX_DOUT = 13;  // Bench HX711 only; not final SPI ADC.
static const uint8_t PIN_HX_SCK = 12;

static const int STEP_HALF_PERIOD_US = 1200;  // 2400 us/step; HIGH and LOW both >=5us.
static const int MAX_MANUAL_STEPS = 400;
static const int FEED_BURST_STEPS = 30;
static const int MAX_FEED_STEPS = 1200;
static const unsigned long MAX_FEED_MS = 15000;
static const float FEED_TOLERANCE_G = 1.0f;
static const bool FEEDER_MECHANICS_CONNECTED = false;  // Change only after a real auger feeds a bowl on the scale.

#if USE_HX711
HX711 scale;
static bool calibrated = false;
#endif
static bool stopRequested = false;

void disableMotor(bool sleepDriver = true) {
  digitalWrite(PIN_EN_N, HIGH); // Disabled BEFORE sleeping, not floating.
  if (sleepDriver) digitalWrite(PIN_WAKE, LOW);
}

bool checkStopByte() {
  while (Serial.available()) {
    char c = static_cast<char>(Serial.peek());
    if (c == '!') {
      Serial.read();
      stopRequested = true;
      return true;
    }
    // Only consume characters during motion; other typed commands are ignored
    // until motion completes. Type one command at a time.
    Serial.read();
  }
  return stopRequested;
}

void enableMotor() {
  digitalWrite(PIN_WAKE, HIGH);
  delay(2);                 // Minimum 2ms after wake in our schematic plan.
  digitalWrite(PIN_EN_N, LOW);
  delayMicroseconds(10);
}

bool pulseSteps(int n, bool forward, bool keepAwake = false) {
  digitalWrite(PIN_DIR, forward ? HIGH : LOW);
  delayMicroseconds(10);  // DIR setup.
  enableMotor();
  for (int i = 0; i < n; i++) {
    if (checkStopByte()) {
      disableMotor();
      return false;
    }
    digitalWrite(PIN_STEP, HIGH);
    delayMicroseconds(STEP_HALF_PERIOD_US);
    digitalWrite(PIN_STEP, LOW);
    delayMicroseconds(STEP_HALF_PERIOD_US);
  }
  disableMotor(!keepAwake); // During feeding, keep the translator awake between bursts.
  return true;
}

#if USE_HX711
bool massReady() {
  if (!scale.wait_ready_timeout(1000, 1)) {
    Serial.println("ERROR: HX711 not ready; check wiring/power.");
    return false;
  }
  return true;
}

bool readMass(float &grams) {
  if (!calibrated) {
    Serial.println("ERROR: scale not calibrated. Use z then c <known_g>.");
    return false;
  }
  if (!massReady()) return false;
  grams = scale.get_units(3);
  if (!std::isfinite(grams)) {
    Serial.println("ERROR: invalid scale measurement.");
    return false;
  }
  return true;
}

void calibrateScale(float knownMassG) {
  if (knownMassG <= 0.0f || knownMassG > 2000.0f) {
    Serial.println("ERROR: reference mass must be >0 and <=2000 g.");
    return;
  }
  if (!massReady()) return;
  scale.set_scale(); // Gives raw count change from the last tare.
  double raw = scale.get_value(10);
  if (fabs(raw) < 100.0) {
    Serial.println("ERROR: raw delta too small; check scale load/wiring.");
    return;
  }
  float factor = static_cast<float>(raw / knownMassG);
  scale.set_scale(factor);
  calibrated = true;
  Serial.print("CALIBRATED factor(count/g)=");
  Serial.println(factor, 4);
  Serial.println("Remove weight and type w; then replace it and type w.");
}

void dispenseToIncrement(float targetG) {
  if (!FEEDER_MECHANICS_CONNECTED) {
    Serial.println("REFUSED: feed mode is disabled. Physically connect auger/chute/bowl, then set FEEDER_MECHANICS_CONNECTED=true.");
    return;
  }
  if (targetG < 1.0f || targetG > 20.0f) {
    Serial.println("REFUSED: demo increment must be 1..20 g.");
    return;
  }
  float baseline = 0, now = 0;
  if (!readMass(baseline)) return;
  stopRequested = false;
  int steps = 0;
  unsigned long start = millis();
  bool success = false;
  Serial.print("FEED_START baseline_g="); Serial.print(baseline, 2);
  Serial.print(" increment_g="); Serial.println(targetG, 2);
  while (steps < MAX_FEED_STEPS && millis() - start < MAX_FEED_MS) {
    if (!pulseSteps(FEED_BURST_STEPS, true, true)) break;
    steps += FEED_BURST_STEPS;
    delay(350); // Allow food/scale to settle with driver OUTPUTS DISABLED.
    if (!readMass(now)) break;
    float delta = now - baseline;
    Serial.print("FEED_PROGRESS steps="); Serial.print(steps);
    Serial.print(" delta_g="); Serial.println(delta, 2);
    if (delta >= targetG - FEED_TOLERANCE_G) { success = true; break; }
    if (steps >= 300 && delta < 0.2f) {
      Serial.println("ABORT: no measurable delivered food; check mechanical feed.");
      break;
    }
    if (checkStopByte()) break;
  }
  disableMotor(true);
  Serial.print(success ? "FEED_DONE" : "FEED_STOPPED");
  Serial.print(" steps="); Serial.print(steps);
  Serial.print(" measured_increment_g="); Serial.println(now - baseline, 2);
}
#endif

void printHelp() {
  Serial.println("=== ECE445 SMART PET FEEDER: BENCH DEMO ===");
  Serial.println("m 100 = forward 100 full steps; r 100 = reverse 100 steps (MAX 400)");
  Serial.println("! = soft stop DURING motion (physical bench supply OFF is emergency stop)");
#if USE_HX711
  Serial.println("z = tare empty bowl; c 100 = calibrate with a 100g known mass in place");
  Serial.println("w = read grams; f 10 = target +10g (only if auger connected and FEEDER_MECHANICS_CONNECTED=true)");
#else
  Serial.println("HX711 is disabled at compile time. Set USE_HX711=1 if physically connected.");
#endif
  Serial.println("h = show help");
}

void setup() {
  // Write safe output latches before changing pin direction.
  digitalWrite(PIN_EN_N, HIGH);
  digitalWrite(PIN_WAKE, LOW);
  digitalWrite(PIN_STEP, LOW);
  digitalWrite(PIN_DIR, LOW);
  pinMode(PIN_EN_N, OUTPUT);
  pinMode(PIN_WAKE, OUTPUT);
  pinMode(PIN_STEP, OUTPUT);
  pinMode(PIN_DIR, OUTPUT);
  disableMotor();
  Serial.begin(115200);
  Serial.setTimeout(100);
  delay(700);
#if USE_HX711
  scale.begin(PIN_HX_DOUT, PIN_HX_SCK);
  Serial.println("HX711 connected in code. Do not assume it is detected until z/w test.");
#endif
  printHelp();
}

void loop() {
  if (!Serial.available()) return;
  String command = Serial.readStringUntil('\n');
  command.trim();
  if (command.length() == 0) return;
  char op = static_cast<char>(tolower(command.charAt(0)));
  String arg = command.substring(1);
  arg.trim();
  if (op == 'h') { printHelp(); return; }
  if (op == '!') {
    stopRequested = true;
    disableMotor();
    Serial.println("SOFT STOP; outputs disabled");
    return;
  }
  if (op == 'm' || op == 'r') {
    int requested = arg.toInt();
    if (requested < 1 || requested > MAX_MANUAL_STEPS) {
      Serial.println("ERROR: choose a positive step count up to 400.");
      return;
    }
    stopRequested = false;
    Serial.print("MOTOR_START direction="); Serial.print(op == 'm' ? "forward" : "reverse");
    Serial.print(" steps="); Serial.println(requested);
    bool ok = pulseSteps(requested, op == 'm');
    Serial.println(ok ? "MOTOR_DONE; outputs disabled" : "MOTOR_ABORTED; outputs disabled");
    return;
  }
#if USE_HX711
  if (op == 'z') {
    if (!massReady()) return;
    Serial.println("TARING... bowl must be empty / baseline set intentionally.");
    scale.tare(10);
    calibrated = false; // Recalibrate after tare, so demo data is always grounded.
    Serial.println("TARE_DONE; put reference mass on the scale, then c <mass_g>.");
    return;
  }
  if (op == 'c') { calibrateScale(arg.toFloat()); return; }
  if (op == 'w') {
    float grams;
    if (readMass(grams)) { Serial.print("WEIGHT_g="); Serial.println(grams, 2); }
    return;
  }
  if (op == 'f') { dispenseToIncrement(arg.toFloat()); return; }
#endif
  Serial.println("Unknown command. Type h.");
}
