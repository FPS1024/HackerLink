# HACKERLINK HL-32 V1

Handheld sub-GHz tool built on an ESP32, a 128x64 SSD1306 OLED and a CC1101
transceiver. It records OOK waveforms from remote controls (garage doors,
e-bikes, bells, gates) as one continuous burst and replays them verbatim.

Firmware version: **2.7.1**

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
│   ├── menu.h            menu tree and navigation
│   ├── mod_subghz.h      Sub-GHz entry table
│   ├── mod_ble.h         Bluetooth entry table (stubs)
│   ├── mod_wifi.h        Wi-Fi entry table
│   ├── mod_nfc.h         NFC / RFID entry table (stubs)
│   ├── radio.h           band handling, chip init, packet TX/RX
│   ├── ook.h             edge capture, burst record, verbatim replay
│   ├── storage.h         NVS persistence, record add/delete
│   ├── wifi_scan.h       access point scanner (async, sorted by RSSI)
│   ├── ap_info.h         raw beacon parser: ciphers, PMF, HT, vendor IEs
│   ├── wifi_ap.h         access point mode: credentials, switch, join payload
│   ├── ota.h             firmware upload over that access point
│   ├── sysinfo.h         flash geometry, cached at boot
│   ├── ui.h              drawing, button scanning, page logic
│   ├── qr.h              runtime QR rendering
│   └── util.h            serial helpers
├── src/
    ├── radio.cpp
    ├── ook.cpp
    ├── storage.cpp
    ├── menu.cpp
    ├── mod_subghz.cpp
    ├── mod_ble.cpp
    ├── mod_wifi.cpp
    ├── mod_nfc.cpp
    ├── wifi_scan.cpp
    ├── ap_info.cpp
    ├── wifi_ap.cpp       credentials in NVS, softAP, idle timeout
    ├── ota.cpp           HTTP upload endpoint on top of Update.h
    ├── sysinfo.cpp       chip / table / slot / image sizes, measured once
    ├── ui.cpp
    ├── qr.cpp
    ├── qrcodegen.cpp     vendored QR encoder (MIT), unmodified
    └── util.cpp
├── tools/
│   └── ota_upload.py     upload a .bin with a progress bar (stdlib only)
├── build.sh              arduino-cli compile, 4 MB or 16 MB profile
└── upload.sh             arduino-cli upload over USB, or the OTA uploader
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
* **Wi-Fi scanner**: async `WiFi.scanNetworks(true, true)` sweep, results sorted by
  RSSI so the strongest is on top, three rows scrolling. OK opens the detail:
  SSID, BSSID, channel, RSSI and the security suite. The sweep is asynchronous,
  so the display keeps refreshing while the radio works; the list refreshes
  itself every 20 s while it is open. Leaving the page turns the Wi-Fi front end
  off again, because it shares the radio with Bluetooth and its coexistence
  timers can disturb sub-GHz capture. 2.4 GHz only, as the ESP32 has no 5 GHz
  front end.
* **Beacon inspector**: from an access point, OK puts the radio in promiscuous
  mode, parks it on that channel and parses the first beacon (or probe response)
  from that BSSID — 2.5 s timeout, then it closes the sniffer again. Three pages:
  security (RSN cipher suites, AKM list, and the **MFPR / MFPC** bits, i.e. whether
  forged deauthentication frames are rejected), radio (channel and HT width,
  beacon interval, DTIM, top rate, country) and capabilities plus vendor OUIs.
  Nothing is transmitted: the firmware only listens.
* **System Info as a booklet**: four pages turned with UP / DOWN, same frame and
  page counter on each. *Hardware* (board, chip model, cores and clock, **chip
  flash size vs how much the partition table maps**, PSRAM, MAC), *Flash* (image
  size against one app slot, with a filled progress bar and percentage, plus free
  heap), *Radio* (CC1101 state and mode, band, auto scan, records, packets, RSSI
  and edge count), *Firmware* (version, core, IDF, build date, repository).
  These numbers come from `src/sysinfo.cpp`, which reads them **once at boot**:
  `ESP.getSketchSize()` verifies the whole image (it hashes every byte of the
  running app), so calling it from the 150 ms draw loop used to freeze the board
  on the flash page. `ESP.getFreeSketchSpace()` is not used at all - it returns
  the size of the *other* OTA slot, not free space, which is what made the
  "used/available" figures look wrong.
