# Task 02 - Timers and non-blocking code

A non-blocking rewrite of a `delay()`-based Arduino loop. Nothing blocks, and the timing stays accurate.

**Board:** Arduino Uno or Nano (ATmega328P, 16 MHz).

| File | What it is |
|---|---|
| [`non_blocking_timers/non_blocking_timers.ino`](non_blocking_timers/non_blocking_timers.ino) | The non-blocking version (the deliverable) |
| [`before_blocking/before_blocking.ino`](before_blocking/before_blocking.ino) | The old blocking loop, kept for comparison |

## How to run

1. Open `non_blocking_timers/non_blocking_timers.ino` in the Arduino IDE.
2. Choose **Tools > Board > Arduino Uno** and the right port, then click **Upload**.
3. Open **Tools > Serial Monitor** and set it to **115200 baud**.

No wiring is needed. The on-board LED (pin 13) blinks, and `A0` reads whatever is connected (a potentiometer, or nothing).

**What you should see:** the LED toggles every 500 ms, and the Serial Monitor prints one line per second:

```
t=1000ms samples=100 avg=512 overruns=0
t=2000ms samples=100 avg=511 overruns=0
```

`samples=100` and `overruns=0` on every line means the timing is accurate.

## What it does

Two jobs run at two different rates. There is no `delay()` in the code.

| Job | Rate | Paced by |
|---|---|---|
| Sample `A0` | 100 Hz (every 10 ms) | **Timer1 hardware interrupt** |
| Toggle the LED | every 500 ms | `millis()` |
| Print a status line | every 1000 ms | `millis()` |

## Why this is better

**`delay()` makes the CPU wait, so everything else is deaf.** In the old loop the processor sat idle for 500 ms twice per pass. The sensor was read once per second at best, a button press during a delay would be missed, and the LED speed and the sensor speed were tied together.

**The old timing drifted.** Each pass took 1000 ms *plus* the time for `analogRead` and `Serial.println`, so every pass started a little later than the last.

**A hardware timer keeps the 100 Hz rate honest.** Timer1 runs in CTC mode with a prescaler of 64: 16 MHz / 64 = 250 kHz, and counting to 2500 gives exactly 10 ms. The interrupt fires on schedule even if `loop()` is busy. The ISR only sets a flag (and counts an overrun if the previous flag was never served). The actual work, the `analogRead`, happens in `loop()`.

**`millis()` scheduling does not drift.** The helper advances each deadline with `next += period`, not `now + period`. If one pass runs a few milliseconds late, the next deadline stays on the original grid, so the error never accumulates.

**Edge cases handled on purpose:**

- `millis()` wraps after about 49.7 days. Deadlines are compared with `(int32_t)(now - next)`, which stays correct across the wrap.
- If `loop()` stalls for more than a full period, the schedule resyncs instead of firing a burst of catch-up toggles.
- If the sampler cannot keep up, `overruns` goes up, so the problem shows in the output instead of hiding.
- A 16-bit variable shared with the ISR is read with interrupts briefly disabled, because the AVR is 8-bit and the read could be torn.
- If the Serial buffer is full, the status line is dropped (`availableForWrite()` check) rather than blocking in `Serial.print`.

## Trade-offs

- `analogRead()` blocks for about 112 microseconds. That is bounded and tiny next to the 10 ms tick, so it is accepted.
- Using Timer1 means PWM on pins 9 and 10 and the `Servo` library are unavailable on an Uno. Timer0 is left alone because `millis()` depends on it.
- The pattern (flag set in a short ISR, work done in `loop()`, deadlines on a fixed grid) carries over to other boards. Only `startSampleTimer()` and the `ISR(...)` line are AVR-specific.
