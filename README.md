# DJI Goggles 3 lap timer using ESP32 and PIR sensor

An ESP32 based lap timer for FPV racing that sends live race data to the DJI Goggles 3 by using this MOD
[tinkerglass-mod-overlap](https://github.com/juliensnz/tinkerglass-mod-overlap/tree/cf261129e213148d11e6f2a9051d7b3ea8338af7) over Wi-Fi, so the DJI Goggles 3 can show lap times without a phone.

A gate sensor on a GPIO pin detects each time the quad crosses the gate. The ESP32 runs the race (countdown, holeshot, laps, best lap, delta, personal best) and sends each change to the goggles as UDP datagrams in the OLP1 protocol. The goggles show it as an on-screen card.

## Features

- **Gate input**: one edge per crossing on any GPIO, from an IR break-beam, a laser and photodiode, an RSSI comparator, or another timer's lap pulse. Each crossing is timestamped in the interrupt handler and debounced with a configurable holdoff.
- **Race logic** ([src/race.c](src/race.c)):
  - Countdown, or an "armed" mode where the first crossing starts the clock.
  - Holeshot time.
  - Free races, or races with a fixed lap count.
  - Last lap, best lap, and delta.
  - Gap to the previous lap, the race's best, or your PB.
  - An "N laps in a row" goal.
  - Shortest-lap filter.
- **Saved across reboots** (NVS): personal bests and a pack counter (`#1`, `#2`, … one per race).
- **Goggle discovery**: the gate finds the goggles on its own. It sends `hello` to `192.168.4.1`, the gateway and the broadcast address, then uses whichever address answers. You can also set a fixed IP.
- **Two Wi-Fi modes**: join the goggles' hotspot (default), or run as an access point that the goggles join.
- **Optional card layout**: position, compact/standard size, which lines to show, and background opacity.
- **Demo mode**: a simulated pilot, so you can see the cards in the goggles without a sensor.

## Hardware

- An ESP32 board. The PlatformIO environment targets `esp32doit-devkit-v1`.
- A gate sensor wired to a GPIO (default **GPIO 19**, active high).
- Optional: a start/stop push button to ground (default **GPIO 18**, internal pull-up).
- Goggles running the overlap mod, with Wi-Fi on (the Network mod's hotspot is `tinkerglass` by default).

## Building and flashing

### PlatformIO (Arduino framework)

```sh
pio run -t upload
pio device monitor        # 115200 baud
```

With the Arduino core, [src/arduino.cpp](src/arduino.cpp) provides `setup()` and `loop()`. Keys typed on the serial port go to the console.

### ESP-IDF

The project also has ESP-IDF build files ([src/CMakeLists.txt](src/CMakeLists.txt) and [src/Kconfig.projbuild](src/Kconfig.projbuild)). Set it up with:

```sh
idf.py menuconfig         # "OverLap gate" menu
idf.py build flash monitor
```

## Configuration

All settings are `OVL_*` macros in [src/config.h](src/config.h):

- **PlatformIO / Arduino**: edit the defaults in `config.h`, or override them in `platformio.ini`:

  ```ini
  build_flags =
      -D OVL_WIFI_SSID=\"tinkerglass\"
      -D OVL_WIFI_PASSWORD=\"secret\"
      -D OVL_GATE_GPIO=13
      -D OVL_TARGET_LAPS=5
  ```

- **ESP-IDF**: set them under `idf.py menuconfig` → *OverLap gate*.

| Setting | Default | Meaning |
|---|---|---|
| `OVL_WIFI_SSID` | `"tinkerglass"` | Network to join, or (AP mode) to create |
| `OVL_WIFI_PASSWORD` | `"tinkerglass"` | Empty for an open network |
| `OVL_WIFI_AP` | `0` | `1`: be the access point; the goggles join it (Network → Mode → join) |
| `OVL_WIFI_CHANNEL` | `1` | AP channel |
| `OVL_GOGGLES_IP` | `""` | Empty: discover the goggles automatically |
| `OVL_GATE_GPIO` | `19` | Gate sensor pin; `-1` for no sensor |
| `OVL_GATE_ACTIVE_LOW` | `0` | `1` if the sensor pulls the line low on a crossing |
| `OVL_GATE_PULL` | `0` | Enable the internal pull-up/pull-down |
| `OVL_GATE_HOLDOFF_MS` | `300` | Ignore further edges for this long after a crossing |
| `OVL_BUTTON_GPIO` | `18` | Start/stop button pin; `-1` for none |
| `OVL_LAP_GPIO` | `26` | Output pin that changes level each time a newly completed lap is sent to the goggles; `-1` for none |
| `OVL_COUNTDOWN_S` | `3` | `0`: the first crossing starts the clock |
| `OVL_TARGET_LAPS` | `0` | `0`: a free race, stopped with the button |
| `OVL_SERIES_N` | `0` | "N laps in a row" goal; `0`/`1` means best lap |
| `OVL_MIN_LAP_MS` | `4000` | Crossings sooner than this after the last one are ignored |
| `OVL_COMPARE` | `1` | Gap against: `0` previous lap, `1` race best, `2` PB |
| `OVL_PACK_COUNTER` | `1` | Number the packs, kept across reboots |
| `OVL_SEND_LOOK` | `0` | `1`: send the layout below (else the goggles' own setting holds) |
| `OVL_LOOK_ANCHOR` | `"top_center"` | `top_left` … `bottom_right` |
| `OVL_LOOK_COMPACT` | `0` | `1`: one-line card |
| `OVL_LOOK_SHOW` | `"last,delta,pack,land"` | Lines shown on the card |
| `OVL_LOOK_OPACITY` | `82` | Card background opacity, % (40–100) |
| `OVL_DEMO` | `0` | `1`: fake pilot, no sensor needed |

## Usage

### Button

| Press | Race screen closed | Ready / result | Countdown / racing |
|---|---|---|---|
| Short | Open it | Start a race | Stop the race |
| Long (1.5 s) | Open it | Close it (the goggles hide the card) | Close it |

### Serial console (115200 baud)

| Key | Action |
|---|---|
| `s` | Start / stop (same as a short press) |
| `l` | Record a lap crossing by hand |
| `x` | Close / open the race screen (same as a long press) |
| `p` | Print status: phase, laps, best, PB, goggles address, link state |

The log shows Wi-Fi events, goggle discovery, link up/down, phase changes, the holeshot, every lap, and saved PBs.

## Protocol

The gate talks to the goggles over UDP port **47810** with plain-text OLP1 datagrams (at most 512 bytes):

| Direction | Message | When |
|---|---|---|
| gate → goggles | `OLP1 hello` | Every second until the goggles answer |
| goggles → gate | `OLP1 here` | Discovery reply (`mod`, `version`, protocol) |
| gate → goggles | `OLP1 state` | On every race change, plus a heartbeat each second |
| goggles → gate | `OLP1 ack` | Confirms a state and reports whether the card is on screen |
| gate → goggles | `OLP1 look` | The card layout, if `OVL_SEND_LOOK` is on |
| gate → goggles | `OLP1 bye` | The race screen closed (sent 3 times) |

If no ack arrives for 3.5 s, the link counts as down. After 10 s, the gate searches for the goggles again. Wi-Fi power save is turned off so laps reach the goggles right away.

## Source layout

| File | Purpose |
|---|---|
| [src/main.cpp](src/main.cpp) | App: Wi-Fi, NVS, button, console, main loop, demo |
| [src/arduino.cpp](src/arduino.cpp) | Arduino `setup()`/`loop()` entry |
| [src/app.h](src/app.h) | Entry points shared by the Arduino and ESP-IDF builds |
| [src/config.h](src/config.h) | All settings and their defaults |
| [src/race.c](src/race.c), [race.h](src/race.h) | Race state machine (pure C, can be tested on a PC) |
| [src/olp_tx.c](src/olp_tx.c), [olp_tx.h](src/olp_tx.h) | OLP1 message formatting and reply parsing (pure C) |
| [src/link.c](src/link.c), [link.h](src/link.h) | UDP socket, goggle discovery, ack tracking |
| [src/gate.c](src/gate.c), [gate.h](src/gate.h) | GPIO interrupt and crossing queue |
| [src/Kconfig.projbuild](src/Kconfig.projbuild) | ESP-IDF menuconfig options |

## License

AGPL-3.0-or-later (see the SPDX headers in the source files).
