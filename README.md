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

## 📸 Showcase Visuals, Analysis & Animations

Full engineering dossier: **[Chill_Vandu_Rev2_Engineering_Report.pdf](docs/Chill_Vandu_Rev2_Engineering_Report.pdf)** (hardware stackup, pinout card, `ngspice-47` plots, BOM, errata & first-article bring-up checklist).

### Studio Renders & Pinout Card
| Front / Back Floating Showcase (Blender 5.2.6 Cycles) | Hardware Pinout & Quick Reference |
|---|---|
| ![Dual Studio Render](docs/assets/renders/hero_dual_studio.png) | ![Pinout Quick Reference](docs/assets/renders/pinout_quickref_card.png) |

| Top / Front Hero | Bottom / Back Hero |
|---|---|
| ![Front Studio Render](docs/assets/renders/hero_front_studio.png) | ![Back Studio Render](docs/assets/renders/hero_back_studio.png) |

### Engineering Graphs (`ngspice-47` + Exact PCB Geometry)
* **USB Differential-Pair, QSPI & microSD Length Matching:** ![USB & Bus Length Matching](docs/assets/plots/01_usb_bus_matching.png)
* **3.3 V PDN Decoupling Impedance Sweep (`ngspice-47` AC):** ![PDN Impedance](docs/assets/plots/02_ngspice_pdn_impedance.png)
* **USB 27 Ω Series Termination Transient (`ngspice-47`):** ![USB Termination](docs/assets/plots/03_ngspice_usb_termination.png)
* **LDO Thermal Budget & Active-Low LED Drive Sweep (`ngspice-47` DC):** ![Power & LEDs](docs/assets/plots/04_power_ldo_leds.png)
* **Rev 1 (`compact`) vs Rev 2.0 Routing & Via Breakdown:** ![PCB Metrics](docs/assets/plots/05_pcb_metrics_rev1_vs_rev2.png)
* **16 MiB QSPI Flash Partition Map & Bandwidth Hierarchy:** ![Flash Map](docs/assets/plots/06_firmware_flash_map.png)

### Manim Engineering Animations (1080p MP4)
* **[USBSignalFlow.mp4](docs/assets/videos/USBSignalFlow.mp4)** — USB-A → `USBLC6-2SC6` ESD → 27 Ω termination → RP2040 differential pair signal chain with live `ngspice-47` overshoot comparison
* **[ArchitectureAndModes.mp4](docs/assets/videos/ArchitectureAndModes.mp4)** — Power tree, decoupling bank, W25Q128/microSD storage stack & unified 3-mode state machine

### Reproducible Scripts & Netlists
* `docs/sim/*.cir` / `*.dat` — `ngspice-47` PDN, USB termination & LED sweep netlists
* `docs/scripts/generate_plots.py` — Matplotlib/NumPy plot generator (PNG + SVG)
* `docs/scripts/manim_scenes.py` — Manim CE 0.22.1 animations
* `docs/scripts/blender_showcase.py` — Blender Cycles GLB studio renderer
* `docs/scripts/build_report.py` — WeasyPrint PDF report & pinout card builder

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
| **Mode 2 — Action B** | `SW4` | GPIO19 | 🔵 Blue (GPIO25) | Runs the configured action: browse to a URL, open a page and type a message (`browser_type`), copy PDFs from Documents to microSD (`copy_pdfs`), or run the authorized test-directory backup demo. |
| **Mode 3 — Editor / Programmer** | `SW3` | GPIO18 | 🟢 Green (GPIO24) | **Safe mode.** HID typing disabled. Exposes USB Mass Storage (MSC) config drive + optional CDC Serial CLI so you can edit configs from a PC without reflashing. |

