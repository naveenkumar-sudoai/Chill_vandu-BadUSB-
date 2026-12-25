<!-- boardrepo-badge:v1 -->
[![View on BoardRepo](https://boardrepo.com/badge/github.svg?v=2)](https://boardrepo.com/b/9800ce51-c66c-4f14-ac92-de0277003300?ref=github-readme)
<!-- /boardrepo-badge:v1 -->

# Chill Vandu Rev 2.0 — RP2040 Custom USB Interface Board

Chill Vandu is a compact, open-hardware RP2040-based BadUSB / USB demonstration and security-testing platform designed under **Navelect Electronics**. Built in KiCad, Rev 2.0 features a direct **USB-A male** interface, 16 MB QSPI flash, a 4-bit SDIO/SPI microSD slot, three mode buttons, three active-low status LEDs, an I²C expansion header, and SWD debug pads.

The board runs **one unified C/C++ firmware** with **two action/demo modes + one Editor/Programmer mode**, selectable via physical buttons, with user-editable configuration files on microSD (no recompilation needed to change payloads or settings).

## 📋 Project Status
- [x] Component selection & LCSC verification
- [x] Custom symbols, footprints, and 3D models
- [x] Schematic capture (DRC/ERC clean on saved error-level report)
- [x] PCB layout & routing (40.73 × 47.89 mm, 2-layer, 1.6 mm FR-4)
- [x] Gerber, BOM, CPL, IPC netlist & production ZIP generated
- [x] Submitted to JLCPCB for fabrication & Standard PCBA (`chill_vandu_Y9`, Batch `W2026122018443598`)
- [ ] Receive assembled boards
- [ ] Hardware bring-up & validation

## 🛠️ Technical Specifications

### Core & Power
* **MCU:** Raspberry Pi RP2040, LQFN-56 (`U3`, `C2040`), dual Cortex-M0+ @ 133 MHz default (overclockable).
* **Clock:** 12 MHz crystal (`X1`, `X322512MSB4SI`, `C9002`) with 27 pF load caps (`C16`, `C17`) and 1 kΩ series resistor (`R15`).
* **Core Rail:** Internal 1.1 V `VREG_VOUT` decoupled by `C18`/`C19` (100 nF) + `C20` (1 µF).
* **3V3 Power:** 500 mA LDO **LW5433A23E** (`U2`, `C20630445`), chosen over the lower-current 200 mA regulator to handle microSD write bursts. Decoupled by `C4` (1 µF), `C5` (1 µF), `C7` (1 µF), `C14` (10 µF), and 8× 100 nF.
* **Power Source:** USB-A VBUS only (no onboard battery). Cold boot always enters Safe Idle.

### USB Interface
* **Connector:** **USB-A male AM90 through-hole** (`USB2`, `C404965`) — updated from the earlier USB-C Rev 1 concept.
* **Speed:** USB 1.1 Full Speed (12 Mbps, ~1 MB/s practical bulk).
* **Protection & Matching:** `D1` USBLC6-2SC6 ESD protection (`C7519`), `R11`/`R12` 27 Ω series resistors.
* **Differential Pair Matching:** Connector side 2.8946 vs 2.8944 mm (Δ 0.0002 mm); total D+ vs D− 9.2693 vs 9.2957 mm (Δ 0.026 mm).
* **Signals:** `RP_USB_DP` = pin 47, `RP_USB_DN` = pin 46.

### Storage & Capacity
* **Onboard Flash:** **16 MB** (128 Mbit) W25Q128JVSIQTR QSPI NOR (`U1`, `C97521`) with 10 kΩ pull-up (`R2`) on `QSPI_SS`. Holds firmware, safe fallback configs, and payloads (~3,000–30,000 small scripts).
* **microSD Slot:** `Card1` TF-PUSH (`C393941`), wired for **4-bit SDIO / SPI** on GPIO10–15 with 10 kΩ pull-ups (`R6`–`R10`) and `C1` 100 nF + `C2` 10 µF decoupling.
* **Card Support:** 8 GB / 16 GB / 32 GB SDHC (FAT32 recommended) up to 64 GB–2 TB SDXC (card/formatter dependent).
* **Transfer Speed:** PIO-driven SD on RP2040 (no native SDIO controller) — ~1–5 MB/s typical, up to ~10–20 MB/s peak.
* **RAM:** 264 KB SRAM (volatile buffers only).

### User I/O
* **Mode Buttons (active-low, internal pull-ups):**
  * `SW2` → **GPIO20** = Mode 1 (Action A)
  * `SW4` → **GPIO19** = Mode 2 (Action B)
  * `SW3` → **GPIO18** = Mode 3 (Editor / Programmer)
* **System Buttons:**
  * `SW1` → `RUN` reset (pin 26)
  * `BOOTSEL1` → `QSPI_SS` (GPIO0) via 1 kΩ `R1` (hardware USB bootloader)
* **Status LEDs (all active-low — GPIO LOW = ON):**
  * Red `LEDRED1` (0603) — **GPIO26**, `R3` 330 Ω
  * Blue `LEDBLUE1` (0603) — **GPIO25**, `R4` 100 Ω
  * Green `LEDGREEN1` (0805) — **GPIO24**, `R5` 100 Ω
* **Typing Speed Ceiling:** USB FS HID sends 1 report per 1 ms frame → **~10,000 WPM theoretical**, **~1,000–5,000 WPM practical** depending on configured per-key delay. Boot time is near-instant (ms).

### Expansion & Debug
* **I²C Header `J1` (1×4, 2.54 mm through-hole):**
  * Pin 1: GND | Pin 2: 3V3 | Pin 3: `SDA` = **GPIO16** (`R17` 4.7 kΩ) | Pin 4: `SCL` = **GPIO17** (`R16` 4.7 kΩ)
  * Optional OLED (SSD1306) or I²C sensors. Firmware works with nothing attached.
* **SWD Test Pads:** `TPSWD1` (pin 25), `TPSWCLK1` (pin 24), `TPGND1` (GND).
* **Unused GPIOs:** GPIO6–8, GPIO21–23, GPIO27–29 (left unconnected).

## 🧠 Firmware Architecture

Built in **C/C++ using the RP2040 Pico SDK + TinyUSB + FatFS** (CMake-buildable), producing one unified `.uf2` / `.elf` binary.

### Unified Multi-Mode Design (2 Action + 1 Editor)
| Mode | Button | GPIO | LED | Behavior |
|---|---|---|---|---|
| **Mode 1 — Action A** | `SW2` | GPIO20 | 🔴 Red (GPIO26) | Types configurable HID demonstration message (e.g. `You are hacked!`) with configurable delay/WPM. Non-destructive. |
| **Mode 2 — Action B** | `SW4` | GPIO19 | 🔵 Blue (GPIO25) | Runs second configured action: browser/Rickroll URL demo **or** authorized test-directory backup demo to microSD. |
| **Mode 3 — Editor / Programmer** | `SW3` | GPIO18 | 🟢 Green (GPIO24) | **Safe mode.** HID typing disabled. Exposes USB Mass Storage (MSC) config drive + optional CDC Serial CLI so you can edit configs from a PC without reflashing. |

### USB Coexistence
* Composite USB device (**HID Keyboard + Mass Storage + optional CDC Serial**) enumerated cleanly from boot.
* HID keystroke injection stays silent/disabled in **Safe Idle** and **Mode 3 (Editor)** — zero risk of accidental typing while editing files.

### Button / LED State Machine
* **Cold Boot:** Always starts in **Safe Idle** (no auto-fire).
* **Short-press** `SW2`/`SW4`/`SW3` → select Mode 1/2/3; matching LED turns on.
* **Long-press (~1.5 s)** the selected button → confirm/arm and execute:
  * Mode 1/2: runs payload.
  * Mode 3: enters Editor/Programmer mode (MSC drive + optional CLI).
* **Cancel:** short-press another button or wait for arming timeout → back to Safe Idle.
* Software debounce: 30–50 ms; short vs long press reliably distinguished.

### Data-Driven Config (No Hardcoding)
Payloads and settings are plain-text key=value files stored on microSD (with reserved QSPI flash fallback if SD is missing/corrupt):

```text
/chill_vandu/
├── config/
│   ├── system.txt
│   ├── mode1.txt
│   └── mode2.txt
├── backups/
│   └── <timestamp>/
└── logs/
    └── boot.log
```

**Example `mode1.txt`:**
```ini
ENABLED=1
MESSAGE=You are hacked!
DELAY_MS=10
OPEN_EDITOR=1
```

**Example `mode2.txt`:**
```ini
ENABLED=1
ACTION=rickroll            # or backup_demo
URL=https://www.youtube.com/watch?v=dQw4w9WgXcQ
SOURCE_DIR=C:\TestDocs
DEST_DIR=/chill_vandu/backups
DELAY_MS=15
```

## 🚀 How to Use

### 1. Edit Settings (Mode 3 — Green / Editor)
1. Plug the board into your PC via USB-A.
2. **Short-press `SW3` (Green)** → Green LED lights up.
3. **Long-press (~1.5 s) `SW3`** → enters Editor Mode (HID disabled).
4. A USB drive appears on your PC containing `/chill_vandu/config/...`.
5. Edit `mode1.txt`, `mode2.txt`, or `system.txt` in any text editor, save, and safely eject the drive.

### 2. Select & Run an Action Mode
1. **Short-press `SW2` (Red)** for Mode 1 or **`SW4` (Blue)** for Mode 2 → matching LED lights up.
2. **Long-press (~1.5 s)** the selected button to arm and execute.
3. To cancel before execution, short-press another button or wait for timeout.

### 3. Firmware Update (BOOTSEL / UF2)
1. Unplug the board.
2. Hold **`BOOTSEL1`** while plugging into USB → RP2040 ROM bootloader mounts as `RPI-RP2`.
3. Drag-and-drop the new `.uf2` firmware file onto the `RPI-RP2` drive.
4. Board reboots automatically into the updated firmware.

### 4. Reset
* Press **`SW1` (`RUN`)** to hardware-reset the RP2040, or simply unplug/replug. Cold boot always returns to Safe Idle.

## ⚠️ Hardware Errata & Notes (Rev 2.0)
* **Silkscreen typo on SWD pads:** Both leftmost (`TPSWD1`) and middle (`TPSWCLK1`) test pads are labeled `SWCLK_TP` on `F.SilkS`; leftmost is actually `SWDIO`.
* **LED package mismatch:** `LEDGREEN1` is **0805** while Red/Blue are **0603** — account for this in assembly/pick-and-place.
* **No external pull-ups** on GPIO9 (`SD_CD`) and GPIO18/19/20 (mode buttons) — firmware enables internal pull-ups.
* **5 `G***` graphic footprints** appear in `designators.csv` (QR code / silkscreen art); ignore during assembly inspection.
* **Errata from full-severity DRC sweep:** 0 error-level DRC errors on saved `DRC.rpt`; all-severity scan noted 66 warnings (6× 0.5 mm silk text height, 3× silk-over-copper, 2× silk-edge clearance, 9× dangling GND/3V3 vias) and 3 excluded courtyard errors — none affect electrical connectivity.
* **Authorized use only:** All modes are intended for authorized demonstration, education, and security testing on systems you own or have explicit permission to test. No stealth persistence, credential theft, or unauthorized exfiltration.

## 💻 Tools Used
* KiCad 10
* easyeda2kicad
* Raspberry Pi Pico SDK / TinyUSB / FatFS (firmware)
* JLCPCB Fabrication & Standard PCBA

## 🔗 References
* Raspberry Pi Hardware Design with RP2040
* JLCPCB Fabrication Toolkit
