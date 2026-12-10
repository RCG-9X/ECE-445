#include "Arduino.h"
#include <cassert>
#include <iostream>

uint64_t simulatedUs = 0;
int pinLevels[64] = {};
uint32_t risingEdges = 0;
uint64_t latestRiseUs = 0;
bool pulseWidthValid = true;
int enableOutputMode = 0;
MockSerial Serial;
#include "../A4988BasicDemo/A4988BasicDemo.ino"

int main() {
  setup();
  assert(pinLevels[8] == HIGH && enableOutputMode == INPUT_PULLUP);
  assert(risingEdges == 0);
  for (uint16_t frequency : {50, 100, 200}) {
    for (bool forward : {true, false}) {
      risingEdges = 0;
      const auto sent = moveSteps(forward, 200, frequency);
      assert(sent == 200 && risingEdges == 200);
      assert(pinLevels[5] == (forward ? HIGH : LOW));
      assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);
    }
  }
  risingEdges = 0;
  const uint64_t timeoutStartUs = simulatedUs;
  const auto timeoutSteps = moveSteps(true, 100000, 50);
  const uint64_t timeoutDurationUs = simulatedUs - timeoutStartUs;
  assert(timeoutSteps < 100000 && timeoutSteps == risingEdges);
  assert(timeoutDurationUs >= 15000000 && timeoutDurationUs <= 15050000);
  assert(Serial.output.find("TIMEOUT") != std::string::npos);
  assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);

  risingEdges = 0;
  Serial.stopPending = true;
  Serial.stopAtUs = simulatedUs + 500000;
  const auto stoppedSteps = moveSteps(true, 100000, 100);
  assert(stoppedSteps > 0 && stoppedSteps < 200 && stoppedSteps == risingEdges);
  assert(Serial.output.find("STOP") != std::string::npos);
  assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);
  assert(pulseWidthValid);

  risingEdges = 0;
  assert(moveSteps(true, 200, 0) == 0 && risingEdges == 0);
  assert(moveSteps(true, 200, 201) == 0 && risingEdges == 0);
  assert(moveSteps(true, 0, 100) == 0 && risingEdges == 0);

  // Timed motion uses elapsed time, including the per-16-step yield.
  // Check both directions, all speeds, the 15-second boundary, and tick phase.
  for (uint16_t frequency : {50, 100, 200}) {
    for (bool forward : {true, false}) {
      for (uint32_t durationMs : {1000U, 3000U, 5000U, 15000U}) {
        simulatedUs += 337;
        const uint64_t startUs = simulatedUs;
        risingEdges = 0;
        Serial.output.clear();
        const auto sent = moveTimed(forward, durationMs, frequency);
        const uint64_t elapsedUs = simulatedUs - startUs;
        assert(sent > 0 && sent == risingEdges);
        // Includes 2 ms of current-establishing delay before timing starts.
        assert(elapsedUs >= durationMs * 1000ULL + 1000);
        assert(elapsedUs <= durationMs * 1000ULL + 3000);
        assert(pinLevels[5] == (forward ? HIGH : LOW));
        assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);
        assert(Serial.output.find("DONE") != std::string::npos);
        assert(Serial.output.find("TIMEOUT") == std::string::npos);
      }
    }
  }
  simulatedUs = ((1ULL << 32) - 500ULL) * 1000ULL + 337;
  assert(moveTimed(true, 1000, 100) > 0);  // millis() rollover
  risingEdges = 0;
  assert(moveTimed(true, 0, 100) == 0);
  assert(moveTimed(true, 15001, 100) == 0);
  assert(moveTimed(true, 1000, 201) == 0);
  assert(risingEdges == 0 && pinLevels[8] == HIGH);

  Serial.output.clear();
  Serial.stopPending = true;
  Serial.stopAtUs = simulatedUs + 500000;
  const uint64_t stopStartUs = simulatedUs;
  assert(moveTimed(false, 5000, 50) > 0);
  assert(simulatedUs - stopStartUs <= 522000);
  assert(Serial.output.find("STOP") != std::string::npos);
  assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);

  // Serial framing: do not move on a partial line, reject bad durations and
  // overflow, accept CRLF once, and let 's' cancel partial input immediately.
  risingEdges = 0;
  Serial.input = "2\n";
  loop();
  assert(stepsPerSecond == 100 && risingEdges == 0);
  Serial.input = "f 1";
  loop();
  assert(risingEdges == 0);
  Serial.input = "\r\n";
  loop();
  assert(risingEdges > 0 && risingEdges < 200);
  assert(pinLevels[8] == HIGH && pinLevels[4] == LOW);
  risingEdges = 0;
  for (const char* bad : {"f 0\n", "f 16\n", "f -1\n", "r 1.5\n",
                          "f 1x\n", "f 999999999999999999999999999\n"}) {
    Serial.input = bad;
    loop();
    assert(risingEdges == 0 && pinLevels[8] == HIGH);
  }
  Serial.input = "f 5s\n";
  loop();
  assert(risingEdges == 0);
  Serial.input = "r\n";
  loop();
  assert(risingEdges == 200 && pinLevels[5] == LOW);
  risingEdges = 0;
  Serial.input = "r 1\n";
  Serial.stopPending = true;
  Serial.stopAtUs = simulatedUs + 200000;
  loop();
  assert(risingEdges > 0 && risingEdges < 50);
  assert(pinLevels[8] == HIGH && pinLevels[4] == LOW && pulseWidthValid);
  std::cout << "PASS: boot idle, forward/reverse at 50/100/200 steps/s, "
               "200 edges, >=5-us high pulses, software timeout, serial stop, "
               "disabled outputs, and invalid requests.\n";
  std::cout << "PASS: timed motion (1/3/5/15 seconds), both directions/all speeds, "
               "timer rollover, serial framing, invalid durations/overflow, "
               "partial-line cancellation, and timed-motion stop.\n";
  std::cout << "Simulated timeout duration: " << timeoutDurationUs << " us\n";
  std::cout << "Host simulation only; see timed-target-build.log for target build. "
               "Updated firmware upload and motor bench tests pending.\n";
}
