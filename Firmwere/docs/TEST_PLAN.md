# Stage 4 — Test Plan

Two categories are recorded separately:

1. **Automated checks executed in this repository** (no board required).
2. **On-target bench tests** required on a physical Chill Vandu Rev 2.0
   board.  These were not executed in this implementation run because no
   board was attached.

## A. Automated checks already executed

| Check | How | Result |
|---|---|---|
| Pico SDK/TinyUSB/FatFs cross build | `tools/build.sh` (Pico SDK 2.3.1, TinyUSB 0.18, FatFs R0.15) | PASS, zero compiler warnings |
| UF2/ELF generation | build output | PASS: ~108 KiB `.bin`, ~215 KiB `.uf2` |
| Flash-region guard | post-build `tools/check_firmware_size.cmake` | PASS: image ends far below the 12 MiB fallback offset |
| Config defaults/parse/seed/save/reload | `tests/run_config_host_test.sh` (host C compiler + 1 MiB FatFs RAM disk) | PASS |
| Strict-invalid handling | host tests: bad bool/range/URL/traversal/unknown key | PASS |
| CRLF/comments/aliases/URL fragments | host tests | PASS |
| Stack-frame review | cross `-fstack-usage`; largest single frame ~1.2 KiB; deepest paths are configuration/file I/O | Reviewed; 4 KiB reserved stack judged adequate, but on-target stack stress is still recommended |

Host test command:

```bash
cd Firmwere
tests/run_config_host_test.sh
```

## B. Bench equipment

* Chill Vandu Rev 2.0 board.
* USB-A host cables/ports for Windows 10/11, a current Linux distro, and a
  macOS machine.  At least one host must be a normal desktop keyboard target.
* A known-good FAT32 microSD card (8–32 GB) and a card with no filesystem
  (to test fallback safety).
* A serial terminal program with DTR/asserted behavior.
* SWD probe optional (SWCLK/SWD/GND test pads) for recovery/debug.
* Stopwatch or serial timestamps for long-press/window measurements.
* A disposable secondary SD card and a Windows test directory containing
  known allowlisted files (e.g. `C:\TestDocs\test1.txt`, `test2.txt`).

## C. Test matrix

### C1. Cold boot, Safe Idle and LED privacy

| ID | Steps | Pass criteria |
|---|---|---|
| C1-01 | Power cycle board with no buttons held. | Only Safe Idle; no HID keystrokes; no automatic Mode 1/2; red error pattern only if storage/config warning applies. |
| C1-02 | Hold SW2, SW4 or SW3 during power-up; release after 3 s. | No mode is selected/armed and no payload fires. Release then short press works normally. |
| C1-03 | Check all LEDs immediately after reset. | All off except active error pattern; active-LOW pins driven HIGH when off. |
| C1-04 | Remove microSD, power cycle. | Boot completes; fallback used (1 blink); no payload. |
| C1-05 | Remove all storage (or hold fallback corrupted) and boot. | Safe Idle; 3-blink pattern; no hang; watchdog resets if forced exception. |

### C2. Buttons, debounce, selection, long press, cancel

| ID | Steps | Pass criteria |
|---|---|---|
| C2-01 | Short-press each mode button from Safe Idle. | Corresponding LED solid (red/blue/green); no payload yet. |
| C2-02 | Short-press selected button again (no long press). | Selection behavior stable; timeout still returns to Safe Idle. |
| C2-03 | In selected state, short-press another mode button. | Immediately returns to Safe Idle; no payload. |
| C2-04 | Hold selected button ~1.5 s, then release. | Mode arms exactly once; LED remains mode color during execution. |
| C2-05 | Bounce/rapidly tap a button (<40 ms) during idle. | No spurious selection/short event. |
| C2-06 | Hold a button 3–5 s in idle/selected states. | Long event generated once; no key repeat/firing. |
| C2-07 | Wait `SELECT_TIMEOUT_MS` after selection. | Returns to Safe Idle. |
| C2-08 | Short-press any mode button during Mode 1 typing. | Typing stops immediately, HID keys release, returns to Safe Idle. |
| C2-09 | Short-press any mode button during Mode 2 browser typing/wait. | Stops, releases keys, Safe Idle. |
| C2-10 | Short-press during Editor. | Exits Editor, re-enumerates without MSC, remounts config storage, green LED off/error pattern in Safe Idle. |

