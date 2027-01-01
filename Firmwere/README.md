# Chill Vandu Rev 2.0 — Unified Multi-Mode Firmware

One RP2040 firmware image for all three button-selectable modes of the
Chill Vandu Rev 2.0 board.  Written in C against the Raspberry Pi Pico SDK
(2.3.1), TinyUSB (0.18), and FatFs R0.15.  No MicroPython/CircuitPython and
no per-mode firmware images.

The firmware is intentionally limited to **authorized demonstration and
security-testing use**: cold boot always lands in Safe Idle, no payload fires
automatically, and the default actions are non-destructive.

## Modes at a glance

| Mode | Button | LED | Default action | Safety gates |
|---|---|---|---|---|
| 1 | SW2 / GPIO20 | Red / GPIO26 | Open Notepad (Windows) or TextEdit (macOS), type `MESSAGE` | Starts only after select + 1.5 s long press; Linux requires `OPEN_EDITOR=0` (pre-focused text field) |
| 2 | SW4 / GPIO19 | Blue / GPIO25 | Browser demo: open a URL, type a configured message (`browser_type`), or copy PDFs from Documents to microSD (`copy_pdfs`) | URL must be `http(s)://`; `browser_type` requires `OPEN_BROWSER=1`; `copy_pdfs` requires a microSD card and `AUTHORIZED=1`; backup variant requires `AUTHORIZED=1`, Windows, and an explicit file allowlist |
| 3 | SW3 / GPIO18 | Green / GPIO24 | Editor/Programmer: expose the config volume over USB MSC, HID silent | Always HID-safe; short press exits to Safe Idle |

Short-press a mode button to select it.  Long-press the selected button for
~1.5 s to arm it.  Short-press another mode button or let the selection
timeout expire to return to Safe Idle.  During an action or Editor mode, any
short press returns to Safe Idle.  Buttons held at power-up are ignored until
released, so a stuck button cannot auto-fire a payload.

## Hardware mapping

This firmware follows the verified Rev 2.0 hardware table.

| Function | GPIO | Notes |
|---|---|---|
| QSPI flash | 0–5 | GPIO0 is `QSPI_SS` and `BOOTSEL1`; application code never touches it (Pico SDK flash driver owns it) |
| microSD CD | 9 | Internal pull-up; card present = LOW |
| microSD SCK/MOSI/MISO/CS | 10/11/12/15 | 1-bit SPI through PIO0 state machine 0 |
| microSD D1/D2 | 13/14 | Unused in SPI; left as pulled-up inputs |
| Optional I²C | 16 (SDA), 17 (SCL) | Reserved; safe inputs, nothing attached required |
| Mode 3 / Mode 2 / Mode 1 buttons | 18 / 19 / 20 | SW3 / SW4 / SW2, active-LOW, internal pull-ups |
| Green / Blue / Red LEDs | 24 / 25 / 26 | Active-LOW (GPIO LOW = ON) |
| USB D+/D− | package pins 47/46 | Dedicated RP2040 USB pins, not GPIOs |

Unused GPIO6–8, GPIO21–23, GPIO27–29 are never configured.  `SW1` (RUN) and
`BOOTSEL1` remain hardware-owned.  See [docs/HARDWARE.md](docs/HARDWARE.md)
for the full confirmation, including the RP2040-E5 workaround restriction
(it needs GPIO15, which is the microSD chip-select here).

## Raspberry Pi Pico SDK build

Prerequisites: CMake, Ninja (or Make), Git, and an ARM GNU `arm-none-eabi`
toolchain.  The Pico SDK CMake toolchain looks for both `arm-none-eabi-gcc`
and `arm-none-eabi-g++` even though this application is C.

### Project-local setup

```bash
cd Firmwere
./tools/bootstrap.sh              # clones Pico SDK 2.3.1 + TinyUSB into .deps/
# If the system has no arm-none-eabi-g++ (Fedora example):
./tools/setup_toolchain_fedora.sh
./tools/build.sh
```

`tools/setup_toolchain_fedora.sh` is optional and environment-specific.  It
downloads the matching `arm-none-eabi-gcc-cs-c++` RPM into `.deps/rpm`,
extracts only the C++ frontend and headers into `.deps/toolchain`, and makes
a local `arm-none-eabi-g++` wrapper.  Nothing is installed system-wide.
`tools/build.sh` auto-detects `.deps/toolchain` or a system toolchain.

Artifacts:

* `build/chill_vandu_firmware.uf2` — drag-and-drop flash image
* `build/chill_vandu_firmware.elf` — SWD/debug image
* `build/chill_vandu_firmware.bin` / `.hex`

Optional auto-run browser-type test build:

