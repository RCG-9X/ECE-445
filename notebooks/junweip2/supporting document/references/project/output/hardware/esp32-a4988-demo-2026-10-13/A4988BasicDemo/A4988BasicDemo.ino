#include <Arduino.h>

// Direct ESP32-S3 -> A4988 StepStick wiring, NOT the final PCB's inverter.
// RESET and SLEEP are tied HIGH; MS1/MS2/MS3 are tied LOW (full step).
constexpr uint8_t STEP_PIN = 4;
constexpr uint8_t DIR_PIN = 5;
constexpr uint8_t ENABLE_N_PIN = 8;  // LOW = drive; HIGH = release
constexpr uint32_t DEMO_STEPS = 200; // One revolution only for a 1.8-deg motor
constexpr uint32_t MAX_RUN_MS = 15000;
constexpr uint32_t PULSE_HIGH_US = 5;
uint16_t stepsPerSecond = 100;
char commandLine[24];
uint8_t commandLength = 0;
bool commandOverflow = false;

void stopMotor() {
  digitalWrite(ENABLE_N_PIN, HIGH);
  digitalWrite(STEP_PIN, LOW);
}

// Blocking, low-speed bring-up only. While moving, only 's' is accepted.
// durationMs=0 selects step-count mode; otherwise stop by elapsed time.
// Return value counts commanded STEP edges, not measured shaft motion.
uint32_t runMotor(bool direction, uint32_t steps, uint16_t frequency,
                  uint32_t durationMs) {
  if (frequency < 50 || frequency > 200 ||
      durationMs > MAX_RUN_MS || (durationMs == 0 && steps == 0)) {
    stopMotor();
    return 0;
  }
  const uint32_t periodUs = 1000000UL / frequency;
  uint32_t sent = 0;
  const char* reason = "DONE";
  const bool timed = durationMs != 0;
  const uint32_t limitMs = timed ? durationMs : MAX_RUN_MS;

  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, direction ? HIGH : LOW);
  delayMicroseconds(5);             // DIR setup before STEP
  pinMode(ENABLE_N_PIN, OUTPUT);     // Boot idle uses external pull-up
  digitalWrite(ENABLE_N_PIN, LOW);
  delay(2);                        // Allow drive current to establish
  const uint32_t startedMs = millis();

  while (timed || sent < steps) {
    bool stopRequested = false;
    while (Serial.available() > 0) {
      const char c = static_cast<char>(Serial.read());
      if (c == 's' || c == 'S') stopRequested = true;
    }
    if (stopRequested) { reason = "STOP"; break; }
    if (static_cast<uint32_t>(millis() - startedMs) >= limitMs) {
      reason = timed ? "DONE" : "TIMEOUT";
      break;
    }

    digitalWrite(STEP_PIN, HIGH);
    delayMicroseconds(PULSE_HIGH_US);
    digitalWrite(STEP_PIN, LOW);
    ++sent;
    // Shorten the last low interval instead of waiting a full step period.
    const uint32_t elapsedMs = static_cast<uint32_t>(millis() - startedMs);
    if (elapsedMs < limitMs) {
      const uint32_t remainingUs = (limitMs - elapsedMs) * 1000UL;
      const uint32_t lowUs = periodUs - PULSE_HIGH_US;
      delayMicroseconds(lowUs < remainingUs ? lowUs : remainingUs);
    }
    if ((sent % 16) == 0 &&
        static_cast<uint32_t>(millis() - startedMs) < limitMs) delay(1);
  }

  stopMotor();
  Serial.print(reason);
  Serial.print(" commanded_steps=");
  Serial.print(sent);
  Serial.print(" elapsed_ms=");
  Serial.println(static_cast<uint32_t>(millis() - startedMs));
  return sent;
}

uint32_t moveSteps(bool direction, uint32_t steps, uint16_t frequency) {
  return runMotor(direction, steps, frequency, 0);
}

uint32_t moveTimed(bool direction, uint32_t durationMs, uint16_t frequency) {
  if (durationMs == 0) { stopMotor(); return 0; }
  return runMotor(direction, 0, frequency, durationMs);
}

// Whole seconds, 1..15. Reject malformed or oversized input before driving.
bool parseSeconds(const char* value, uint32_t& seconds) {
  seconds = 0;
  if (*value < '0' || *value > '9') return false;
  while (*value >= '0' && *value <= '9') {
    seconds = seconds * 10 + static_cast<uint32_t>(*value - '0');
    if (seconds > MAX_RUN_MS / 1000) return false;
    ++value;
  }
  while (*value == ' ' || *value == '\t') ++value;
  return *value == '\0' && seconds > 0;
}

void processCommand(const char* line) {
  while (*line == ' ' || *line == '\t') ++line;
  if (*line == '\0') return;
  const char command = *line++;
  while (*line == ' ' || *line == '\t') ++line;

  if (command == 'f' || command == 'r') {
    if (*line == '\0') moveSteps(command == 'f', DEMO_STEPS, stepsPerSecond);
    else {
      uint32_t seconds = 0;
      if (parseSeconds(line, seconds))
        moveTimed(command == 'f', seconds * 1000UL, stepsPerSecond);
      else Serial.println("ERROR: use f 5 or r 3; seconds must be 1..15.");
    }
  } else if (command == 't' && *line == '\0') {
    moveSteps(true, 100000UL, stepsPerSecond);
  } else if (command >= '1' && command <= '3' && *line == '\0') {
    stepsPerSecond = (command == '1') ? 50 : ((command == '2') ? 100 : 200);
    Serial.print("Requested steps/s=");
    Serial.println(stepsPerSecond);
  } else Serial.println("ERROR: commands are f [seconds], r [seconds], 1/2/3, s, t.");
}

void setup() {
  // Fit a physical 10-kohm pull-up from ENABLE to the module's 3.3-V VDD.
  // Keeping this pin as an input avoids enabling outputs at boot.
  pinMode(ENABLE_N_PIN, INPUT_PULLUP);
  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, LOW);
  Serial.begin(115200);
  delay(1000);
  Serial.println("A4988 ready: f/r=200 steps; f 5/r 3=timed motion (1..15 seconds).");
  Serial.println("1/2/3=50/100/200 steps/s; s=release; t=timeout test.");
  Serial.println("Select New Line and press Enter to send. No automatic motion.");
}

void loop() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == 's' || c == 'S') {
      stopMotor();
      commandLength = 0;
      commandOverflow = false;
      Serial.println("RELEASED");
    } else if (c == '\n' || c == '\r') {
      commandLine[commandLength] = '\0';
      const bool overflow = commandOverflow;
      commandLength = 0;
      commandOverflow = false;
      if (overflow) Serial.println("ERROR: command too long.");
      else processCommand(commandLine);
    } else if (!commandOverflow) {
      if (commandLength < sizeof(commandLine) - 1)
        commandLine[commandLength++] = c;
      else commandOverflow = true;
    }
  }
  delay(1);
}
