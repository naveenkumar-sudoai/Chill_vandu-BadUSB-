# FUN_troll bench firmware

This is a separate, disposable HID-only bench image for an authorized lab /
guest machine. It is not part of the production firmware and does not use the
SD card, production config files, storage, or USB MSC.

## Hardware controls

- **GPIO20 / SW2** arms the demo, and pressing it again stops it.
- **GPIO19 / SW4** arms the one-shot Notepad message (10 seconds later).
- **Red LED**: plugged in, USB mounted, ready.
- **Green LED**: armed / active.
- **Blue LED**: GPIO19 Notepad one-shot is pending/running.

## Behavior

After GPIO20 is pressed:

1. Wait `TROLL_ARM_DELAY_MS` (default 30 seconds).
2. Run a repeating 15-second cycle:
   - `0 s → 15 s`: random gibberish typing + mouse jiggle/clicks
   - `5 s → 10 s`: repeated `Alt+F4`
   - `10 s`: fake “Windows Update” message box
3. Repeat until GPIO20 is pressed again or the board is unplugged.

GPIO19 does not depend on the random prank state. Pressing it immediately
pauses the random prank, waits 10 seconds, then opens Notepad and types:

```text
hey kid how are u doing look behind you kiddo
```

and repeatedly zooms the text in with `Ctrl+Plus`.

After the Notepad script finishes, the random prank resumes automatically.

This is HID-only. It cannot detect Chrome/LTspice or any other application,
cannot block the physical keyboard or mouse, and cannot run truly hidden.
Those limitations are why the demo uses scripted HID actions instead.

## Configuration

Edit [troll_config.h](troll_config.h):

```text
TROLL_ARM_DELAY_MS
TROLL_EFFECT_DURATION_MS
TROLL_ALTF4_OFFSET_MS
TROLL_ALTF4_DURATION_MS
TROLL_POPUP_OFFSET_MS
TROLL_RUN_LIMIT_MS
TROLL_ALTF4_INTERVAL_MS
TROLL_MOUSE_STEP_MS
TROLL_NOTEPAD_DELAY_MS
TROLL_NOTEPAD_ZOOM_STEPS
```

There is no SD card requirement. Rebuild after changing the header.

## Build

```bash
cd Firmwere
cmake -S fun_troll -B build-fun-troll -G Ninja \
  -DPICO_SDK_PATH="$PWD/.deps/pico-sdk" \
  -DPICO_TOOLCHAIN_PATH="$PWD/.deps/toolchain" \
  -DCMAKE_C_FLAGS='-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft -ftls-model=local-exec' \
  -DCMAKE_CXX_FLAGS='-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft -ftls-model=local-exec'
cmake --build build-fun-troll -j
```

Output:

```text
Firmwere/build-fun-troll/fun_troll.uf2
```

## Flash

Hold **BOOTSEL1**, tap **SW1/RUN**, wait for `RPI-RP2`, copy the UF2 to the
drive, and sync.

This image enumerates as `1209:5a14` with a single composite HID interface:
keyboard report ID 1 and mouse report ID 2.

Use only on a machine you own or a guest lab machine you are explicitly
authorized to test.