* **Access point mode**: the board raises its own 2.4 GHz network, so a phone or
  laptop can join it — there is no uplink, it is a local link, the transport a
  future web UI, file export or OTA update would use. OK is the switch; UP shows
  a **join QR** (`WIFI:T:WPA;S:...;P:...;;`), which iOS and Android cameras turn
  straight into a connection, so the random password never has to be typed.
  Credentials are generated on the very first boot — SSID suffix from the eFuse
  MAC, 8-character password from the hardware RNG, minus the characters that are
  hard to read on a small panel — and kept in NVS. **Nothing usable is compiled
  in**, so publishing this repository does not hand out a password and no two
  boards share one. Long press OK rotates the password (all clients are dropped).
  With no client for 5 minutes the access point shuts itself down, so it does not
  keep broadcasting a device name from a pocket; leaving the page does the same.
* **OTA update**: About > long press OK raises the same access point and serves
  a firmware upload endpoint on port 8080 — `POST /update` with a multipart
  field named `firmware`, so `curl -F 'firmware=@HackerLink.ino.bin'
  http://192.168.4.1:8080/update` is the whole tool, and `tools/ota_upload.py`
  wraps it with a progress bar. `Update.h` writes into the inactive OTA slot, so
  the running firmware keeps running until the last byte lands; the board then
  reboots into the new image. The panel mirrors the uploader — state, progress
  bar, percentage, megabytes — because the panel is what the person holding the
  board is looking at. Nothing is written until the access point is up and a
  client has joined, and leaving the page stops the server and drops the access
  point again.
* **QR rendering**: the join QR above is encoded on the device by the vendored
  `qrcodegen` (MIT, `src/qrcodegen.cpp`), so no network service is involved. The
  symbol is drawn at the largest integer module size that fits, on a full white
  sheet, which gives it a real quiet zone and the standard dark-on-light
  polarity scanners expect. The join payload is about 35 bytes, which lands on
  version 3 (29 modules) and therefore still fits at 2 px per module — a longer
  SSID or password bumps the version and the symbol drops to 1 px, which gets
  hard to scan, so both are kept short.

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
|   |-- Wi-Fi ---------- Network Scanner  (live, with per-AP detail and beacon view)
|                        Access Point     (live: this board as an access point)
|                        Channel Monitor / Wi-Fi Analyzer     (stubs)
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
| Wi-Fi Scanner | move | open access point | back |
| Access point | previous / next AP | open beacon view | back to the list |
| Beacon view | flip page | re-sniff | back to the access point |
| Access Point (switch) | show join QR (only while on) | start / stop | back |
| Join QR | - | - | back to the switch |
| System Info | page back / forward | next page | back |
| About | - | - (long press: OTA update) | back |
| OTA update | - | - | back (cancels the access point) |

## Required libraries

The firmware will not compile without these three. All of them are free and
installed through the Arduino IDE.

| # | Library | Version used | Purpose |
|---|---|---|---|
| 1 | **U8g2** by oliver (olikraus) | 2.36.19 | SSD1306 128x64 OLED driver, I2C with frame buffer |
| 2 | **SmartRC-CC1101-Driver-Lib** by Little Satan (LSatan) | 3.0.2 | CC1101 transceiver driver over SPI |
| 3 | **ESP32 board support** by Espressif Systems | 3.3.12 | ESP32 core, toolchain, `Preferences` (NVS) |

The QR encoder (**qrcodegen** by Project Nayuki, MIT) is vendored as
`src/qrcodegen.cpp` + `src/qrcodegen.hpp`, so it does not have to be installed
and its licence ships with it (`LICENSE-qrcodegen.txt`). It keeps the same
directory as its `.cpp` because that is how the Arduino IDE finds it: only the
sketch root and `src/` are on the include path. `src/qr.cpp` undoes Arduino's
`LOW` / `HIGH` macros before including it, because `QrCode::Ecc::LOW` collides
with them.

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
3. **Flash Size and Partition Scheme — pick them together.**
   OTA needs a table with two app slots, so the scheme has to have OTA in its
   name. The firmware is ~1.27 MB:

   | Board flash | Flash Size | Partition Scheme | Slot | Used |
   |---|---|---|---|---|
   | 4 MB | `4MB (32Mb)` | `Minimal SPIFFS (1.9MB APP with OTA)` | 1.875 MB | 64 % |
   | 16 MB | `16MB (128Mb)` | `16M Flash (3MB APP/9.9MB FATFS)` | 3 MB | 40 % |

   `Default 4MB with spiffs` technically has two slots as well, but only 1.25 MB
   each - the image barely fits and the next feature breaks it. On a 16 MB board
   the left column leaves **12 MB unreachable**: the partition table, not the
   chip, decides what the firmware can use. System Info page 1 shows both, so a
   `FLASH 16M MAP 4M` line means exactly that. Changing the table needs one USB
   flash; after that OTA is available.