### C3. Mode 1 (red LED, SW2)

| ID | Steps | Pass criteria |
|---|---|---|
| C3-01 | Windows target, default config, arm Mode 1. | Notepad opens and receives `You are hacked!`; no shell window. |
| C3-02 | Set `DELAY_MS=100`, `MESSAGE=Slow test`; save and reload; repeat. | Typing visibly slower; message exact; no dropped/duplicated characters. |
| C3-03 | Set `OPEN_EDITOR=0`, pre-focus a text field; arm Mode 1. | Message types into focus; no launcher keys sent. |
| C3-04 | Set `MESSAGE=` with unsafe characters (`š`, newline, control). | Config file invalid -> defaults/2-blink warning, no typing weirdness. |
| C3-05 | Set `HOST_OS=linux`, `OPEN_EDITOR=1`; arm Mode 1. | Refuses to arm (action alert 4-blink), no shell command typed; `OPEN_EDITOR=0` works with pre-focused field. |
| C3-06 | Disconnect USB mid-typing. | Typing aborts within ~1.2 s, no stuck keys after reconnect. |
| C3-07 | Replug/repower and do not arm. | No automatic Mode 1 on power-up. |

### C4. Mode 2 browser (blue LED, SW4)

| ID | Steps | Pass criteria |
|---|---|---|
| C4-01 | Windows target, default `ACTION=rickroll`, arm Mode 2. | Default browser opens the configured URL; no other keys typed. |
| C4-02 | Change `URL` to a different `https` URL, save/reload/arm. | New URL is opened; config change requires no reflash. |
| C4-03 | Set `OPEN_BROWSER=0`, focus browser address bar, arm. | URL is typed into focus without `Win+R`/launcher. |
| C4-04 | Test macOS and Linux profiles with their launchers. | Safari/Spotlight path and `xdg-open` path work; no shell injection from URL (validation rejects unsafe chars). |
| C4-05 | Set `URL=file:///...` or `javascript:...`. | Config rejected; safe default used; no non-HTTP launch. |
| C4-06 | Cancel mid-launch. | HID keys release; Safe Idle. |

### C5. Mode 2 authorized backup demo

| ID | Steps | Pass criteria |
|---|---|---|
| C5-01 | Default `AUTHORIZED=0`, arm `backup_demo`. | Refused; no MSC switch/keys; action alert 4-blink; Safe Idle. |
| C5-02 | Set `HOST_OS=windows`, `AUTHORIZED=1`, allowlist `test1.txt,test2.txt`; arm. | Blue stays solid; USB re-enumerates with MSC; helper files appear in `/chill_vandu/host`; HID command runs. |
| C5-03 | After window, inspect `/chill_vandu/backups/<host timestamp>/`. | Exactly allowlisted files present; no unlisted/personal files; timestamp from host clock; `backup.log` present on card. |
| C5-04 | Put an unlisted file in `C:\TestDocs`. | It is not copied. |
| C5-05 | Set source directory to `C:\TestDocs\..\Users\...`. | Config rejected / backup refuses. |
| C5-06 | Set `HOST_OS=linux` with backup action. | Backup refuses without writing helpers or sending HID. |
| C5-07 | Cancel during re-enumeration or HID phase. | MSC disabled, USB re-enumerates without MSC, Safe Idle. |
| C5-08 | Remove microSD during the host copy. | Mode reports unsafe medium, exits; no further host access; no firmware overwrite. |
| C5-09 | Leave the copy running past `BACKUP_WINDOW_MS`. | This is operator error; the window is configurable up to 600 s.  Pass if window expiry cleanly removes MSC; document result. |
| C5-10 | Inspect host for prompts. | Only standard Windows script/AV prompts; no credential/UAC net access is requested by firmware. |