### USB Coexistence
* Composite USB: **HID keyboard + CDC serial** are always present; **Mass Storage** is added only in Mode 3 or the authorized backup demo, followed by a clean re-enumeration.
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
ACTION=browser_type        # rickroll, backup_demo, or browser_type
URL=https://chatgpt.com/
MESSAGE=Hello from Chill Vandu
OPEN_BROWSER=1
PRESS_ENTER=1
SOURCE_DIR=C:\TestDocs
DEST_DIR=/chill_vandu/backups
DELAY_MS=15
```

For `browser_type`, set `URL` to the page (for example
`https://chatgpt.com/`), set `MESSAGE` to the text to type, and set
`PRESS_ENTER=1` to submit it.  `HOST_OS` in `system.txt` selects the
Windows, macOS, or Linux launch sequence.  The page must focus its own text
input after loading; the firmware does not click.

## 🚀 How to Use

### 1. Edit Settings (Mode 3 — Green / Editor)
1. Plug the board into your PC via USB-A.
2. **Short-press `SW3` / GPIO18 (Green)** → Green LED lights up.
3. **Long-press (~1.5 s) `SW3` / GPIO18** → enters Editor Mode (HID disabled).
4. A USB drive appears on your PC containing `/chill_vandu/config/...`.
5. Edit `mode1.txt`, `mode2.txt`, or `system.txt` in any text editor, save, and safely eject the drive.

### 2. Select & Run an Action Mode
1. **Short-press `SW2` / GPIO20 (Red)** for Mode 1 or **`SW4` / GPIO19 (Blue)** for Mode 2 → matching LED lights up.
2. **Long-press (~1.5 s)** the selected button to arm and execute.
3. To cancel before execution, short-press another button or wait for timeout.

### 3. Firmware Update (BOOTSEL / UF2)
1. Unplug the board.
2. Hold **`BOOTSEL1` / GPIO0** while plugging into USB → RP2040 ROM bootloader mounts as `RPI-RP2`.
3. Drag-and-drop the new `.uf2` firmware file onto the `RPI-RP2` drive.
4. Board reboots automatically into the updated firmware.

### 4. Reset
* Press **`SW1` (`RUN`, RP2040 pin 26)** to hardware-reset the RP2040, or simply unplug/replug. Cold boot always returns to Safe Idle.

## 🤖 AI Setup & Flash Prompt

Copy the prompt below into a coding AI agent that has terminal access to the
machine with the board attached.  It is self-contained: it can identify the
board, prepare the repository, build the production firmware, flash it through
the RP2040 ROM bootloader, and verify the result.

