# HACKERLINK HL-32 V1

Handheld sub-GHz tool built on an ESP32, a 128x64 SSD1306 OLED and a CC1101
transceiver. It records OOK waveforms from remote controls (garage doors,
e-bikes, bells, gates) as one continuous burst and replays them verbatim.

Firmware version: **3.0.0**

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
│   ├── hl_app.h          application ABI: descriptor, keys, radio, caps
│   ├── hl_registry.h     loader: mount, key/time dispatch, self test
│   ├── hl_radio.h        radio activity ABI: 0 none, 1 Wi-Fi, 2 BT, ...
│   ├── hl_led.h          one activity LED per radio, PSP-style
│   ├── hl_plugin.h       declarative plugin package and loader (16 MB)
│   ├── plugin_server.h   AP upload endpoint for plugin packages
│   ├── hl_ui.h           presentation ABI: scene descriptors, backend contract
│   ├── legal.h           notice of use, compiled into the image
│   ├── mod_ble.h         Bluetooth entry table
│   ├── ble_scan.h        scan engine, device table, advertisement parser
│   ├── ble_gatt.h        GATT client: service/characteristic enumeration
│   ├── bt_classic.h      BR/EDR inquiry through the Bluedroid GAP layer
│   ├── mod_wifi.h        Wi-Fi entry table
│   ├── mod_nfc.h         NFC / RFID entry table (stubs)
│   ├── radio.h           band handling, chip init, packet TX/RX
│   ├── ook.h             edge capture, burst record, verbatim replay
│   ├── storage.h         NVS persistence, record add/delete
│   ├── wifi_scan.h       access point scanner (async, sorted by RSSI)
│   ├── ap_info.h         raw beacon parser: ciphers, PMF, HT, vendor IEs
│   ├── wifi_audit.h      scan results graded: open/WEP/WPS/hidden/twin
│   ├── wifi_probe.h      probe-request sniffer and client table
│   ├── wifi_watch.h      deauth / disassoc monitor and rolling rate
│   ├── oui.h             MAC prefix to vendor name, and the random bit
│   ├── chan_mon.h        channel 1-13 frame counts, bar chart
│   ├── wifi_analyzer.h   the same counts over time, waterfall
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
    ├── hl_registry.cpp   registry table, ABI checks, radio arbitration
    ├── hl_ui.cpp         scene dispatch, degrade to text, backend self test
    ├── hl_ui_stock.cpp   reference backend: 128x64 mono, U8g2
    ├── hl_radio.cpp      which radio is actually in use, as a mask/id
    ├── hl_led.cpp        per-radio activity LEDs from that mask
    ├── hl_plugin.cpp     FATFS scan, package verify, generic plugin app
    ├── plugin_server.cpp AP install page: upload, list, remove
    ├── app_plugins.cpp   Install / Manage screen
    ├── legal.cpp         the notice text and its fingerprint
    ├── app_sysinfo.cpp   System Info as an app
    ├── app_monitor.cpp   sub-GHz Signal Monitor as an app
    ├── app_wifiscan.cpp  Network Scanner (list, network, beacon dump)
    ├── app_wifiaudit.cpp Security Audit (graded list, findings)
    ├── app_wifiprobe.cpp Client Radar (probe senders, sought SSIDs)
    ├── app_wifiwatch.cpp Intrusion Watch (deauth/disassoc sources)
    ├── app_wifiap.cpp    Access Point (switch, join QR)
    ├── app_chanmon.cpp   Channel Monitor
    ├── app_wifianalyzer.cpp  Wi-Fi Analyzer
    ├── app_blescan.cpp   BLE Scanner (list, device, signal)
    ├── app_bleexplorer.cpp   Device Explorer
    ├── app_beacon.cpp    Beacon Lab
    ├── app_bleapple.cpp  Apple Nearby (Continuity subtype, read only)
    ├── app_signal.cpp    BLE Signal Monitor
    ├── app_classic.cpp   Classic Scanner
    ├── app_blegatt.cpp   GATT Explorer (connect, enumerate, disconnect)
    ├── mod_ble.cpp
    ├── ble_scan.cpp      scan task, merge callback, beacon/Continuity decode
    ├── ble_gatt.cpp      client lifecycle, UUID formatting, item table
    ├── bt_classic.cpp    inquiry, class-of-device table
    ├── mod_wifi.cpp
    ├── mod_nfc.cpp
    ├── oui.cpp           MAC vendor table
    ├── wifi_scan.cpp
    ├── ap_info.cpp
    ├── wifi_audit.cpp    risk grading and twin detection
    ├── wifi_probe.cpp    hop, parse probe requests, merge client table
    ├── wifi_watch.cpp    hop, count deauth/disassoc, rolling window
    ├── chan_mon.cpp      hop, count, one bar per channel
    ├── wifi_analyzer.cpp hop, count, quantise, push a waterfall column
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
  management frames are protected under 802.11w), radio (channel and HT width,
  beacon interval, DTIM, top rate, country) and capabilities plus vendor OUIs.
  Nothing is transmitted: the firmware only listens.
