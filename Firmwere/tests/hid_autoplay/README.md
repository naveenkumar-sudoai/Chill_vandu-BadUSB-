# Disposable HID autoplay test image

This is **not** the production firmware.  It is a separate HID keyboard +
relative-mouse bench image for an authorized Fedora GNOME machine.

On every USB enumeration it waits for the HID endpoint, then types:

1. `Alt+F2`
2. `xdg-open https://www.youtube.com/shorts/HPjGaGlF5XY` + Enter

That opens the URL in the default browser.  No terminal or mpv is involved.

After a 3 s browser settle delay it then:

3. Homes the mouse to the top-left corner.
4. Walks the pointer to the center of the 1920x1080 desktop: (960, 540).
5. Left-clicks to start playback.

The click is intentionally a **left** click.  A right click opens the browser
or YouTube context menu and does not start playback.  To change it, edit
`AUTOPLAY_CLICK_BUTTON` in `autoplay.c`.

Green LED = USB mounted and waiting.  Red LED = typing the sequence.  After
completion, blue LED = success and red LED = typing failed.

Requirements on the test host:

* Fedora GNOME with `xdg-open` installed (`/usr/bin/xdg-open`)
* A configured default browser
* US keyboard layout
* A 1920x1080 desktop (the center/screen constants are in `autoplay.c`)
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
