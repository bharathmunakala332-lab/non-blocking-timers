/*
  non_blocking_timers.ino
  Task 02 - Timers and non-blocking code

  Board : Arduino Uno / Nano (ATmega328P, 16 MHz)
  Wiring: nothing required. LED is the on-board LED (pin 13).
          A0 reads whatever is on it (pot, LDR divider, or floating).

  Two things run at two different rates, and there is no delay() anywhere:

    1. SAMPLE  - read A0 at exactly 100 Hz (every 10 ms).
                 Paced by a Timer1 hardware interrupt, so the rate does not
                 depend on how long the rest of loop() takes.
    2. BLINK   - toggle the LED every 500 ms (1 Hz blink).
                 Paced by millis(), because 1 ms resolution is plenty here.

  A third, slow job prints one status line per second so you can SEE the
  timing is accurate: "samples" should read 100 every line, "overruns" 0.

  Rules the code follows:
    - The ISR only sets a flag. All real work happens in loop().
    - Anything shared with the ISR is volatile, and multi-byte values are
      read with interrupts briefly disabled (the AVR is 8-bit).
    - Schedules advance by a fixed period (next += period), never
      "now + period", so small delays in loop() do not accumulate as drift.
    - Time is compared with unsigned/signed subtraction, so it keeps working
      when millis() rolls over after ~49.7 days.
*/

#include <Arduino.h>

// ----------------------------- Settings ------------------------------------
const uint8_t  LED_PIN          = LED_BUILTIN;
const uint8_t  SENSOR_PIN       = A0;

const uint32_t BLINK_PERIOD_MS  = 500;    // LED toggles every 500 ms
const uint32_t REPORT_PERIOD_MS = 1000;   // status line once per second

// Timer1: 16 MHz / 64 prescaler = 250 kHz. 2500 counts = 10 ms = 100 Hz.
// In CTC mode the counter runs 0..OCR1A, so OCR1A = 2500 - 1.
const uint16_t TIMER1_TOP       = 2500 - 1;

// ------------------- Shared between the ISR and loop() --------------------
volatile bool     samplePending  = false;  // set by ISR, cleared by loop()
volatile uint16_t sampleOverruns = 0;      // ticks that arrived before the last was served

ISR(TIMER1_COMPA_vect) {
  if (samplePending) sampleOverruns++;     // loop() was too slow: tell us, don't hide it
  samplePending = true;
}

// ----------------- Tiny drift-free "run every N ms" helper -----------------
struct Every {
  uint32_t period;
  uint32_t next;

  bool due(uint32_t now) {
    if ((int32_t)(now - next) < 0) return false;      // not yet (rollover-safe)
    next += period;                                    // fixed grid: no drift
    if ((int32_t)(now - next) >= 0) next = now + period;  // stalled > 1 period: resync, don't burst
    return true;
  }
};

Every blinkTask  = { BLINK_PERIOD_MS,  0 };
Every reportTask = { REPORT_PERIOD_MS, 0 };

// ------------------------------ State (loop only) --------------------------
bool     ledOn       = false;
uint32_t sampleSum   = 0;
uint16_t sampleCount = 0;

// ---------------------------------------------------------------------------
void startSampleTimer() {
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1  = 0;
  OCR1A  = TIMER1_TOP;
  TCCR1B |= (1 << WGM12);                 // CTC mode (TOP = OCR1A)
  TCCR1B |= (1 << CS11) | (1 << CS10);    // prescaler 64
  TIMSK1 |= (1 << OCIE1A);                // enable compare-match A interrupt
  interrupts();
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);

  uint32_t now = millis();
  blinkTask.next  = now + BLINK_PERIOD_MS;
  reportTask.next = now + REPORT_PERIOD_MS;

  startSampleTimer();
}

void loop() {
  uint32_t now = millis();

  // Task 1 - 100 Hz sampling, triggered by the Timer1 interrupt.
  if (samplePending) {
    samplePending = false;                // 1-byte write: atomic on AVR
    sampleSum += analogRead(SENSOR_PIN);  // ~112 us conversion, bounded and tiny
    sampleCount++;
  }

  // Task 2 - blink: toggle the LED every 500 ms (1 Hz blink).
  if (blinkTask.due(now)) {
    ledOn = !ledOn;
    digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  }

  // Task 3 - once a second, print how well we are doing.
  if (reportTask.due(now)) {
    noInterrupts();
    uint16_t overruns = sampleOverruns;   // 16-bit read must not be torn by the ISR
    interrupts();

    uint16_t avg = sampleCount ? (uint16_t)(sampleSum / sampleCount) : 0;

    char line[56];
    int n = snprintf(line, sizeof line, "t=%lums samples=%u avg=%u overruns=%u\n",
                     (unsigned long)now, (unsigned)sampleCount, (unsigned)avg, (unsigned)overruns);

    // Serial.print() blocks when the 64-byte TX buffer is full. Drop the line
    // instead of waiting, so printing can never stall the sampler or the LED.
    if (n > 0 && Serial.availableForWrite() >= n) {
      Serial.write(line, (size_t)n);
    }

    sampleSum   = 0;
    sampleCount = 0;
  }
}