* **Channel monitor**: one radio cannot watch thirteen channels at once, so it
  walks them — 250 ms of promiscuous listening per channel, a full sweep in
  3.2 s. The bar chart always holds the newest count per channel, so the bars
  refresh from left to right on every pass, and the bar of the channel being
  sampled is drawn as an outline so the sweep is visible. The height is relative
  to the busiest channel (a quiet band would otherwise scale one stray frame to
  full height) and the header shows frames per second for the last sweep. Counts
  only management and data frames: block acks and CTS say the channel is busy but
  are not traffic. OK freezes the picture — reading a number that is overwritten
  every 250 ms is otherwise hopeless.
* **Wi-Fi analyzer**: the same hop-and-count plotted against time. Every
  completed sweep becomes one 2 px column of a waterfall, 59 of them, so about
  35 s of history slides leftwards; density is quantised to four levels and each
  cell lights one, two or three of its 3 px rows, because the panel has no
  greyscale. Channel 13 sits at the top and channel 1 at the bottom, so the axis
  runs with frequency. This is where the channel monitor's averages stop hiding
  things: a beacon every 100 ms shows as a dashed streak, a channel that only
  wakes up for a microwave shows as a short block. OK clears the history, since
  after moving the board the old streaks are just stale.
* **Security audit**: the scanner's list graded instead of sorted by signal.
  Open, WEP, WPS-enabled, hidden and same-SSID-with-weaker-security access points
  are flagged, in that order of consequence, and the detail page says what the
  bits mean and what to do about them. **Nothing is probed**: it rides the same
  asynchronous sweep as the Network Scanner and derives every flag from the
  `wifi_ap_record_t` the scan already carries (auth mode, WPS bit, cipher suits)
  plus the SSID comparison. A second BSSID carrying the same SSID with weaker
  security is marked `TWIN?` — a repeater normally copies the security mode, an
  evil twin has no key to copy.
* **Client radar**: a passive probe-request sniffer. The radio hops channels
  1-13 and parses management frames whose subtype is 4, keeping the source MAC,
  RSSI, channel and the SSID elements the client is asking for. The list is
  strongest first; the detail page names the vendor from a small OUI table,
  shows the probe count and up to four sought SSIDs, and marks an empty-SSID
  probe as `ANY`. A locally administered address is labelled `RANDOM`, because
  that is what a phone with MAC randomisation looks like.
* **Intrusion watch**: the defensive half of the deauth story. It counts
  deauthentication (subtype 12) and disassociation (subtype 10) frames over a
  rolling ten-second window, groups them by transmitter, and grades the
  window `CLEAR`, `WATCH` or `ALERT`. The detail page shows the 802.11 reason
  code in words and the last victim; a broadcast destination is marked
  `BROADCAST TO ALL`, which is what a deauth flood looks like. Nothing is
  transmitted and nothing is blocked - this is a detector, not a defence
  mechanism.
* **BLE scanner**: one scan engine feeds every BLE screen. `BLEDevice::init()` puts
  Bluedroid up, the advertisements arrive in a callback that copies what it
  needs into a fixed table under a critical section, and the scan itself runs in
  its own task — `BLEScan::start()` blocks until the window ends, which would
  freeze the display if it were called from `loop()`. The list is sorted by
  RSSI and shows the advertised name, falling back to the last three address
  bytes, because plenty of devices never send a name. Active scan, so scan
  responses (which is where most names live) are collected too.
* **Classic inquiry**: the other radio. Headsets, keyboards, car kits and older
  phones never advertise over BLE, so this runs a real BR/EDR inquiry through
  `esp_bt_gap_start_discovery`, about 10 s, and lists address, name and class of
  device — the class is what tells a headset from a phone when neither sends a
  name. The controller runs in BTDM mode (classic and BLE share it), so the two
  never run at the same time: opening one page stops the other.