4. Select the port and upload. Serial monitor at 115200 baud shows capture
   diagnostics (`[OOK] burst #n edges: ...`, `[OOK] noise reset`).

### Command line

Two scripts wrap `arduino-cli`, so the FQBN never has to be typed:

```
./build.sh          # 4 MB partition table: works on a 4 MB and a 16 MB board
./build.sh 16m      # 16 MB table: 3 MB slots, 40 % instead of 64 %

./upload.sh usb            # serial, port auto-detected
./upload.sh usb /dev/ttyUSB0
./upload.sh ota            # over the access point, see below
```

`./build.sh` leaves the OTA image at `build/HackerLink.ino.bin` and prints its
size. `./upload.sh usb` reads `arduino-cli board list` to find the port; if
nothing shows up (Linux without the udev rule, or a CH340 clone) pass the port
explicitly. Both scripts take an `FQBN=...` in the environment for anything the
two profiles do not cover.

The equivalent by hand:

```
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs \
  --output-dir build .
arduino-cli upload  --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs \
  -p /dev/ttyUSB0 --input-dir build .
```

## Firmware update (OTA)

No cable needed after the first flash: the board updates itself over its own
access point.

1. Build as usual (Sketch > Export Compiled Binary) and keep the `.bin`.
2. On the board: Wireless > Wi-Fi > **Access Point**, OK to start it, and read the
   SSID / password - or scan the join QR. Do this once at least: **the OTA page
   deliberately shows no credentials**, so it only accepts a client that has
   joined before. Without that step the board waits forever, and BACK gets you
   out.
3. About > **long press OK**. The same access point comes up, the panel says
   `WAITING FOR PC` and shows the endpoint.
4. Join that network from the computer (it is handed `192.168.4.2`; the board is
   `192.168.4.1` on port `8080`). The panel switches to `READY`.
5. Upload the image:

   ```bash
   ./upload.sh ota
   ```

   or, without the helper - it is a single multipart POST:

   ```
   curl -F 'firmware=@build/HackerLink.ino.bin' http://192.168.4.1:8080/update
   ```

   A browser works too: open <http://192.168.4.1:8080/> and pick the file.

6. Panel and uploader show the same bar, the same percentage and the same byte
   count. After the last byte the board answers `OK / rebooting` and restarts
   into the new image.
7. BACK cancels. The server stops, the access point drops, and a half written
   image is never activated - the old firmware keeps booting, so a failed upload
   is not a brick.

The port is `OTA_PORT` in `include/config.h`; change it there if 8080 clashes
with something on your network.

## NVS format

Namespace `hl32`.

| Key | Content |
|---|---|
| `dn` | number of records |
| `d0`..`d7` | blob: count(2) repeats(2) label(1) band(1) + edges (LE, us) |
| `rt` / `rg` | replay count / gap in ms |
| `bd` | band index |
| `ab` | auto scan on/off |
| `asid` / `apw` | access point SSID / password, generated on first boot |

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
* Access point mode is a local link only: no uplink, and nothing but the OTA
  endpoint is served on it. It also lives exactly as long as its two pages - the
  Wi-Fi radio is shared with the scanner and the beacon sniffer, so leaving the
  page (or 5 minutes without a client) shuts it down. Nothing runs in the
  background.
* OTA is reachable only over that access point: no station mode, no mDNS, and no
  authentication beyond the WPA2 key, so anyone who can join can flash the
  board. While the OTA page is open the idle shutdown is suspended, so remember
  to leave the page when the upload is done.
* The join QR is a version 3 symbol at 2 px per module, which is close to the
  floor for a phone camera on a 0.96" panel. A longer SSID or password pushes it
  to version 4, where the modules drop to 1 px and scanning becomes unreliable;
  the credentials are sized (9 + 8 characters) to stay on version 3.
