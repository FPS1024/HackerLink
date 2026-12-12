# Notice of use

**HackerLink HL-32 V1** — ESP32 + CC1101 + SSD1306 handheld radio tool.

## What this is

Three things, and nothing else:

* **drivers** — CC1101, SSD1306, and the Wi-Fi and Bluetooth stacks of the ESP32 core;
* **a scheduler** — one main loop, one radio arbiter, one app loader;
* **an application interface** — the ABI in `include/hl_app.h`.

Nothing transmits on its own. Every transmission starts at a key press. What the
device does beyond that is decided by the person holding it.

## Responsibility

The device is a tool. The operator is the person using it.

* You decide what is transmitted, on which frequency, and under which permission.
* Radio use is regulated, and the rules that apply to you are yours to check.
* Test only equipment you own or are authorised to test.
* Anything the device causes while you are operating it is your responsibility.

This firmware ships no opinion about what it is used for. It provides the means;
the intent, the target and the consequences belong to whoever runs it.

## No warranty, no liability

The software is provided **"as is", without warranty of any kind**, express or
implied, including but not limited to the warranties of merchantability, fitness
for a particular purpose and non-infringement. In no event shall the authors or
copyright holders be liable for any claim, damages or other liability, whether in
an action of contract, tort or otherwise, arising from, out of or in connection
with the software or its use.

This restates the disclaimer in [`LICENSE`](LICENSE). It is repeated here because
this file is where a person looks before operating the device.

A notice is not a contract: it cannot bind someone who never read it, and it does
not move liability away from conduct that is unlawful on its own. What it does is
make the project's position part of the artefact, so the firmware is never silent
about the boundary.

## The notice inside the firmware

A shortened form is compiled into every image. It is one string in `.rodata`
(`src/legal.cpp`); the About screen renders it line by line out of flash, and
`setup()` prints its length and fingerprint:

```
[legal] notice v1, 478 bytes, 28 lines, hash 0B653CF2
```

The hash is an FNV-1a over every byte, computed at boot. That is also what keeps
the linker from dropping the string: a constant only ever assigned to a pointer
may be collected, one whose bytes are summed cannot. Two devices printing
different hashes are not running the same wording.

Verify it on the artefact, not on the repository:

```sh
strings build/HackerLink.ino.bin | grep -A2 "HACKERLINK HL-32$"
```

## Third-party components

Attribution and licence texts live next to the code:

* `LICENSE-qrcodegen.txt` — QR encoder (MIT);
* U8g2 — OLED driver, see its own licence in the library;
* SmartRC-CC1101-Driver-Lib — CC1101 driver, see its own licence in the library;
* ESP32 Arduino core — Apache-2.0, see the core's `LICENSE.md`.

Nothing in this file changes the terms of any of them.