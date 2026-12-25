# Stage 1 — Hardware Analysis Confirmation

This is the verified Rev 2.0 map used by the firmware.  GPIOs, polarities and
peripheral ownership were treated as fixed and were not invented.

## MCU, clock, power, USB

| Item | Value |
|---|---|
| MCU | Raspberry Pi RP2040, LQFN-56 (`U3`) |
| Crystal | 12 MHz (`X1`, X322512MSB4SI), C16/C17 27 pF, R15 1 kΩ on XOUT |
| 3V3 rail | U2 LW5433A23E 500 mA LDO; RP2040 1.1 V internal regulator decoupled by C18/C19 100 nF and C20 1 µF |
| USB connector | USB-A male AM90 through-hole (`USB2`), USB 1.1 Full Speed |
| USB data | `RP_USB_DP` = package pin 47, `RP_USB_DN` = package pin 46 — dedicated USB pins, not GPIOs |
| USB protection | D1 USBLC6-2SC6; R11/R12 27 Ω series |
| Power source | USB-A VBUS only; no onboard battery |

Consequences:

* Cold boot always enters Safe Idle.  There is no battery-backed state that
  could arm a mode automatically.
* The USB device is Full Speed (12 Mbit/s).
* The firmware uses the native RP2040 USB D+/D− pins; they are not routed
  through the GPIO matrix and cannot conflict with microSD GPIOs.

## QSPI flash (`U1`: W25Q128JVSIQTR, 16 MiB)

| Signal | GPIO | Package pin |
|---|---|---|
| `QSPI_SS` | GPIO0 | 56 |
| `QSPI_SCLK` | GPIO1 | 52 |
| `QSPI_SD0` | GPIO2 | 53 |
| `QSPI_SD1` | GPIO3 | 55 |
| `QSPI_SD2` | GPIO4 | 54 |
| `QSPI_SD3` | GPIO5 | 51 |

`QSPI_SS` (GPIO0) is shared with `BOOTSEL1` through R1 1 kΩ to GND and has a
10 kΩ pull-up R2 to 3V3.  Holding BOOTSEL1 at reset/power-up puts the
RP2040 ROM into USB bootloader mode.  Application code must never drive or
reconfigure GPIO0; the Pico SDK flash driver owns it.  This firmware's
application code does not touch it.

The Pico SDK is built with `PICO_FLASH_SIZE_BYTES = 16 MiB`.  A 4 MiB
fallback configuration volume is reserved at flash byte offset `0x00C00000`
(12 MiB) through `0x00FFFFFF`.  The firmware-image size check fails the
build if the image would reach that region.  The BOM's W25Q128JV is
compatible with the W25Q080-compatible boot2 stage 2 selected by the board
header.

### RP2040-E5 USB workaround restriction

The SDK's RP2040-E5 USB enumeration workaround ("force D+ low") requires
using GPIO15.  GPIO15 is the microSD chip-select here.  Therefore:

* `PICO_RP2040_USB_DEVICE_ENUMERATION_FIX` is explicitly 0.
* Firmware never repurposes GPIO15 for USB.

If a particular host exhibits the RP2040-E5 enumeration quirk on this board,
the hardware fix is not available without changing the SD chip-select.  This
is a documented hardware/errata limitation, not a firmware bug.

## microSD socket (`Card1`: TF-PUSH, 4-bit SDIO / SPI capable)

| Signal | GPIO | Board note |
|---|---|---|
| `SD_CD` | GPIO9 | card detect; **no external pull-up** — internal pull-up enabled |
| `SD_CLK` | GPIO10 | PIO SPI SCK |
| `SD_CMD` | GPIO11 | PIO SPI MOSI; R6 10 kΩ pull-up to 3V3 |
| `SD_D0` | GPIO12 | PIO SPI MISO; R7 10 kΩ pull-up |
| `SD_D1` | GPIO13 | R8 10 kΩ pull-up; unused in 1-bit SPI |
| `SD_D2` | GPIO14 | R9 10 kΩ pull-up; unused in 1-bit SPI |
| `SD_D3` | GPIO15 | PIO SPI CS; R10 10 kΩ pull-up |

Decoupling: C1 100 nF + C2 10 µF on Card1 VDD.

Confirmed limitations:

* RP2040 has no native SDIO controller.  This firmware uses a **PIO SPI**
  engine on PIO0 state machine 0 (SCK/MOSI/MISO = GPIO10/11/12) and a
  GPIO-driven chip-select on GPIO15.  It runs at 400 kHz for identification
  and 8 MHz for single-block data transfers.
