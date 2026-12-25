# Stage 2 — Architecture Design

## Project tree and module boundaries

```
Firmwere/
  CMakeLists.txt              Pico SDK build, custom board, image-size guard
  pico_sdk_import.cmake       SDK import helper
  main.c                      boot order + cooperative main loop
  board/
    chill_vandu_rev2.h        Pico SDK board definition (flash size, defaults)
    board.h / board.c         verified pin map + safe GPIO initialization
  config/
    config.h / config.c       defaults, strict parser, seed, save, validation
  storage/
    sd_spi.c / sd_spi.h       PIO SPI transport
    sd_card.c / sd_card.h     SD SPI protocol (init, CSD, CMD17/CMD24)
    storage_flash.c/.h        QSPI fallback volume + 4 KiB write-back cache
    diskio.c                  FatFs drive 0=SD, drive 1=QSPI fallback
    storage.c / storage.h     mount policy, hot-plug, MSC ownership bridge
  ui/
    button.c / button.h       debounce + short/long press events
    led.c / led.h             active-low LEDs + error blink patterns
    ui.c / ui.h               Safe Idle / select / armed / editor state machine
  usb/
    tusb_config.h             HID + CDC + MSC composite configuration
    usb_descriptors.c         two configuration descriptors, strings
    usb.c / usb.h             init, task, mode-aware descriptor switching
    hid_keyboard.c/.h         US boot-keyboard mapping + HID callbacks
    usb_cdc.c / usb_cdc.h     buffered CDC TX/RX transport
    cdc_cli.c / cdc_cli.h     optional configuration CLI
    usb_msc.c / usb_msc.h     TinyUSB MSC callbacks -> storage bridge
  modes/
    action.h                  cooperative action result type
    hid_player.c / .h         non-blocking key/text/wait script player
    mode1_action/             safe text demonstration
    mode2_action/             browser demo + authorized backup demo
    mode3_editor/             safe Editor/Programmer mode
  logging/
    logging.c / logging.h     CDC logging + boot.log record
  third_party/
    fatfs/                    FatFs R0.15 sources + license
    pico_pio_spi/             Pico SDK pio/spi example (BSD-3)
  tools/
    bootstrap.sh              Pico SDK + TinyUSB into .deps
    setup_toolchain_fedora.sh optional local C++ frontend
    build.sh                  configure/build
    check_firmware_size.cmake flash-region overlap guard
  tests/
    config_host_test.c        host-side config/FatFs tests
    run_config_host_test.sh
  docs/
    HARDWARE.md ARCHITECTURE.md CONFIGURATION.md TEST_PLAN.md
```

## Boot order and cooperative model

There is no RTOS.  All work is single-threaded and cooperative:

1. `chill_board_init()` sets LEDs off, button/CD inputs with internal
   pull-ups, SD CS idle high, and leaves QSPI/BOOTSEL pins alone.
2. `config_init()` fills RAM with safe defaults.
3. The watchdog is enabled (8 s, paused when a debugger is attached).
4. Logging/CDC/USB-MSC/HID modules initialize.
5. `storage_init()` mounts microSD if possible, otherwise formats/mounts the
   QSPI fallback if necessary.  FatFs I/O feeds the watchdog.
6. TinyUSB initializes in Full Speed device mode.
7. `ui_init()` seeds missing config files, reloads configuration, and enters
   **Safe Idle**.  The selected mode is cleared.
8. The main loop services USB, storage hot-plug, CDC, UI, CLI, LEDs and the
   watchdog.  Every operation is time-sliced or has bounded timeouts.

No long HID wait or "sleep" blocks the loop: Mode 1/2 scripts are advanced by
`hid_player_task()`, and Mode 2 backup waiting is a small state machine.

## Button/LED state machine

States:

| State | Meaning | LED |
|---|---|---|
| `SAFE_IDLE` | default; cold boot state; no payload | all off, or red error pattern |
| `MODE_SELECTED` | short press selected a mode, waiting for long press | mode LED solid |
| `EXECUTING` | Mode 1/2 payload is running | mode LED solid |
| `EDITOR` | Mode 3, HID silent, MSC exposed | green solid |

Events:

* **Debounce:** 40 ms stable sampling on each active-LOW button.
* **Short press:** press + release before 1.5 s.  In Safe Idle it selects a
  mode; in `MODE_SELECTED` a short press on a *different* button cancels to
  Safe Idle; in `EXECUTING`/`EDITOR` any short press cancels/returns to Safe
  Idle.
* **Long press:** emitted once at 1.5 s while held.  Only a long press on the
  *selected* button arms that mode.
* **Selection timeout:** default 15 s (`SELECT_TIMEOUT_MS`), then Safe Idle.
* **Cold-boot guard:** a button already held at power-up is ignored until it
  is released.  This is on top of the fact that long press is the only arm
  action, so cold boot can never fire automatically.
* **Cancel:** Modes 1/2 abort and release all HID keys; Mode 2 backup also
  tears down the MSC interface; Mode 3 exits Editor and remounts storage.

LED error patterns (red, repeated):

* 1 blink — SD absent/unusable, QSPI fallback in use
* 2 blinks — config missing/invalid or defaults were created
* 3 blinks — no usable storage
* 4 blinks — action failed to start/aborted

The transient action error takes priority for its 2.5 s display; otherwise
the persistent storage/config warning is shown in Safe Idle.  Selected and
active modes show their solid color.

## USB coexistence strategy

The composite device always contains:

* HID boot keyboard — interface 0, EP IN `0x81`, 1 ms interval.
* CDC ACM — interfaces 1–2 with IAD, notif EP `0x82`, data OUT `0x03`, data
  IN `0x83`.

