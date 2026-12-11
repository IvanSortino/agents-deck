# waveshare-p4-knob-amoled-175: the deck on a round 1.75″ AMOLED with a knob

Firmware for the [Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75](https://www.waveshare.com/wiki/ESP32-P4-Knob-Touch-AMOLED-1.75):
the agents on a spring, one turn of seven round the selected one, the same as the round
[2.1″](../waveshare-touch-lcd-21/README.md). Turn the knob and the ring turns with it, one agent per
click. It plugs into the Mac over USB and talks to the deck through
[Deck Link](../../../docs/link/protocol.md).

![home](../../../docs/images/devices/knob175-home.png)

## Parts

- Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75: a round 466×466 AMOLED (CO5300, MIPI-DSI), CST9217
  touch, a knob with a haptic motor, ESP32-P4 with 32 MB PSRAM and 32 MB flash, and an ESP32-C6 for
  Wi-Fi and Bluetooth (not used yet).
- A USB-C data cable to the Mac, in the board's USB-serial port (a CH343P). If the Mac sees no port,
  turn the plug over: only one way round reaches the serial chip.

## What it does

- **Home, the spring.** As on the 2.1″: the selected agent large at 12 o'clock, the next six round
  the ring, its name, phrase, state and context bar in the middle; waiting agents in an orange ring,
  finished ones you haven't seen in a dashed one; dots at 6 o'clock past seven agents.
- **The knob.** One click clockwise brings the next agent to the top, anticlockwise the one before,
  with a short tick from the motor. Spin it fast and the ring keeps up to one turn ahead, then
  stops soon after you do. It only turns the ring on home: on a card or a prompt it does nothing.
  A click also wakes a dimmed screen.
- **Touch.** As on the 2.1″: tap an agent for its card, drag round the rim or swipe to turn, tap an
  answer on a prompt. BOOT goes back home.
- **Dims** after 2 minutes with nothing going on.

## The screen

panel-core draws a 480×480 frame, like every round board; this panel shows its middle 466×466 (7 px
off each side), and the round glass only the part within 232 px of the centre. So this board has its
own spring geometry, `springKnob175()` in `panel-core/src/spring.h`: the 2.1″'s, with the ring, the
dots, the rim arrow and the notch pulled in. `panel-core/tests/test_spring.cpp` (`testFitsGlass`)
checks that nothing is drawn past 232 px for any fleet up to 20, waiting or not, with pets and hats.

## Scope

`act`: it answers prompts and focuses agents. A board on a registered USB port gets it at once.

## Pins

| what | GPIO |
|---|---|
| knob, clockwise / anticlockwise (to ground, one pulse per click) | 20 / 21 |
| haptic motor (DRV8837) IN1 / IN2 | 22 / 23 |
| touch I²C SDA / SCL, INT, RST (CST9217 at 0x5A) | 7 / 8, 26, 27 |
| display reset | 29 |
| BOOT (low when pressed): home | 35 |

The DSI PHY takes its power from the P4's LDO channel 3 at 2.5 V.

## Build and flash

The P4 needs arduino-esp32 3.x, so this board has only the `idf5` build (pioarduino, in a PlatformIO
home of its own like the other boards' `idf5` projects):

```sh
pio run -d firmware/devices/waveshare-p4-knob-amoled-175/idf5 -e idf5 -t upload
pio run -d firmware/devices/waveshare-p4-knob-amoled-175/idf5 -e idf5-debug -t upload   # a line per touch, knob click and 5 s status
```

Then `agentctl link add <port>` (`agentctl link ports` lists it as a CH340/CH9102 serial port).

Settings (`build_flags`): `KNOB_TICK_MS` (how long the motor ticks, 15 ms) and `KNOB_TICK_GAP_MS`
(at most one tick this often, 40 ms).

## Not yet

- USB only. Wi-Fi and Bluetooth go through the board's ESP32-C6 and are a follow-up.
- Not in the release builds or the web flasher yet: build it yourself as above.
- The PWR button, audio, the IMU and the SD card are not used.

## Credits

`src/co5300/` is Waveshare's CO5300 MIPI-DSI driver from the board's repository (Apache-2.0); see
`src/co5300/NOTICE`.