* Card detect is treated as active-LOW: the socket switch pulls GPIO9 to GND
  with a card seated, and the firmware enables the internal pull-up.
* Only D0 (MISO) is used for data; D1 and D2 are configured as inputs with
  internal pull-ups and never driven.  D3 is CS.
* There is no card power switch and no hardware write-protect input.  The
  firmware never auto-formats a microSD card.  Card removal invalidates the
  media; in Editor/backup MSC mode the media is marked unusable until the
  user exits and re-enters that mode.
* Only single-block CMD17/CMD24 transfers are used.  This is sufficient for
  configuration files and the backup-demo file sizes; it is not a
  high-throughput video/storage driver.

## Buttons

All are TS-1187A-B-A-B, active-LOW to GND, no external pull-ups; internal
pull-ups are enabled.  Switch numbering is non-linear:

| Switch | Function | GPIO | Firmware behavior |
|---|---|---|---|
| `SW2` | Mode 1 | GPIO20 | active-LOW |
| `SW4` | Mode 2 | GPIO19 | active-LOW |
| `SW3` | Mode 3 (Editor) | GPIO18 | active-LOW |
| `BOOTSEL1` | ROM bootloader | GPIO0 | never touched by firmware |
| `SW1` | RUN reset | RUN pin 26 | hardware reset; never touched |

## Status LEDs

All are active-LOW (anode → 3V3, cathode → resistor → GPIO; GPIO LOW = ON).

| LED | GPIO | Resistor | Package |
|---|---|---|---|
| `LEDRED1` | GPIO26 | R3 330 Ω | 0603 |
| `LEDBLUE1` | GPIO25 | R4 100 Ω | 0603 |
| `LEDGREEN1` | GPIO24 | R5 100 Ω | 0805 |

The green LED is the physically larger 0805 part; the firmware treats all
three identically (direct GPIO, active-LOW, off = driven HIGH).

## Optional I²C header `J1`

| Pin | Signal |
|---|---|
| 1 | GND |
| 2 | 3V3 |
| 3 | SDA = GPIO16 (R17 4.7 kΩ pull-up) |
| 4 | SCL = GPIO17 (R16 4.7 kΩ pull-up) |

The header is optional and may be unpopulated.  Firmware initializes GPIO16
and GPIO17 as inputs with pull-ups and requires no device on the bus.  No
OLED driver is enabled in this firmware revision; the board boots and all
modes work with nothing attached.  The pins are reserved so a future I²C
status peripheral can be added without reworking the pin map.

## SWD test pads

| Pad | RP2040 pin |
|---|---|
| `TPSWCLK1` | SWCLK (package pin 24) |
| `TPSWD1` | SWD (package pin 25) |
| `TPGND1` | GND |

Known silkscreen typo: the leftmost and middle pads are both labeled
`SWCLK_TP`; the leftmost pad is actually SWDIO.  This does not affect
firmware.

## Unused GPIOs

GPIO6–8, GPIO21–23, and GPIO27–29 are unconnected.  The firmware does not
configure or drive them.

## Additional board-level limitations

* **No RTC or battery.**  Firmware cannot know wall-clock time.  The backup
  demo's `<timestamp>` directory is generated by the authorized Windows
  helper using the host clock; the firmware only uses monotonic uptime.
* **No VBUS sense.**  VBUS is present whenever the board is powered; there is
  no separate VBUS GPIO and no battery path.
* **USB-A connector on Rev 2.0.**  This firmware follows the verified Rev 2.0
  hardware table (USB-A male AM90).
* **No SDIO 4-bit mode.**  The socket has 4-bit signal pulls, but this
  implementation deliberately uses 1-bit PIO SPI.
* **No hardware RNG requirement / no external flash chip-select conflict.**
  The Pico SDK flash driver owns GPIO0–5.

## Confirmation checklist

* [x] Buttons active-LOW, internal pull-ups on GPIO18/19/20 and GPIO9.
* [x] LEDs active-LOW on GPIO24/25/26.
* [x] `QSPI_SS`/`BOOTSEL1` shared on GPIO0 and never interfered with.
* [x] microSD pinout and CD polarity accounted for.
* [x] PIO-based SPI used because RP2040 has no SDIO controller.
* [x] Optional I²C left safe and unused.
* [x] 0805 green LED, SWD silkscreen typo, and no-battery/no-RTC constraints noted.
* [x] RP2040-E5 workaround disabled to preserve GPIO15/CS.
