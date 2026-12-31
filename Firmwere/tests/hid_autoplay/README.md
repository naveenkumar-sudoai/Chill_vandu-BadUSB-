# Disposable HID autoplay test image

This is **not** the production firmware.  It is a separate HID-only bench
image for an authorized Fedora GNOME machine.

On every USB enumeration it waits for the HID endpoint, then types:

1. `Alt+F2`
2. `ptyxis` + Enter (opens the GNOME terminal)
3. `mpv --no-resume-playback https://www.youtube.com/shorts/HPjGaGlF5XY` + Enter

Green LED = USB mounted and waiting.  Red LED = typing the sequence.  After
completion, blue LED = success and red LED = typing failed.

Requirements on the test host:

* Fedora GNOME with `ptyxis` installed (`/usr/bin/ptyxis`)
* `mpv` and `yt-dlp` installed (`/usr/bin/mpv`, `/usr/bin/yt-dlp`)
* US keyboard layout
* An authorized test machine; the image auto-types as soon as it enumerates

The production firmware in `Firmwere/` still cold-boots to Safe Idle and
never auto-fires.

## Build

From the `Firmwere` directory (the main build environment must already exist):

```bash
export FW="$PWD"
export TEST_BUILD="${TMPDIR:-/tmp}/chill_hid_autoplay_build"

cmake -S tests/hid_autoplay -B "$TEST_BUILD" -G Ninja \
  -DPICO_SDK_PATH="$FW/.deps/pico-sdk" \
  -DPICO_TOOLCHAIN_PATH="$FW/.deps/toolchain" \
  -DPICO_BOARD=chill_vandu_rev2
cmake --build "$TEST_BUILD" -j

"$FW/build/_deps/picotool/picotool" uf2 convert \
  "$TEST_BUILD/hid_autoplay.elf" "$TEST_BUILD/hid_autoplay.uf2" \
  --family rp2040 --platform rp2040
```

Flash `hid_autoplay.uf2` through the BOOTSEL bootloader.