```text
You are an engineering assistant helping me set up and flash a Chill Vandu
Rev 2.0 RP2040 board. Work carefully, verify each step, and report what you
observe.

BOARD CONTEXT
- Board: Chill Vandu Rev 2.0, RP2040, direct USB-A male connector,
  16 MiB W25Q128 QSPI flash, microSD socket, three mode buttons, three
  active-low status LEDs, SWD pads.
- Mode buttons: SW2 / GPIO20 = Mode 1, SW4 / GPIO19 = Mode 2,
  SW3 / GPIO18 = Mode 3 (Editor).
- System buttons: SW1 / RUN reset, BOOTSEL1 / GPIO0 = ROM bootloader select.
- Production firmware: C, Pico SDK 2.3.1, TinyUSB 0.18, FatFs R0.15.
- Repository: https://github.com/naveenkumar-sudoai/Chill_vandu-BadUSB-.git
  (default branch main).
- Firmware directory: Firmwere/
- Production flash image after building:
  Firmwere/build/chill_vandu_firmware.uf2
- Production behavior: cold boot always enters Safe Idle. No payload fires
  automatically. Mode 3 exposes /chill_vandu/config as a temporary USB drive.
- Do not use or flash any bench/autoplay test image unless I explicitly ask.

The build scripts are developed and tested on Fedora Linux. On another host,
use the same Pico SDK CMake project and ARM toolchain; adapt USB mount paths
and serial device names to that operating system.

TASK
1. Check whether the board is already in the RP2040 ROM bootloader:
   - USB VID/PID should be 2e8a:0003.
   - A FAT volume labelled RPI-RP2 should be present.
   If it is not present, stop and tell me to hold BOOTSEL1, tap SW1/RUN (or
   unplug and replug while holding BOOTSEL1), and wait for RPI-RP2. Do not
   continue until RPI-RP2 is visible.

2. Obtain the repository if it is not already present:
   git clone https://github.com/naveenkumar-sudoai/Chill_vandu-BadUSB-.git
   cd Chill_vandu-BadUSB-
   If the repository is already present, use that checkout and check its
   status before changing anything. Do not overwrite user work.

3. Build the production firmware from source:
   cd Firmwere
   ./tools/bootstrap.sh
   # Run the next command only if arm-none-eabi-g++ is missing:
   ./tools/setup_toolchain_fedora.sh
   ./tools/build.sh
   Confirm that Firmwere/build/chill_vandu_firmware.uf2 exists. Do not build
   with CHILL_VANDU_AUTOPLAY_BROWSER_TYPE enabled for this task.

4. Verify that the mounted volume is the RP2040 bootloader (label RPI-RP2)
   and copy the production UF2 to the root of that volume:
   cp Firmwere/build/chill_vandu_firmware.uf2 <RPI-RP2_MOUNT>/
   sync
   The board will disconnect from the bootloader and reboot automatically.

5. Wait several seconds and verify the production device:
   - USB VID/PID should be 1209:5a10.
   - It should expose HID keyboard + CDC serial; no Mass Storage drive should
     appear while it is in Safe Idle.
   - On Linux, a CDC port such as /dev/ttyACM0 should appear.
   If it does not appear, do not repeatedly reflash. Report the kernel USB
   messages and ask me what the three LEDs are doing.

6. Report:
   - repository path and build result;
   - RPI-RP2 mount used and flash result;
   - enumeration result and CDC port;
   - any warnings or errors.
   Then give me the next-use instructions:
   - short-press a mode button, then hold it about 1.5 seconds to arm;
   - SW2 / GPIO20 = Mode 1, SW4 / GPIO19 = Mode 2, SW3 / GPIO18 = Mode 3;
   - Mode 3 exposes /chill_vandu/config; edit mode1.txt, mode2.txt, or
     system.txt, eject the drive, then exit;
   - Mode 2 supports ACTION=browser_type with URL, MESSAGE, OPEN_BROWSER=1,
     PRESS_ENTER=1 and HOST_OS=windows or linux, and ACTION=copy_pdfs with
     HOST_OS=windows or linux, a mounted microSD card, and AUTHORIZED=1.

CONSTRAINTS
- Use only the production firmware for normal setup. Bench/autoplay builds
  are separate and must not be flashed unless I explicitly request them.
- Do not format the microSD card and do not modify its files unless I ask.
- Do not change the KiCad project, README files, or repository history.
- Do not commit or push anything unless I explicitly ask.
- The board is for authorized demonstration and security testing on systems
  I own or have permission to test.

If the board fails enumeration, known hardware checks are the 12 MHz crystal
X1 and C16/C17 solder joints, USB series resistors R11/R12, ESD device D1,
the USB-A connector, and the 3V3/1V1 rails. Report the evidence before asking
for a reflash.
```

### Minimal three-button browser/PDF build

For a simpler bench variant without Mode 1 or the three-mode selection state
machine, build with:

```bash
cmake -S Firmwere -B Firmwere/build-simple -G Ninja \
  -DPICO_SDK_PATH="$PWD/Firmwere/.deps/pico-sdk" \
  -DPICO_TOOLCHAIN_PATH="$PWD/Firmwere/.deps/toolchain" \
  -DCHILL_VANDU_SIMPLE_BROWSER=ON
cmake --build Firmwere/build-simple -j
```

In that build:

- **SW2 / GPIO20** opens the configured page, types `MESSAGE`, and presses Enter.
- **SW4 / GPIO19** copies all PDFs from the host Documents folder to microSD.
- **SW3 / GPIO18** enters/exits the config/card-reader drive.

The MSC interface is always present in this variant, so entering/exiting
config does not reconnect the USB device. It never auto-fires.

The red LED blinks at 300 ms while the PDF copy action runs. This variant
also forces an SD initialization attempt even if card-detect is not asserted
and logs `SD_DIAG` results over CDC.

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