The **MSC interface (interface 3, OUT `0x04`, IN `0x84`) is added only when
needed**.  `g_usb_include_msc` selects between two static configuration
descriptors.  A descriptor change performs a deliberate 80 ms detach/attach
and waits for a fresh `tud_mount_cb` before action code treats USB as ready.
This avoids endpoint aliasing, stale host driver state, and simultaneous
HID/MSC surprises.

Mode 1/2 browser: HID + CDC only.  Mode 3 and Mode 2 backup: HID + CDC + MSC.
In Editor mode the HID interface remains enumerated but no report is ever
generated, so the "keyboard" is silent.  The CDC interface is also used for
the optional CLI/log.

The HID report is a standard 8-byte boot keyboard report using TinyUSB's
US-layout ASCII table.  Key press, hold, release, inter-key delay and
per-character state are non-blocking.  A host disconnect stops the payload
and releases the keyboard report after a short grace timeout; it does not
hold a key indefinitely.

### Mode-aware MSC and host cache safety

Firmware never mounts a FatFs volume while the host owns the MSC volume:

* Editor entry: FatFs is used to seed/reload, then unmounted before
  `storage_msc_begin()`.
* Editor exit: MSC is ended/flushed, descriptor re-enumerates without MSC,
  then FatFs is remounted and configuration reloaded.
* Mode 2 backup: the generated helper files are written, FatFs is unmounted,
  the SD is exposed, and a HID command launches the helper.
* The CLI's `SAVE` in Editor requires the host to eject the volume first
  (the `tud_msc_start_stop_cb` eject flag is cleared if any subsequent host
  read/write occurs).  The device then saves and re-enumerates.

This is why the CLI's SAVE is gated; it prevents firmware writes racing a
host-mounted filesystem.

## Storage strategy and fallback

`storage_refresh()`:

1. Unmounts any mounted FatFs volume.
2. If the card-detect input is present, calls `sd_card_init()` and tries
   `f_mount("0:")`.  A failed mount **never formats the SD card**.
3. Otherwise (or on mount failure) mounts `"1:"`; if the fallback has no
   filesystem it formats `FM_FAT | FM_SFD` once and mounts it.
4. Records SD vs QSPI-fallback as the current backend and signals UI to
   reload configuration if needed.

Card detect is debounced for 250 ms.  A present-but-unmountable card is
retried every 5 s; a card I/O fault is retried every 2 s.  Hot-plug is
disabled while an MSC volume is exposed to the host.

The fallback volume is 4 MiB at QSPI offset 12 MiB, exported as 8192
512-byte sectors.  It uses a 4 KiB write-back cache in SRAM so eight
512-byte sectors share one erase/program.  Flush points: block switch,
`CTRL_SYNC`, SCSI WRITE10 completion, un-exposing the volume, and
unmounting.  The build-time image-size guard prevents firmware from growing
into this region.

While the SD backend is exposed as MSC, card-removal detection marks the
media lost and clears SD initialization; reinsertion requires leaving and
re-entering Editor/backup mode, ensuring no stale sector count or card
identity is reused.

## Configuration flow

Three files are parsed independently.  Each file is loaded into a temporary
configuration that starts from defaults.  Any unknown key, malformed line,
out-of-range value, or unsafe character invalidates the whole file; that
file's section falls back to defaults while other valid sections remain
usable.  Missing files also fall back to defaults.  The parser never
overwrites an invalid user file; `config_seed_missing()` only creates
missing files.  Existing configs can be reloaded on storage mount changes and
when Editor exits.

The parser and CLI share the same validators.  Secrets/paths are constrained:

* URLs must be `http(s)://` with safe printable characters.
* `FILES` accepts up to 16 comma-separated base names, rejects path
  separators and `..`, and normalizes spaces around commas.
* `DEST_DIR` must be under `/chill_vandu/backups`.
* `SOURCE_DIR` rejects traversal and is re-checked as an absolute Windows
  path by the Windows helper generator.

## Watchdog and recovery

The RP2040 watchdog runs at 8 s (paused on debug).  The main loop feeds it;
disk I/O feeds it per sector/block, so formatting/programming the QSPI
fallback or a long SD write does not reset the board.  A hung loop resets
into Safe Idle.  The boot log records whether the reset reason was watchdog
or power-on.  USB disconnect aborts an action; SD faults are isolated by the
fallback and retry policy.  Reset via `SW1` and BOOTSEL entry are hardware
features and are never deliberately driven by firmware.

## Mode implementation boundaries

* **Mode 1** builds a static HID step script, starts the player, and aborts
  on USB loss/cancel.  No shell commands are generated.
* **Mode 2** has a rickroll script path and a backup state machine path.
  Backup validation, PowerShell generation, mount-delay waiting, typing the
  launcher, the host window and MSC teardown are all separate states.
* **Mode 3** owns only the storage/USB transition.  It sets no HID reports;
  config editing happens through the host MSC filesystem or the shared CLI.
* **HID player** is storage-agnostic and used by both action modes.
* **CLI** can read status in any CDC-connected state; configuration-changing
  commands require Safe Idle/Editor.  `SAVE` follows the ownership rules
  above.

## Safety summary

* Cold boot = Safe Idle; no auto-fire, even with a button stuck.
* Default payloads are non-destructive text/browser demonstrations.
* Backup demo is allowlist-only, Windows-only, and explicitly authorized.
* SD card is never auto-formatted.
* HID is silent in Safe Idle and Editor.
* Host and firmware never share a mounted FatFs volume simultaneously.
* No credentials, persistence, stealth, or exfiltration features exist.