### C6. Mode 3 Editor / Programmer

| ID | Steps | Pass criteria |
|---|---|---|
| C6-01 | Arm Mode 3 with microSD present. | Green solid; HID silent; USB composite shows HID+CDC+MSC (new configuration descriptor after reenumeration); host mounts `/chill_vandu`. |
| C6-02 | Edit `mode1.txt` and `mode2.txt` from PC, eject, exit Editor (short press), re-arm Mode 1/2. | New values used without reflashing; config reload event occurs. |
| C6-03 | Repeat with no microSD. | QSPI fallback volume mounts on host (8192 sectors / 4 MiB); config edits persist across power cycles. |
| C6-04 | Arm Mode 3 with SD inserted late (after boot). | Entry prefers SD after refresh; if insertion is not stable, exit/re-enter confirms switch. |
| C6-05 | In Editor, press keys on host. | No HID input is generated by the board. |
| C6-06 | Eject host volume from OS, then use CDC `SAVE` after `SET`. | Firmware saves and re-enumerates; config reloads; host can remount. |
| C6-07 | Do not eject host volume, then use CDC `SAVE`. | Command refuses with the eject message; no filesystem write race. |
| C6-08 | Short-press exit Editor while host has volume mounted. | Mode safely tears down; host may report removal. Verify next FS mount is consistent; use OS eject to reduce risk. |
| C6-09 | Reset/power-cycle while in Editor. | Cold boot Safe Idle; no HID firing; config remains. |
| C6-10 | Missing `/chill_vandu/config` directory on boot. | Firmware recreates layout/defaults and warns (2 blinks); no crash. |

### C7. microSD and QSPI storage

| ID | Steps | Pass criteria |
|---|---|---|
| C7-01 | Insert FAT32 card with `/chill_vandu` files; boot. | SD backend; config loaded from card; no fallback blink. |
| C7-02 | Remove card while idle. | After debounce (250 ms) fallback mounts; 1-blink warning; no crash. |
| C7-03 | Reinsert card while idle. | Rearm/retry picks SD; config reloads; warning clears. |
| C7-04 | Insert unformatted card. | Firmware does not format it; falls back to QSPI; retries every ~5 s; card data untouched. |
| C7-05 | Remove card while Editor MSC is mounted. | Host access fails; CLI status shows media unavailable; after exit/re-entry (with card present) storage re-initializes. |
| C7-06 | Corrupt fallback boot sector (SWD/erase 0x00C00000 region); boot without SD. | Fallback reformatted once; boots to defaults/2-blink warning; SD still untouched if present. |
| C7-07 | Fill/format card from host in Editor. | Host edits visible after Editor exit; firmware never auto-formats the SD. |
| C7-08 | Remove card during Mode 1/2 browser (HID-only) action. | Config already in RAM; action continues/aborts only on USB loss; storage event reloads after returning idle. |

### C8. USB enumeration and coexistence

| ID | Steps | Pass criteria |
|---|---|---|
| C8-01 | Plug into Windows/Linux/macOS from cold boot. | Device enumerates; HID keyboard + CDC serial present; no MSC in Safe Idle. |
| C8-02 | Inspect Device Manager/lsusb/`system_profiler SPUSBDataType`. | One composite device with HID+CDC; no yellow bang; unique serial string; correct VID/PID (development placeholder noted). |
| C8-03 | Enter Editor. | Device disconnects/re-enumerates; MSC appears; CDC port may re-enumerate; HID remains silent. |
| C8-04 | Exit Editor. | Re-enumerate to HID+CDC only; MSC disappears cleanly. |
| C8-05 | Remove/replug board during mode selection/executing. | Safe Idle after reconnect; no auto payload. |
| C8-06 | Verify RP2040-E5 restriction. | GPIO15 is never toggled as USB workaround; if a host shows enumeration errata, record it as a hardware limitation. |

### C9. CDC CLI and persistence