* **Device explorer and beacon lab**: the explorer keeps everything the table
  has seen this session, most advertisements first, with a `?` on devices that
  stopped answering. The beacon lab filters to advertisements that decoded as a
  beacon and decodes them: iBeacon proximity UUID / major / minor, Eddystone-URL
  into a readable address, Eddystone-UID and TLM by name, AltBeacon detected by
  its `BE AC` marker. The detail view has four pages: identity and radio, the
  decoded payload (the only place a UUID or URL appears), then the raw
  advertisement bytes in two 32-byte halves. The hex pages are eight bytes per
  line, because that is what fits at 5x7, and they are the escape hatch for
  anything the fixed parser does not understand.
* **Apple Nearby**: the passive answer to the AirPods / Apple TV popup. Apple
  advertises with manufacturer ID `0x004C` and a one-byte Continuity subtype
  (AirDrop, AirPods, AirPlay — which is where an Apple TV or HomePod shows up —
  Handoff, hotspot, Find My, nearby-info); this page lists the visible ones,
  strongest first, with the subtype name and the raw bytes. It only decodes what the device is already broadcasting: nothing
  is spoofed, advertised or connected, so the board can say "AirPods are near"
  without making anyone's phone show a dialog.
* **GATT explorer**: the one Bluetooth screen that connects. The list is the
  scan table filtered to connectable devices; OK stops the scan, connects for
  up to five seconds, copies the service and characteristic tree into a flat
  list, disconnects and resumes scanning. Services are prefixed `S`, characters
  `C`, and the right column is the compact property string (`R` read, `W`
  write, `w` write-without-response, `N` notify, `I` indicate, `B` broadcast).
  Nothing is read, written or subscribed: the connection exists only long
  enough to take the snapshot.
* **BLE signal monitor**: one device pinned from its detail page, RSSI sampled
  twice a second into a 60-sample graph on a fixed −40 … −100 dBm axis. Fixed,
  not auto-scaled: with a moving axis every graph looks dramatic and none of them
  mean anything. `LOST` appears when the device stops answering while the line
  keeps what it heard.
* **Radio activity ABI**: `hlRadioActiveMask()` answers "which front end is
  actually in use", not "which one did this screen ask for". The ids are fixed:
  `0` none, `1` Wi-Fi, `2` Bluetooth, `3` Sub-GHz, `4` IR and `5` NFC reserved
  for modules that do not exist yet. The mask is built from the modules' own
  running flags (`wifiScanRunning`, `cmRunning`, `waRunning`, `probeRunning`,
  `watchRunning`, `apRunning`, `bleScanRunning`, `btClassicRunning`,
  `gattBusy`, `radioMode`, `rawArmed`), so it follows real work and not a
  menu label. `hlRadioActiveId()` returns one id, or 0 when everything is
  idle; `hlRadioConflict()` says when two bits are set at once.
* **Activity LEDs**: `hlLedPoll()` maps that mask onto one LED per radio, the
  way the PSP lights the Memory Stick LED while the card is being read. The
  pins are `LED_PIN_WIFI`, `LED_PIN_BT`, `LED_PIN_SUBGHZ`, `LED_PIN_IR` and
  `LED_PIN_NFC` in `config.h`; `-1` means "not fitted", which is the default,
  so the feature costs one comparison until hardware is wired. Only a mask
  change touches a pin.
