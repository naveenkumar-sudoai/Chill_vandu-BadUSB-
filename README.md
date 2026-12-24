<!-- boardrepo-badge:v1 -->
[![View on BoardRepo](https://boardrepo.com/badge/github.svg?v=2)](https://boardrepo.com/b/9800ce51-c66c-4f14-ac92-de0277003300?ref=github-readme)
<!-- /boardrepo-badge:v1 -->

# Chill Vandu Rev 2.0 — RP2040 Custom USB Interface Board

Chill Vandu is a compact, custom RP2040-based BadUSB board for USB security research and HID experimentation. Designed in KiCad under Navelect, it features USB-C, microSD (4-bit SDIO), 16 MB QSPI flash, three mode buttons, and three status LEDs.

The board supports switching between multiple firmware builds on the same hardware.

## 📋 Project Status
- [x] Component selection & LCSC verification
- [x] Custom symbols, footprints, and 3D models
- [x] Schematic capture (ERC: 0 errors)
- [x] PCB layout & routing
- [x] Gerber, BOM & CPL generation
- [x] Submitted to JLCPCB for fabrication & assembly
- [ ] Receive assembled boards
- [ ] Hardware bring-up & validation

## 🛠️ Technical Specifications
* **MCU:** RP2040, QFN-56 (`C2040`).
* **Power:** 500 mA LDO LW5433A23E (`C20630445`), upgraded from the 200 mA XC6206 to accommodate SD card write bursts.
* **USB:** USB-C 16-pin HRO TYPE-C-31-M-12 (`C165948`), 5.1 kΩ CC pulldowns, 27 Ω series resistors on D+/D−, and USBLC6-2SC6 (`C7519`) ESD protection.
* **Storage:** W25Q128JVSIQ 16 MB QSPI flash (`C97521`) and SHOU HAN TF PUSH microSD slot (`C393941`).
* **User I/O:** 3 mode buttons, BOOTSEL and RESET buttons, and red, green, and blue status LEDs.
* **LED circuit:** Direct GPIO drive to reduce BOM cost and board size.
* **Expansion:** 4-pin I²C breakout (SDA, SCL, 3V3, GND) for future display integration. Through-holes only on this revision.
* **Debugging:** 3 SWD test points (SWCLK, SWDIO, GND).
* **Firmware:** USB HID and Mass Storage support, with multiple firmware builds selectable on the same board.

## 💻 Tools Used
* KiCad 10
* easyeda2kicad
* JLCPCB

## 🔗 References
* Raspberry Pi Hardware Design with RP2040
* JLCPCB Fabrication Toolkit