| ID | Steps | Pass criteria |
|---|---|---|
| C9-01 | Connect terminal in Safe Idle; `HELP`, `STATUS`, `SHOW`. | Banner/prompt; correct mode/storage/config/USB fields. |
| C9-02 | `SET MODE1 MSG=Hello`, `SET MODE1 DELAY=20`, `SHOW MODE1`. | RAM changes reflected; persisted only after `SAVE`. |
| C9-03 | `SAVE` in Safe Idle; power-cycle. | Values persist; reload shows them. |
| C9-04 | `RELOAD` after external file change. | Config reflects file; LED warning updates. |
| C9-05 | `DEFAULTS` then `SAVE`. | Safe defaults restored and persisted. |
| C9-06 | Invalid SET (range, URL, unknown key). | Error message; g_config unchanged. |
| C9-07 | Unplug/replug CDC while CLI inactive. | Firmware works without serial host; no blocking. |
| C9-08 | Set `CDC_ENABLED=0`, `SAVE`, then disconnect/reconnect (or reboot). | The active session can finish the SAVE; a new session/reboot is silent while the CDC interface still enumerates. |
| C9-09 | `SAVE` in Editor without eject. | Refused as specified. |
| C9-10 | `SET` while selected/executing. | Refused; no race with active payload. |

### C10. Safety, reset, bootloader and recovery

| ID | Steps | Pass criteria |
|---|---|---|
| C10-01 | Hold BOOTSEL1 at power-up. | RP2040 ROM USB bootloader appears (RPI-RP2); firmware does not run Safe Idle. Release + power-cycle returns to firmware. |
| C10-02 | Press SW1 (RUN) during payload. | Resets; cold boot Safe Idle; no auto-fire. |
| C10-03 | Force a hang (SWD) and let watchdog expire. | Board resets; boot log records watchdog reset; Safe Idle. |
| C10-04 | Remove/attach USB host during HID typing. | Keys release; abort within grace timeout; clean reconnect. |
| C10-05 | Power-cycle while SD write in progress. | Parser falls back safely; no crash; no SD auto-format. |
| C10-06 | Leave J1 I²C/OLED disconnected. | Boot and all modes work; no blocking/I²C scan hang. |
| C10-07 | Short-circuit/short removal of SD or other fault. | Watchdog resets eventual hang; fallback/defaults after reboot. |
| C10-08 | Boot with both mode buttons held + BOOTSEL? | BOOTSEL hardware behavior wins; normal boot ignores held mode buttons until release. |

### C11. Optional I²C status

The Rev 2.0 firmware revision intentionally does not run an OLED driver.
Confirm only that GPIO16/17 are left as safe inputs with pull-ups and that
all modes work with nothing attached or an arbitrary I²C device attached.
Future OLED support must not block boot when the bus is absent.

## D. Regression evidence to capture

For each bench run record:

* board serial/visual Rev 2.0 ID and firmware git commit;
* host OS and version;
* `lsusb -v`/Device Manager report showing interfaces/endpoints;
* screenshots/video of Mode 1/2 typing and LED states;
* SD directory listing after backup demo, including file hashes of copied
  allowlisted files;
* `boot.log` contents after a normal and watchdog reset;
* evidence of cold-boot Safe Idle with a button held;
* timing for 1.5 s long-press, 30 s backup window, watchdog reset, USB
  re-enumeration.

## E. Known untested/bench limitations

* No physical board or microSD was attached during this implementation run.
* The PIO SPI SD driver and QSPI flash format path are compile-reviewed and
  host-tested only at the config layer; they require actual-card validation
  (including slow SDSC, SDHC, SDXC/exFAT cards).
* The Windows backup helper requires real Windows to validate the Run
  command, PowerShell execution-policy bypass, and removable-media prompt.
* RP2040-E5 variant hosts may show enumeration quirks because the standard
  GPIO15 workaround cannot be used on this board.
* The exact microSD socket CD polarity follows the verified schematic/spec
  (present = LOW); verify on the assembled board.  If a particular socket
  is wired opposite, do not invert in software without hardware review.