* **Declarative plugins**: the 16 MB profile mounts the 9.9 MB FATFS
  partition, scans `/plugins`, and verifies each `.hlp` package's `HLPK`
  header and SHA-256 before showing it. A plugin is *data*: an id, a title and
  up to 16 text lines rendered through the scene ABI by one generic app. It
  cannot execute native code, so there is no loader, no relocation and no
  MMU problem. Plugins appear under `Plugins` in the main menu; `Install /
  Manage` raises the access point and serves an upload page on port 8081.
  Leaving the page stops the server and drops the AP, as every Wi-Fi screen
  does. See [Declarative plugins](#declarative-plugins) for the package
  format and install flow.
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
|   |-- Bluetooth ------ BLE Scanner     (live: advertisers, strongest first)
|   |                    Classic Scanner  (live: BR/EDR inquiry)
|   |                    Device Explorer  (everything seen this session)
|   |                    Beacon Lab       (iBeacon / Eddystone, decoded)
|   |                    Apple Nearby     (AirPods / Apple TV / Find My, read only)
|   |                    Signal Monitor   (RSSI of one device over time)
|   |                    GATT Explorer    (connect, list services/chars, disconnect)
|   |-- Wi-Fi ---------- Network Scanner  (live, with per-AP detail and beacon view)
|                        Security Audit   (open/WEP/WPS/hidden/twin, graded)
|                        Client Radar     (probe requests: who is looking for what)
|                        Intrusion Watch  (deauth / disassoc rate and sources)
|                        Access Point     (live: this board as an access point)
|                        Channel Monitor  (live: frames per channel, bar chart)
|                        Wi-Fi Analyzer   (live: the same counts over time)
|   `-- NFC / RFID ----- Tag Scanner / Tag Information /
|                        Tag Emulator / Saved Tags        (stubs)
|-- Signal Monitor ----- cross-module live view (RSSI, edges, frames, packets)
|-- Device Manager ----- per-radio counters for everything found or saved
|-- Plugins ------------ Install / Manage  (AP upload page, 16 MB only)
|                        <installed plugin titles, one per entry>
|-- System Info
`-- About -------------- long press OK opens the OTA update page
```

Nothing in the menu is labelled "Back": the BACK key walks up the tree via
`menuParent()`, and it does nothing on the main menu. Every level shows three
rows at a time in the same 6x10 font and scrolls with UP / DOWN.

`src/menu.cpp` holds only the main and Wireless tables plus the navigation
helpers; each radio owns its own table in `include/mod_*.h` / `src/mod_*.cpp`.
Entries that are not implemented yet point at one shared placeholder screen,
which reads its title straight from the table, so a new stub costs one line.
NFC / RFID is at that stage. Every Wi-Fi and Bluetooth entry now has a real
page behind it, and the Bluetooth ones disappear into the placeholder screen
again when the firmware is built with `HL_ENABLE_BT=0`.

## Application ABI

Screens are moving out of the page enum and into apps. An app is a descriptor in
flash plus five functions, declared once in `include/hl_app.h`:

```c
const hl_app_t hl_app_example = {
  HL_ABI_VERSION, sizeof(hl_app_t),
  "example.reader", "Example", &caps,
  enter, leave, loop, key, draw,
  HL_RADIO_NONE, 0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};
```

Registering it is one line in `src/hl_registry.cpp` and one row in a menu table:

```c
{ "Example", APP_PAGE, MENU_COUNT, MFLAG_NONE, "example.reader" },
```

The loader (`hlAppMount`) then does the four things an app must never do for
itself: validate the ABI, stop every radio the app did not ask for, call `enter()`,
and remember what is mounted so BACK can always unwind through `leave()`.

**Why the contract looks the way it does.** Everything is C linkage with fixed
width integers and plain function pointers. `String`, `std::vector`, and even a
bare `bool` inside a struct carry C++ ABI that shifts with every toolchain
upgrade; a blob built against one core has to keep mounting on the next. The
descriptor therefore carries `abi` and `struct_size`, and ends in six reserved
pointers:

* a **major** bump means an existing field changed meaning, moved or vanished -
  a loader must refuse it;
* a **minor** bump means fields were only appended and the reserved tail shrank -
  an old loader still accepts the new app, because `struct_size` tells it where
  the builder stopped writing;
* `HL_APP_MIN_SIZE` is the floor a v1 loader may read, anything shorter is a
  different generation and is rejected rather than misread.

**What the loader enforces now:** major match, `struct_size` floor, non-null
id/title/enter/leave/draw, id length within `HL_APP_ID_MAX` (ids are persisted,
so an id is a wire format: renaming one after release silently orphans its saved
data). Apps that fail are refused at mount, never at first dispatch, and the
refusal is printed over Serial.

**What it does not enforce yet:** the declared `stack_bytes` / `heap_bytes` are
advisory. `loop()` is measured against `loop_budget_ms` and the first overrun is
reported, but the task watchdog is deliberately not armed for apps - a reset in
the middle of a capture is worse than a slow frame.

**Migration status:** every Wi-Fi and Bluetooth screen is an app now, and their
page values are gone from `enum Page` entirely - so a screen cannot be reached
twice by two different mechanisms:

| App id | Menu | Views |
|---|---|---|
| `wifi.scan` | Wi-Fi -> Network Scanner | list, network, beacon dump |
| `wifi.audit` | Wi-Fi -> Security Audit | graded list, findings |
| `wifi.probe` | Wi-Fi -> Client Radar | list, client |
| `wifi.watch` | Wi-Fi -> Intrusion Watch | list, source |
| `wifi.ap` | Wi-Fi -> Access Point | switch, join QR |
| `wifi.chanmon` | Wi-Fi -> Channel Monitor | bars |
| `wifi.analyzer` | Wi-Fi -> Wi-Fi Analyzer | waterfall |
| `bt.blescan` | Bluetooth -> BLE Scanner | list, device (4 pages), signal |
| `bt.classic` | Bluetooth -> Classic Scanner | inquiry |
| `bt.explorer` | Bluetooth -> Device Explorer | list, device (4 pages), signal |
| `bt.beacon` | Bluetooth -> Beacon Lab | list, payload, raw |
| `bt.apple` | Bluetooth -> Apple Nearby | list, identity, raw |
| `bt.signal` | Bluetooth -> Signal Monitor | graph of the pinned device |
| `bt.gatt` | Bluetooth -> GATT Explorer | devices, connecting, services |
| `core.sysinfo` | System Info | four page booklet |
| `subghz.monitor` | Signal Monitor / Sub-GHz | bars |

Views are app-local integers, not pages. The detail screens (a device, a beacon
dump, the signal graph) used to be separate entries in the page enum and separate
switch cases; they are now just `s_view` inside the app that owns them, so
switching between them cannot touch the radio at all.

The sub-GHz capture flow, Device Manager, About, OTA and the placeholder still use
the old page dispatch. That is the next batch, and it is the one that needs the
hardware present: the capture flow is a state machine (listen -> log -> label ->
store) whose transitions are easier to verify with a keypad than with a compiler.

## Presentation backend

Drawing is now behind an interface, so the look of the device can be replaced
without touching a single app or menu. The split:

- the kernel knows the menu tree, the keys and every piece of business logic;
- a scene says *what* to show, never where a pixel goes;
- a backend decides fonts, colours, layout and, with its own display driver,
  the panel itself.

`include/hl_ui.h` holds the contract. A scene is one of ten kinds (menu, list,
detail, bars, waterfall, plot, progress, QR, notice, splash) sharing a common
header:

```c
typedef struct {
  hl_scene_head_t head;   // kind, title, badge, hint
  union {
    hl_scene_menu_t      menu;      // items, count, selected, top
    hl_scene_list_t      list;      // rows: text, right value, level, flags
    hl_scene_detail_t    detail;    // text lines, first, page, pages
    ...
  } u;
} hl_scene_t;
```

No coordinates, no font names, no colours. "Selected" is a boolean; a monochrome
backend draws an inverted box, a colour one can draw a rounded highlight.

A backend implements `hlUiBackend()`:

```c
static const hl_ui_backend_t STOCK_BACKEND = {
  HL_UI_VERSION, "stock-128x64-1bpp", 128, 64, 1, 0, 0,
  HL_SCENE_BIT(HL_SC_MENU) | HL_SCENE_BIT(HL_SC_DETAIL),
  rows_per_screen, draw, flush
};
```

`rows_per_screen()` is what makes a second panel possible: the kernel keeps the
selection inside the window using the number the backend reports, so a 320x240
panel simply scrolls later and no kernel code changes.

**Degradation.** A backend only has to render `HL_SC_DETAIL`. Any scene kind it
does not list in `supports` is rebuilt by the kernel as a text block - title,
`[kind]`, hint - and handed back. A backend that implements menus alone still
shows something readable for a waterfall.

Shipping a different look:

1. add `src/hl_ui_<name>.cpp` defining `hlUiBackend()`;
2. build with `-DHL_UI_BACKEND_STOCK=0` so the stock file is left out.

ESP32 has no dynamic loading, so a backend is compiled in, not installed. The
same is true of changing the panel: that is a backend plus a display driver,
never an app.

Migrated so far: the whole menu tree (`drawScrollingMenu` -> `HL_SC_MENU`). The
remaining pages still draw themselves; they move one scene kind at a time, and
the stock backend is the reference for what each one has to look like.

## Radio activity ABI and LEDs

There are two different questions, and they have two different answers:

* `hl_app_t.radio` is what a **screen asked for**. It is a bitmask
  (`HL_RADIO_WIFI`, `HL_RADIO_BT`, `HL_RADIO_SUBGHZ`) and the loader uses it to
  release every other front end before `enter()`.
* `hlRadioActiveMask()` is what is **actually running**. It is built from the
  modules' own flags and is what a scheduler, a log or an LED should follow.

The numeric ids are a wire format (plugins, LED backends, logs), so they are
append-only:

| Id | Radio | Source of truth |
|---|---|---|
| 0 | none | mask is 0 |
| 1 | Wi-Fi | `wifiScanRunning`, `apInfoRunning`, `cmRunning`, `waRunning`, `probeRunning`, `watchRunning`, `apRunning` |
| 2 | Bluetooth | `bleScanRunning`, `btClassicRunning`, `gattBusy` |
| 3 | Sub-GHz | `rawArmed`, OOK RX/TX, a sub-GHz legacy page, or a mounted app declaring `HL_RADIO_SUBGHZ` |
| 4 | IR | reserved; no module yet |
| 5 | NFC | reserved; no module yet |

```c
uint32_t hlRadioActiveMask(void);   // bits by id
uint8_t  hlRadioActiveId(void);     // 0, or the lowest active id
bool     hlRadioActive(uint8_t id);
bool     hlRadioConflict(void);     // more than one bit set
const char* hlRadioIdText(uint8_t id);
```

`hlRadioActiveId()` returns `0` when nothing is in use, `1` for Wi-Fi, `2` for
Bluetooth, and so on. A conflict (a bug, not a mode) returns the lowest id and
sets `hlRadioConflict()`; the mask still has both bits.

**LEDs.** `hlLedPoll()` runs once per `loop()` and compares the mask with the
last one. It touches a pin only on a change, which is the whole policy: the
Wi-Fi LED is on while Wi-Fi is doing something, off when it is idle. Wiring is
in `include/config.h`:

```c
#define LED_PIN_WIFI    -1   // -1 = not fitted
#define LED_PIN_BT      -1
#define LED_PIN_SUBGHZ  -1
#define LED_PIN_IR      -1
#define LED_PIN_NFC     -1
#define LED_ACTIVE_HIGH 1
```

With every pin at `-1` the module is a no-op. Set the pins for the LEDs you
actually fit; active-low boards set `LED_ACTIVE_HIGH` to 0. The ids match the
radio ids, so a future IR or NFC module only has to add its predicate to
`hlRadioActiveMask()` and its pin to the table.

## Declarative plugins

Plugins are available on the **16 MB profile only**: that partition table has a
9.9 MB FATFS partition (`ffat`), which the 4 MB table does not. `build.sh 4m`
compiles them out with `-DHL_ENABLE_PLUGINS=0`.

A plugin is data, not code. The installed package is a manifest with an id,
title and up to 16 text lines; one generic app renders those lines through the
scene ABI. There is no native loader, no relocation and no MMU problem, and a
plugin cannot break the ABI checks the registry already performs.

### Package format

Little endian:

| Offset | Size | Content |
|---|---|---|
| 0 | 4 | `"HLPK"` |
| 4 | 2 | format, currently `1` |
| 6 | 2 | header length, currently `48` |
| 8 | 4 | payload length |
| 12 | 32 | SHA-256 of the payload |
| 44 | 4 | reserved, zero |
| 48 | ... | UTF-8 manifest |

Manifest, one `key=value` per line:

```
id=hello.world
title=Hello World
version=1
kind=detail
line=This is a declarative plugin.
line=It is data, not code.
```

`id` must start with a lowercase letter and contain only `a-z`, `0-9`, `.`,
`_` and `-` (max 23 characters). `kind` is `detail` or `notice`. `line` may
appear up to 16 times. Unknown keys are ignored, so the manifest can grow
without breaking older firmware.

Build a package with the stdlib-only helper:

```sh
python3 tools/hlpkg.py tools/example_plugin.txt build/hello.hlp
```

### Install flow

1. Main menu → **Plugins → Install / Manage**. The board raises its access
   point and shows `SSID`, `PASS` and `URL 192.168.4.1:8081`.
2. Join that network from a phone or laptop.
3. Open `http://192.168.4.1:8081/plugins` and upload the `.hlp` file.
4. The device writes `/plugins/.upload.tmp`, parses the `HLPK` header, verifies
   the SHA-256, renames it to `/plugins/<id>.hlp`, and rebuilds the plugin list.
5. BACK leaves the page and drops the access point. The plugin appears under
   **Plugins** in the main menu.

The page also serves `GET /plugins/list` (one line per plugin) and accepts
`POST /plugins/remove` with an `id` field. The installer is designed around the
same access point as OTA, so no station-mode download or internet access is
required yet.

### Filesystem layout

```
/ffat/
└── plugins/
    ├── hello.world.hlp
    └── <id>.hlp
```

The FATFS is formatted on first boot if it cannot be mounted. The installer
touches only `/plugins`; the running firmware, NVS records and OTA slots are
untouched. Installed plugins are limited to 8 at once and a package payload is
limited to 4 KB.

The SHA-256 protects against corruption, not against a hostile package: there
is no signature yet and the access point is the only trust boundary. That is
the same model as the existing OTA endpoint, and it is called out in the
Limitations section.

## Notice of use

The full statement is [`DISCLAIMER.md`](DISCLAIMER.md): what the firmware provides
(drivers, a scheduler, an app interface), that nothing transmits unless a key is
pressed, and the MIT warranty and liability disclaimer restated in the place where
someone looks before they operate the device.

A shortened form is **compiled into the image**. It is one string in `.rodata`
(`src/legal.cpp`); About renders it line by line out of flash when you press OK,
and `setup()` prints its length and fingerprint:

```
[legal] notice v1, 478 bytes, 28 lines, hash 0B653CF2
```

The hash is an FNV-1a over every byte, computed at boot. That is also what keeps
the linker from dropping the string: a constant only ever assigned to a pointer
may be collected, one whose bytes are summed cannot. Two devices printing
different hashes are not running the same wording, which is the property that
matters when the question is "what did this firmware tell you".

Check it on the artefact, not on the repository:

```sh
strings build/HackerLink.ino.bin | grep -A2 "HACKERLINK HL-32$"
```

The on-device text ends with `Full text: DISCLAIMER.md` for the same reason the
hash exists - the pointer to the long version has to survive in the binary too.

## Controls

| Page | UP / DOWN | OK | BACK |
|---|---|---|---|
| Menu | move | enter | back (up one level) |
| Plugins | move | open plugin or Install / Manage | back to the main menu |
| Install / Manage | - | reload the plugin directory | back (stops the server and AP) |
| Installed plugin | page (UP / DOWN or OK) | next page | back to the plugin list |
| Signal Monitor / Capture | - | clear history | back |
| Placeholder (stub) | - | - | back |
| Saved Frames | select | short: replay, long: delete | short: back, long: rename |
| TX Settings | move | change value | back |
| Wi-Fi Scanner | move | open access point | back |
| Security Audit | move | open findings | back to the list |
| Security Audit findings | flip page | - | back to the list |
| Client Radar | move | open client | back |
| Client detail | flip page | - | back to the list |
| Intrusion Watch | move | open source | back |
| Intrusion source | - | clear counters and return | back to the list |
| Access point | previous / next AP | open beacon view | back to the list |
| Beacon view | flip page | re-sniff | back to the access point |
| Access Point (switch) | show join QR (only while on) | start / stop | back |
| Join QR | - | - | back to the switch |
| Channel Monitor | - | freeze / resume the sweep | back |
| Wi-Fi Analyzer | - | clear the history | back |
| BLE Scanner | move | open device | back |
| BLE device | flip page (4) | graph its RSSI | back |
| Device Explorer | move | open device | back |
| Beacon Lab | move | open the payload | back |
| Apple Nearby | move | open device | back |
| Apple device | flip page (3) | - | back to the list |
| BLE Signal | - | restart the graph | back |
| Classic Scanner | move | scan again | back |
| GATT Explorer | move | connect / enumerate | back to the list |
| GATT results | move | reconnect | back to the devices |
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
| 3 | **ESP32 board support** by Espressif Systems | 3.3.12 | ESP32 core, toolchain, `Preferences` (NVS), Wi-Fi, **BLE (Bluedroid)** and classic Bluetooth |

No Bluetooth library has to be installed: `BLEDevice`, `BLEScan` and the
`esp_gap_bt_api` used by the classic inquiry all ship with the ESP32 core.
The plugin loader uses `FFat`, `WebServer` and the core's `SHA256Builder`; all
three are part of the same board package, so they are not extra installs.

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
   name. The 4 MB image is ~1.31 MB, the 16 MB image ~2.1 MB:

   | Board flash | Flash Size | Partition Scheme | Slot | Used |
   |---|---|---|---|---|
   | 4 MB | `4MB (32Mb)` | `Minimal SPIFFS (1.9MB APP with OTA)` | 1.875 MB | 66 % |
   | 16 MB | `16MB (128Mb)` | `16M Flash (3MB APP/9.9MB FATFS)` | 3 MB | 67 % |

   **Bluetooth and plugins need the 16 MB profile.** Bluedroid (BLE + classic)
   adds about 730 KB, which puts the image over the 1.9 MB slot of the 4 MB
   table, and the 4 MB table has no FATFS partition for plugins. `./build.sh 4m`
   therefore passes `-DHL_ENABLE_BT=0 -DHL_ENABLE_PLUGINS=0` and builds the
   sub-GHz and Wi-Fi features only. The Bluetooth menu keeps its seven rows and
   they open the placeholder screen; the main menu omits `Plugins`. Building by
   hand, pass
   `--build-property "compiler.cpp.extra_flags=-DHL_ENABLE_BT=0 -DHL_ENABLE_PLUGINS=0"`
   or set both switches to 0 in `include/config.h`.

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
* Bluetooth is receive only except for GATT Explorer: advertisements and
  inquiry responses are listened to, and nothing is advertised or paired. GATT
  Explorer opens one short connection on request to enumerate services and
  characteristics, then disconnects; it never reads, writes or subscribes to a
  characteristic. Every other Bluetooth screen still sees advertisements only.
* Apple Nearby decodes Apple Continuity advertisements; it does not emit them.
  The board cannot make a phone show an AirPods or Apple TV dialog. The subtype
  names a family, not a model: `AIRPLAY` covers an Apple TV, a HomePod and a
  third-party AirPlay speaker equally.
* Client Radar sees a probe request, not a person. Modern phones rotate their
  MAC address, so the same phone can appear as several `RANDOM` entries, and a
  directed SSID is a network the phone remembers, not necessarily one it is
  connected to.
* The security audit is a heuristic, not a verdict. `TWIN?` means two BSSIDs
  advertise the same SSID with different security strengths; a misconfigured
  mesh can produce the same picture, and a determined rogue AP can copy the
  security mode and avoid the flag.
* Intrusion Watch counts frames, not intent. A normal access point deauthing a
  client that left produces the same frame an attacker would; the rolling rate
  and the reason code are what separate background noise from a flood. It also
  reports, never blocks: the ESP32 cannot transmit a management frame that
  would stop the attack.
* An advertisement is all the BLE screens ever see, and it is at most 31 bytes
  of payload (255 with extended advertising, which hardly anything uses). A
  device that keeps its name out of the advertisement stays unnamed here.
* Classic inquiry returns address, name, class of device and RSSI - no services,
  no vendor, and about 10 s per pass. Devices that are already connected to
  something may not answer at all.
* BLE and classic share one controller in BTDM mode, and that controller shares
  the radio with Wi-Fi: only one of the three runs at a time, which is what
  `gotoPage()` enforces. Leaving the pages stops the scan; the table stays.
* The BLE table holds 16 devices. When it is full the coldest entry is dropped
  for a newcomer, so a busy place shows the sixteen that are actually talking.
* Channel Monitor and the analyzer report *frames*, not airtime in milliseconds:
  the ESP32 exposes neither the frame duration nor a channel-load counter, and
  estimating duration from length would be a guess. Comparing channels and
  watching them over time is what the two views are for.
* Both hop between the thirteen channels with one radio, so neither can follow a
  single conversation: it sees at most 250 ms (monitor) or 45 ms (analyzer) of a
  channel per pass. Fine for a picture of the band, useless for capturing a
  handshake — which is deliberate.
* The waterfall is 59 columns, i.e. about 35 s at the default dwell, and it lives
  in RAM only: leaving the page drops the history (the radio is handed back so
  sub-GHz capture stays clean).
* The join QR is a version 3 symbol at 2 px per module, which is close to the
  floor for a phone camera on a 0.96" panel. A longer SSID or password pushes it
  to version 4, where the modules drop to 1 px and scanning becomes unreliable;
  the credentials are sized (9 + 8 characters) to stay on version 3.
* Declarative plugins are text only. They can show a title and up to 16 lines;
  they cannot drive a radio, send a request or change settings. That vocabulary
  is the next layer, and it has to grow one allowed action at a time rather
  than by letting a package supply code.
* A plugin package is checked with SHA-256, not a signature. The hash catches a
  truncated or corrupted upload; it does not prove who built the package. The
  access point password is the only trust boundary, exactly as it is for OTA.
  If packages are ever distributed over the internet, add an Ed25519 signature
  and a compiled-in public key before trusting them.
* Plugins are 16 MB only: 8 installed at once, 4 KB manifest payload each, on
  the 9.9 MB FATFS partition. The 4 MB table has no FATFS partition and builds
  the loader out.
* `hlRadioActiveMask()` is only as truthful as the modules' running flags. A
  module that forgets to clear its flag keeps the radio's LED lit; the ABI does
  not try to infer activity from pin states. IR and NFC ids are reserved but
  report nothing until a module exists.
* The LEDs default to `-1` (not fitted). With no pins configured the module is
  compiled and polled but writes nothing, so the radio ABI can be used on a
  board without the LED hardware. The stock backend drives one GPIO per LED;
  an addressable strip (WS2812 and friends) needs another backend behind the
  same `hlLedSet()` / `hlLedPoll()` policy, not a different scheduler.