```bash
cmake -S . -B build-autoplay -G Ninja \
  -DPICO_SDK_PATH="$PWD/.deps/pico-sdk" \
  -DPICO_TOOLCHAIN_PATH="$PWD/.deps/toolchain" \
  -DCHILL_VANDU_AUTOPLAY_BROWSER_TYPE=ON
cmake --build build-autoplay -j
```

That build arms Mode 2 automatically on boot when `mode2.txt` has
`ACTION=browser_type`.  Hold SW3 during power-up to skip the auto-run and use
Mode 3 to edit the files.  The normal build never auto-fires.

Minimal three-button browser/PDF build:

```bash
cmake -S . -B build-simple -G Ninja \
  -DPICO_SDK_PATH="$PWD/.deps/pico-sdk" \
  -DPICO_TOOLCHAIN_PATH="$PWD/.deps/toolchain" \
  -DCHILL_VANDU_SIMPLE_BROWSER=ON
cmake --build build-simple -j
```

This build has no Mode 1 and no three-mode selection state machine:

* **SW2 / GPIO20** opens the configured page, types `MESSAGE`, and presses
  Enter.
* **SW4 / GPIO19** copies every PDF from the host Documents folder to the
  inserted microSD card.
* **SW3 / GPIO18** enters/exits the Mode 3 config/card-reader drive.
* USB is initialized before storage and the MSC interface is always present,
  so entering/exiting config does not reconnect the USB device.
* It never auto-fires.  `system.txt` and `mode2.txt` are edited through the
  GPIO18 config drive as usual.

While the PDF copy action runs, the red LED blinks at 300 ms.  This variant
also attempts microSD initialization even when the card-detect input is not
asserted, and logs `SD_DIAG raw_cd=... try=... init=... mount=...` over CDC.

The PDF copy action requires `HOST_OS=windows` or `HOST_OS=linux`, a mounted
microSD card, and `AUTHORIZED=1`.  It writes a helper script to the card,
opens the host Documents folder, copies every `*.pdf` recursively into
`/chill_vandu/backups/pdfs-<timestamp>/`, and opens the destination folder.

Flash with the ROM bootloader: hold `BOOTSEL1` while powering/plugging USB,
then copy the `.uf2` to the `RPI-RP2` mass-storage device.  `SW1` is the RUN
reset.  The config region is reserved in the last 4 MiB of the 16 MiB QSPI
flash and is not covered by the firmware image.

The key CMake configuration is:

```
PICO_BOARD=chill_vandu_rev2
PICO_FLASH_SIZE_BYTES=16777216
PICO_STDIO_UART=0
PICO_STACK_SIZE=0x1000
PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=0
```

## Storage and configuration

Primary storage is the microSD card, formatted by the user (FAT12/16/32 or
exFAT; FatFs handles all of them).  If the card is absent or cannot be
mounted, the firmware uses a 4 MiB QSPI-flash fallback volume at offset
`0x00C00000`.  The fallback is formatted once if blank; the microSD card is
**never** auto-formatted.

Runtime files:

```
/chill_vandu/
  config/
    system.txt
    mode1.txt
    mode2.txt
  backups/
    <timestamp>/          # created by the backup helper on the host
  logs/
    boot.log
  host/
    backup-demo.ps1       # generated when Mode 2 backup_demo is armed
    backup-demo.cmd
```

The files are plain text, `key=value`, with `#` comments.  Missing files are
created from safe defaults when the filesystem is mounted; invalid files are
never silently overwritten, but the running configuration falls back to safe
defaults and the red LED reports an error pattern.  Every value has a strict
range/character check.  See [docs/CONFIGURATION.md](docs/CONFIGURATION.md)
for every key and the CLI commands.

The 4 MiB fallback is exposed to a PC as a 512-byte-sector MSC volume.  A
4 KiB write-back cache in SRAM coalesces host/FatFs writes into 4 KiB flash
erase blocks and flushes on SCSI WRITE10 completion, synchronization, and
editor exit.

## USB behaviour

The boot-time composite device is **HID boot keyboard + CDC ACM**.  The two
interfaces are always present.  The **MSC interface is descriptor-gated**
(the specification explicitly permits this mode-aware descriptor +
re-enumeration alternative to an always-present composite):

* Safe Idle / Mode 1 / Mode 2 browser demo: HID + CDC only.
* Mode 3 Editor and Mode 2 `backup_demo`: HID + CDC + MSC.

Adding/removing MSC selects the other configuration descriptor and performs
a clean USB detach/attach, so there are no endpoint conflicts or stale host
driver state.  No keystroke payload is generated in Safe Idle or Editor
mode (a release report may be sent when leaving an action).  CDC is a
configuration CLI and debug log, never required for payload operation.

The USB VID/PID in `usb/usb_descriptors.c` (`0x1209:0x5A10`) is a development
placeholder for the Open Source Hardware VID.  Assign a unique PID (for
example through pid.codes) before distributing hardware.

## Mode details

