# HACKERLINK HL-32 V1

Handheld sub-GHz tool built on an ESP32, a 128x64 SSD1306 OLED and a CC1101
transceiver. It records OOK waveforms from remote controls (garage doors,
e-bikes, bells, gates) as one continuous burst and replays them verbatim.

Firmware version: **2.7**

**Before building, install the three dependencies** - see
[Required libraries](#required-libraries): U8g2 (SSD1306 OLED),
SmartRC-CC1101-Driver-Lib (CC1101 radio) and ESP32 board support 3.3.12.

---

## Hardware

| Signal | ESP32 pin |
|---|---|
| OLED SCL | 16 |
| OLED SDA | 17 |
| CC1101 SCK | 14 |
| CC1101 MISO | 26 |
| CC1101 MOSI | 13 |
| CC1101 CSN | 25 |
| CC1101 GDO0 | 27 |
| Button UP | 23 |
| Button DOWN | 22 |
| Button BACK | 19 |
| Button OK | 18 |

Buttons are wired to GND and use the internal pull-up (active low).

## Project layout

```
HackerLink/
├── HackerLink.ino        entry point only: setup() / loop()
├── include/
│   ├── app.h             single include, pulls in everything below
│   ├── config.h          pins, constants, band table, label table, display
│   ├── types.h           RawFrame, CaptureEvent, Page, RadioMode
│   ├── state.h           mutable global state (C++17 inline variables)
│   ├── radio.h           band handling, chip init, packet TX/RX
│   ├── ook.h             edge capture, burst record, verbatim replay
│   ├── storage.h         NVS persistence, record add/delete
│   ├── ui.h              drawing, button scanning, page logic
│   ├── qr.h              QR code drawing for the About screen
│   └── util.h            serial helpers
└── src/
    ├── radio.cpp
    ├── ook.cpp
    ├── storage.cpp
    ├── ui.cpp
    ├── qr.cpp             baked QR bitmap + 128x64 layout
    └── util.cpp
```

`HackerLink.ino` contains nothing but `setup()` and `loop()`; the loop only
dispatches to the modules. The Arduino IDE compiles `src/` recursively, so the
folder can be opened as a normal sketch.

Global state lives in `include/state.h` as `inline` variables (C++17). They are
defined once in the header, emitted as weak symbols and merged by the linker,
so no `extern` declarations are needed anywhere.

## Recording model

A record is **one whole burst**, not a decoded packet:

* The ISR timestamps every edge on GDO0 into a 512-entry ring buffer.
* Everything between two silences longer than `BURST_GAP_US` (35 ms) is one burst.
* A burst is only accepted if it starts with a short pulse and contains at least
  one low of `SYNC_MIN_US` (3500 us) or longer; otherwise it is noise.
* Replay copies edge durations verbatim, starting at HIGH (carrier on).

This deliberately avoids guessing frame length or sync position: real waveforms
have AGC wobble when the carrier ramps up, and the silence after releasing the
button merges into the last low. A frame guessed one edge off still self-matches
but decodes to all zeros, so the receiver ignores it. Verbatim copy sidesteps the
whole problem.

## Features

* **Band presets** 315.00 / 433.42 / 433.92 / 868.35 MHz. Crossing a band does a
  full `Init()` because the front end and PA table are band specific.
* **Auto scan** enabled by default: hop bands while silent, lock the band for 4 s
  when an edge arrives, so a frame is never split across two bands.
* **Per-record band**: replay automatically switches to the band the record was
  captured on.
* **Labels** (`NONE/GARAGE/E-BIKE/BELL/GATE/CAR/HOME/OTHER`), long press BACK on
  the list page to change.
* **Delete**: long press OK on the list page, with a confirmation screen.
* **Replay settings**: repeat count (1-10) and gap (5-60 ms, step 5), persisted.
* **Diagnostics**: the sniffer page shows RSSI and the arm counter, plus a noise
  watchdog that restarts capture when a jammed band piles up edges without ever
  producing a burst.
* **System Info as a booklet**: four pages turned with UP / DOWN, same frame and
  page counter on each. *Hardware* (board, chip model, cores and clock, flash
  size, PSRAM, MAC), *Flash* (app partition usage against `getSketchSize()` +
  `getFreeSketchSpace()`, with a filled progress bar and percentage, plus free
  heap), *Radio* (CC1101 state and mode, band, auto scan, records, packets, RSSI
  and edge count), *Firmware* (version, core, IDF, build date, repository).
* **Repo QR code**: About > OK renders `https://github.com/FPS1024/HackerLink`
  as a QR symbol (version 3, ECC low, 29 modules at 2x2 pixels each). There is
  no encoder in the firmware: the 29x29 module pattern is a 116-byte table in
  `src/qr.cpp`, so the page costs no RAM and no CPU to build. The panel is
  filled white first, which gives the symbol a real quiet zone and the standard
  dark-on-light polarity scanners expect. To point it elsewhere, regenerate the
  table for the new URL (29 modules, ECC L) and update `REPO_URL` in
  `include/config.h` as documentation.

## Menu tree

The main menu is a launcher, not a feature list: wireless technologies sit one
level down, so adding GPS, IR or UWB later does not touch the top level.

```
HACKERLINK
|-- Wireless ----------- SUB-GHZ ------ Signal Monitor   (live, never stores)
|   |                   |              Signal Capture   (stores bursts)
|   |                   |              Saved Signals    (replay / rename / delete)
|   |                   |              Transmit
|   |                   |              Packet RX
|   |                   |              TX Settings
|   |-- Bluetooth ------ BLE Scanner / Classic Scanner / Device Explorer /
|   |                    Beacon Lab / Signal Monitor     (stubs)
|   |-- Wi-Fi ---------- Network Scanner / Access Point Info /
|   |                    Channel Monitor / Wi-Fi Analyzer (stubs)
|   `-- NFC / RFID ----- Tag Scanner / Tag Information /
|                        Tag Emulator / Saved Tags        (stubs)
|-- Signal Monitor ----- cross-module live view (RSSI, edges, frames, packets)
|-- Device Manager ----- per-radio counters for everything found or saved
|-- System Info
`-- About -------------- OK opens the repository QR code
```

Nothing in the menu is labelled "Back": the BACK key walks up the tree via
`menuParent()`, and it does nothing on the main menu. Every level shows three
rows at a time in the same 6x10 font and scrolls with UP / DOWN.

`src/menu.cpp` holds only the main and Wireless tables plus the navigation
helpers; each radio owns its own table in `include/mod_*.h` / `src/mod_*.cpp`.
Entries that are not implemented yet point at one shared placeholder screen,
which reads its title straight from the table, so a new stub costs one line.

## Controls

| Page | UP / DOWN | OK | BACK |
|---|---|---|---|
| Menu | move | enter | back (up one level) |
| Signal Monitor / Capture | - | clear history | back |
| Placeholder (stub) | - | - | back |
| Saved Frames | select | short: replay, long: delete | short: back, long: rename |
| TX Settings | move | change value | back |
| System Info | page back / forward | next page | back |
| About | - | show repo QR code | back (from the QR: back to About) |

## Required libraries

The firmware will not compile without these three. All of them are free and
installed through the Arduino IDE.

| # | Library | Version used | Purpose |
|---|---|---|---|
| 1 | **U8g2** by oliver (olikraus) | 2.36.19 | SSD1306 128x64 OLED driver, I2C with frame buffer |
| 2 | **SmartRC-CC1101-Driver-Lib** by Little Satan (LSatan) | 3.0.2 | CC1101 transceiver driver over SPI |
| 3 | **ESP32 board support** by Espressif Systems | 3.3.12 | ESP32 core, toolchain, `Preferences` (NVS) |

How to install:

1. **Board support.** Arduino IDE > File > Preferences > Additional boards manager
   URLs, add:
   `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
   Then Tools > Board > Boards Manager, search `esp32`, install version 3.3.12.

2. **Libraries.** Tools > Manage Libraries, search the exact names and install:

   * `U8g2` — install the one by *oliver*. Any 2.36.x or newer works; this
     firmware uses `U8G2_SSD1306_128X64_NONAME_F_HW_I2C` and the `6x10`,
     `5x7`, `helvB10/B12/B14` fonts, all of which are part of the standard build.
     <https://github.com/olikraus/u8g2>
   * `SmartRC-CC1101-Driver-Lib` — install the one by *Little Satan*.
     Version 3.0.2 or newer; this firmware relies on the V3 API
     (`setSpiPin`, `setCCMode`, `SetTx`, `setDRate`, `getRssi`, ...) and on the
     forwarded header `ELECHOUSE_CC1101_SRC_DRV.h`.
     <https://github.com/LSatan/SmartRC-CC1101-Driver-Lib>

3. **Do not install a separate `Preferences` library.** The ESP32 core already
   contains one at `<core>/libraries/Preferences`; the third-party copy on the
   Library Manager (`Preferences` by Volodymyr Shymanskyy) aborts with `#error`
   on ESP32. If both are present the IDE may resolve to the wrong one - delete
   the extra copy under `~/Arduino/libraries/Preferences` and keep only the
   one shipped with the core.

`Wire.h`, `SPI.h` and `Arduino.h` come with the core and need no installation.

Nothing else is needed for the QR code either: the symbol is a hard-coded
module table in `src/qr.cpp`, so no encoder library is compiled in and nothing
is generated at runtime.

## Build and flash

1. Open `HackerLink.ino` in Arduino IDE 2.x. The `src/` folder is compiled
   recursively by the IDE, and `include/` is reached through relative includes,
   so no extra include path has to be configured.
2. Board: `ESP32 Dev Module`, flash size 4 MB, PSRAM disabled.
3. Select the port and upload. Serial monitor at 115200 baud shows capture
   diagnostics (`[OOK] burst #n edges: ...`, `[OOK] noise reset`).

## NVS format

Namespace `hl32`.

| Key | Content |
|---|---|
| `dn` | number of records |
| `d0`..`d7` | blob: count(2) repeats(2) label(1) band(1) + edges (LE, us) |
| `rt` / `rg` | replay count / gap in ms |
| `bd` | band index |
| `ab` | auto scan on/off |

Records written by V1.8 (`bn`/`b0..b7`, 4-byte header) and V1.9 (`cn`/`c0..c7`,
5-byte header) are migrated on first boot; edges are moved as is, so nothing has
to be re-recorded.

## Limitations

* Rolling-code remotes (HCS301 / KeeLoq) cannot be replayed: the receiver rejects
  a repeated counter.
* OOK has no carrier threshold, so a band with a constant interferer can stay
  unusable; the noise watchdog reports this instead of silently recording garbage.
* Only OOK is recorded verbatim. Packet mode (2-FSK with sync word D391) is
  receive/transmit only and does not decode protocols.
