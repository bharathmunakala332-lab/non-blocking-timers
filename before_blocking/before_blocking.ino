/*
  before_blocking.ino
  The "before" version, kept only for comparison. Do not use.

  Everything is stuck behind delay():
    - The sensor is read once per ~1 s, because the loop spends the whole
      second sleeping. 100 Hz is impossible.
    - LED and sensor are tied together: change the blink speed and you change
      the sampling speed.
    - The real period is 1000 ms + analogRead + Serial time, so the schedule
      drifts later on every pass.
    - Anything else you add (a button, a second sensor) is deaf for up to 500 ms.
*/

const uint8_t LED_PIN    = LED_BUILTIN;
const uint8_t SENSOR_PIN = A0;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  delay(500);                      // CPU does nothing for 500 ms
  digitalWrite(LED_PIN, LOW);
  delay(500);                      // ...and again

  Serial.println(analogRead(SENSOR_PIN));   // one sample per second, at best
}