**Mode 1** opens `notepad` (Windows) or `TextEdit` (macOS) through the OS
launcher, waits `OPEN_DELAY_MS`, then types `MESSAGE` using the US HID
keyboard layout.  On Linux, `OPEN_EDITOR=1` is refused because desktop
launchers are not standardized; set `OPEN_EDITOR=0` and pre-focus a text
field.  No shell command is deliberately launched.

**Mode 2 `rickroll`** opens an `http(s)` URL via the OS launcher or types it
into the focused address bar.  The URL is validated to start with
`http://`/`https://` and to avoid command-unsafe characters.

**Mode 2 `browser_type`** opens the URL, waits `OPEN_DELAY_MS`, types
`MESSAGE` with the US HID layout, and presses Enter when `PRESS_ENTER=1`.
It requires `OPEN_BROWSER=1` and works with `HOST_OS=windows`,
`HOST_OS=macos` and `HOST_OS=linux`.

**Mode 2 `backup_demo`** is a Windows-only authorized demonstration.  It
requires `AUTHORIZED=1`; copies only the comma-separated allowlist in
`FILES` from `SOURCE_DIR` to `DEST_DIR/<host timestamp>/` on the microSD; and
never recurses or scans the host.  The firmware writes two helper files to
`/chill_vandu/host`, exposes the microSD via MSC, waits for host enumeration,
and types one short `cmd /c for ...` launcher that finds the helper by its
fixed path.  The helper is left on the card for inspection.  Eject or power
down the board only after `BACKUP_WINDOW_MS` has elapsed.  Windows may show
its normal prompt for executing a script from removable media.

**Mode 3** unmounts FatFs from firmware, seeds missing default files,
exposes the selected volume, re-enumerates USB, and keeps HID silent.  The
volume can be edited from the PC.  The optional CDC CLI accepts `SET`,
`SHOW`, `GET`, `SAVE`, `RELOAD`, `DEFAULTS`, `STATUS`, and `HELP`.  To use
`SAVE` through CDC while the MSC volume is exposed, eject the CHILLVANDU
volume in the OS first; the firmware then writes the RAM configuration and
re-enumerates USB.  In Safe Idle, `SAVE` works directly.  A short press on
any mode button exits Editor to Safe Idle.

For best data safety, eject the CHILLVANDU volume in the OS before exiting
Editor.  A short-press exit is always allowed, but the host may still have
cached filesystem writes; ejecting first flushes them.

## LED error patterns

In Safe Idle the red LED blinks N times and pauses for 1 s:

| Blinks | Meaning |
|---|---|
| 1 | microSD absent/unusable; QSPI fallback active |
| 2 | Configuration missing/invalid, or defaults were just created |
| 3 | No usable storage (neither SD nor QSPI fallback) |
| 4 | A selected action could not start or was aborted |

Mode LEDs are solid: red = Mode 1, blue = Mode 2, green = Mode 3.  All LEDs
are active-LOW.

## Build/test status in this checkout

* Firmware builds cleanly with the Pico SDK 2.3.1 / TinyUSB 0.18 / FatFs
  R0.15 stack, zero compiler warnings, 108 KiB binary image, 215 KiB UF2.
* The build-time size check enforces that the firmware stays below the
  12 MiB fallback-config offset.
* Host-side configuration/FatFs tests pass (`tests/run_config_host_test.sh`).
* Hardware tests in [docs/TEST_PLAN.md](docs/TEST_PLAN.md) still require the
  physical board; no board was attached during this implementation run.

## Repository layout

```
Firmwere/
  board/          board header, pin map, safe GPIO initialization
  config/         strict key=value parser, defaults, seed/save
  logging/        CDC log + boot.log
  modes/          Mode 1, Mode 2, Mode 3, shared HID script player
  storage/        PIO SPI SD, FatFs diskio, QSPI fallback+cache, storage manager
  ui/             debounced buttons, LED patterns, Safe Idle state machine
  usb/            TinyUSB config, descriptors, HID, CDC/CLI, MSC bridge
  third_party/    FatFs R0.15 (license included), Pico PIO SPI example (BSD-3)
  tools/          bootstrap/build/Fedora local C++ frontend helper
  tests/          host configuration/FatFs tests
  docs/           hardware, architecture, configuration, test plan
```

## Third-party notices

FatFs R0.15 is by ChaN and is covered by the FatFs license in
`third_party/fatfs/LICENSE.txt`.  The PIO SPI engine and helper are derived
from the Pico SDK `pio/spi` example, Copyright (c) 2020 Raspberry Pi
(Trading) Ltd., SPDX-License-Identifier: BSD-3-Clause.  TinyUSB is MIT
licensed; the Pico SDK is BSD-3-Clause.  Those two are fetched into
`.deps/` by the bootstrap script rather than vendored in this directory.
