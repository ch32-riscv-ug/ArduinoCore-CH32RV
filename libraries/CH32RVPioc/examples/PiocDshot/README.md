# PiocDshot

[日本語](README.ja.md)

DShot from the PIOC: `dshot.S` sends a motor's ESC (speed controller) its throttle on IO0 and, in bidirectional DShot,
reads the motor's speed that the ESC sends back on the same line about 30 us after each frame. The throttle comes from
Serial, and the speed goes there.

**Take the propeller off before you run it.** The motor turns as soon as a throttle is given.

## What you need and wiring

A chip with a PIOC (X035 / X033, V205, H41x), a brushless motor and its supply, and an ESC that knows DShot; for the
speed, one that knows bidirectional DShot (AM32, Bluejay and BLHeli_32 firmware do). The ESC's signal to IO0's pad (the
sketch's `IO0_PIN`: PA0 on CH32H417, PC7 on CH32X035, PC18 on CH32X033 (SWD's too), PB10 on CH32V205), a pull-up of 4.7
to 10 kOhm from it to 3.3 V for bidirectional DShot, GND shared.

The sketch's constants: `KBITS` (150, 300 or 600), `BIDIRECTIONAL` (false for an ESC with plain DShot only) and
`MOTOR_POLES` (the motor's magnets, 14 on many).

## Operation and expected result

Open Serial at 115200 baud with line endings on. The sketch sends throttle 0 all the time, which an ESC needs before it
arms. Type a number and Enter: 48 is the least that turns the motor, 2047 full power; 0, or any letter, stops it. It
also stops by itself 5 seconds after the last number. Every half second a line such as
`throttle 100  3214 rpm  (430 answers, 0 missed)` shows the speed; `no answer` means the ESC sends none back.

## API and flow

- `setWaits()` works the five waits out from `CH32RVPioc::clockHz()`. How many cycles each stands for is in the head
  comment of `dshot.S`.
- A frame is 11 bits of throttle, a telemetry request (0 here) and a checksum of 4. Bidirectional DShot sends it upside
  down (the line high between frames) with the checksum's bits inverted, which tells the ESC to answer.
- Command 1 sends a plain frame, 2 a bidirectional one and takes the answer. `waitDone()` gives 0, or 1 when no answer
  began within 100 us.
- The answer is 20 bits, a change of level for each 1. The program times each bit from the last change, so an ESC's
  clock several per cent off still reads right. `valueOf()` turns them into 12 bits and checks the checksum.
- The value is the time of one electrical turn; `rpmOf()` makes the motor's speed of it with `MOTOR_POLES`.
