# FUN_troll bench firmware

This is a separate, disposable HID-only bench image for an authorized lab /
guest machine. It is not part of the production firmware and does not use the
SD card, production config files, storage, or USB MSC.

## Hardware controls

- **GPIO20 / SW2** arms the demo, and pressing it again stops it.
- **GPIO19 / SW4** arms the one-shot Notepad message (10 seconds later).
- **Red LED**: plugged in, USB mounted, ready.
- **Green LED**: armed / active.

## Behavior

After GPIO20 is pressed:

1. Wait `TROLL_ARM_DELAY_MS` (default 30 seconds).
2. Every `TROLL_ACTION_INTERVAL_MS` (default 5 seconds), start a random
   15-second effect subset:
   - random gibberish typing
   - repeated `Alt+F4`
   - mouse jiggle / clicks
   - sometimes all three together
   - occasionally a fake “Windows Update” message box, beeps, or `Win+PrtScn`
3. Run until GPIO20 is pressed again or the board is unplugged.

GPIO19 does not depend on the random prank state. After 10 seconds it opens
Notepad, types:

```text
hey kid how are u doing look behind you kiddo
```

and repeatedly zooms the text in with `Ctrl+Plus`.

This is HID-only. It cannot detect Chrome/LTspice or any other application,
cannot block the physical keyboard or mouse, and cannot run truly hidden.
Those limitations are why the demo uses random actions and random input instead.

## Configuration

Edit [troll_config.h](troll_config.h):

```text
TROLL_ARM_DELAY_MS
TROLL_ACTION_INTERVAL_MS
TROLL_ACTION_JITTER_MS
TROLL_EFFECT_DURATION_MS
TROLL_RUN_LIMIT_MS
TROLL_ALTF4_INTERVAL_MS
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

This image enumerates as `1209:5a14` with keyboard + mouse HID interfaces.

Use only on a machine you own or a guest lab machine you are explicitly
authorized to test.
