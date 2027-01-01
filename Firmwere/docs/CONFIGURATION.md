# Configuration and CLI Reference

All runtime options are plain text in `/chill_vandu/config` on whichever
storage backend is active (microSD preferred, QSPI fallback otherwise).  No
recompilation is needed to change messages, delays, URLs, or backup policy.

## Parser rules

* Files are `KEY=VALUE`, one per line.
* Lines are limited by a whole-file maximum of 4096 bytes.
* A `#` starts a comment when it is the first non-space character of the line
  **or** when it follows a space/tab.  This preserves URL fragments such as
  `https://example.com/#frag`, but means `MESSAGE=Hello #world` is parsed as
  `Hello` followed by a comment.
* Leading/trailing spaces around keys and values are removed.  There is no
  quote/escape syntax; a value is the rest of the line subject to the comment
  rule.
* Keys are case-insensitive.  Values are case-sensitive except where noted
  (`ACTION`, `HOST_OS`).
* Unknown keys, missing values, out-of-range numbers, unsafe characters, or
  malformed lines make the **entire file** invalid.  That file's section
  falls back to its safe defaults; the other valid sections remain in use.
* Missing files use defaults and set a configuration warning.  Firmware never
  overwrites an existing invalid file; it only creates files that are
  missing.
* Duplicate keys are allowed; the last occurrence wins.  If any occurrence
  has an invalid value, the whole file is invalid.
* CRLF and LF line endings are accepted.

## Files and defaults

### `/chill_vandu/config/mode1.txt`

```
# Chill Vandu Rev 2.0 - Mode 1 action
ENABLED=1
MESSAGE=You are hacked!
DELAY_MS=10
OPEN_EDITOR=1
OPEN_DELAY_MS=1500
```

| Key | Default | Allowed |
|---|---|---|
| `ENABLED` | 1 | `0` or `1` |
| `MESSAGE` | `You are hacked!` | 1–192 printable ASCII characters; no newlines |
| `DELAY_MS` | 10 | 1–2000 ms inter-key delay |
| `OPEN_EDITOR` | 1 | `0` or `1`; opens Notepad on Windows / TextEdit on macOS. Linux requires `0` |
| `OPEN_DELAY_MS` | 1500 | 100–10000 ms wait after launching the editor |

`MSG` and `DELAY` are accepted aliases for `MESSAGE` and `DELAY_MS` (useful
for the CLI examples).  Typing uses the US HID keyboard layout; the target OS
keyboard layout should be US.  The firmware reads the HID Caps Lock LED
output report and compensates for it on alphabetic keys.

On Windows, `OPEN_EDITOR=1` types `Win+R`, `notepad`, Enter, waits
`OPEN_DELAY_MS`, then types `MESSAGE`.  On macOS it types `Cmd+Space`,
`TextEdit`, Enter, waits, then types `MESSAGE`.  It never deliberately opens
a shell.  If you set `OPEN_EDITOR=0`, pre-focus a text field/editor before
arming.

### `/chill_vandu/config/mode2.txt`

```
# Chill Vandu Rev 2.0 - Mode 2 action
ENABLED=1
ACTION=rickroll
URL=https://www.youtube.com/watch?v=dQw4w9WgXcQ
MESSAGE=Hello from Chill Vandu
OPEN_BROWSER=1
PRESS_ENTER=1
SOURCE_DIR=C:\TestDocs
DEST_DIR=/chill_vandu/backups
FILES=test1.txt,test2.txt
AUTHORIZED=0
DELAY_MS=15
OPEN_DELAY_MS=2500
```

| Key | Default | Allowed |
|---|---|---|
| `ENABLED` | 1 | `0` or `1` |
| `ACTION` | `rickroll` | `rickroll`, `backup_demo`, `browser_type` or `copy_pdfs` (case-insensitive) |
| `URL` | Rick Astley YouTube URL | length ≤255; must begin `http://` or `https://`; printable; no whitespace, `"`, `\`, backtick, `$` |
| `MESSAGE` | `Hello from Chill Vandu` | 1–192 printable ASCII characters; used by `browser_type` |
| `OPEN_BROWSER` | 1 | `0` or `1`; for `rickroll`, 1 opens/launches the browser, 0 types the URL into the focused address bar |
| `PRESS_ENTER` | 1 | `0` or `1`; for `browser_type`, press Enter after typing `MESSAGE` |
| `SOURCE_DIR` | `C:\TestDocs` | length ≤160; safe path characters; no `..`; re-checked as absolute `X:\...` Windows path when backup is armed |
| `DEST_DIR` | `/chill_vandu/backups` | must be under `/chill_vandu/backups`; safe path segments |
| `FILES` | `test1.txt,test2.txt` | comma-separated base names; ≤16 files, each ≤64 chars; no path separators; no `..`; spaces around commas are normalized |
| `AUTHORIZED` | 0 | must be `1` to arm `backup_demo` or `copy_pdfs` |
| `DELAY_MS` | 15 | 1–2000 ms inter-key delay |
| `OPEN_DELAY_MS` | 2500 | 100–10000 ms wait after launching the browser/application |

`DELAY` is accepted as an alias for `DELAY_MS`.

**`rickroll` launch behavior**

* Windows: `Win+R`, URL, Enter (or just the URL if `OPEN_BROWSER=0`).
* macOS: `Cmd+Space`, `Safari`, Enter, `Cmd+L`, URL, Enter (unless
  `OPEN_BROWSER=0`).
* Linux: `Alt+F2`, `xdg-open "<URL>"`, Enter (unless `OPEN_BROWSER=0`).

**`browser_type` behavior**

`browser_type` uses the same host-specific browser launch sequence as
`rickroll`, waits `OPEN_DELAY_MS` for the page to load, types `MESSAGE` with
the US HID layout, and presses Enter when `PRESS_ENTER=1`.  It requires
`OPEN_BROWSER=1`.  A typical configuration for ChatGPT is:

```
ACTION=browser_type
URL=https://chatgpt.com/
MESSAGE=Hello from Chill Vandu
OPEN_BROWSER=1
PRESS_ENTER=1
OPEN_DELAY_MS=10000
```

The page must have its text composer focused; `browser_type` does not click.
ChatGPT normally focuses its composer when the page loads.

**`copy_pdfs` behavior**

`copy_pdfs` is an authorized file-copy demonstration for Windows or Linux.
It requires:

* `HOST_OS=windows` or `HOST_OS=linux`
* `AUTHORIZED=1`
* a mounted microSD card

The firmware writes a helper script to `/chill_vandu/host` on the card,
exposes the card over USB MSC, waits for the host to mount it, and then types
one short launcher command.  The helper copies every `*.pdf` recursively from
the host Documents folder into `/chill_vandu/backups/pdfs-<timestamp>/`, opens
the source and destination folders, and writes `copy.log`.

**`backup_demo` authorization and files**

`backup_demo` starts only when all of these are true:

* `HOST_OS=windows`
* `AUTHORIZED=1`
* `SOURCE_DIR` is an absolute Windows directory (`C:\...`)
* a readable, FAT-mountable microSD is present
* `FILES` contains at least one allowlisted base name

The firmware generates two files under `/chill_vandu/host` on the card:

* `backup-demo.ps1` — PowerShell that copies only the allowlisted files from
  `SOURCE_DIR` into `${DEST_DIR}/<host timestamp>/` and writes a small
  `backup.log` there.
* `backup-demo.cmd` — a wrapper that invokes `backup-demo.ps1` with
  PowerShell execution-policy bypass.

It then exposes the card via MSC, waits `MSC_MOUNT_DELAY_MS` after host
enumeration, and types one short `cmd /c for ...` command to locate that
fixed helper path and run it.  It does **not** recurse, scan arbitrary
directories, or copy anything outside `FILES`.  Keep the board connected for
`BACKUP_WINDOW_MS` (default 30 s) so the host script can finish.  Windows may
display its standard warning for a script on removable media; that is a host
policy prompt, not a firmware error.  Cancel/exit only after the copy is
complete.

The folder timestamp is generated by the Windows helper from the host clock,
because the board has no RTC.  The device does not claim a wall-clock time.

### `/chill_vandu/config/system.txt`

```
# Chill Vandu Rev 2.0 - system configuration
HOST_OS=windows
CDC_ENABLED=1
LOG_TO_SD=1
SELECT_TIMEOUT_MS=15000
BACKUP_WINDOW_MS=30000
MSC_MOUNT_DELAY_MS=2500
```

| Key | Default | Allowed |
|---|---|---|
| `HOST_OS` | `windows` | `windows`, `macos`, `linux` |
| `CDC_ENABLED` | 1 | `0` disables the CLI/CDC log for new sessions and after reboot (the CDC interface still enumerates). An already-connected CLI session may finish and can still `SAVE` the change. |
| `LOG_TO_SD` | 1 | `0` disables the boot record in `/chill_vandu/logs/boot.log` |
| `SELECT_TIMEOUT_MS` | 15000 | 3000–120000 ms to wait for long-press confirmation |
| `BACKUP_WINDOW_MS` | 30000 | 5000–600000 ms MSC exposure after the backup helper is typed |
| `MSC_MOUNT_DELAY_MS` | 2500 | 500–15000 ms after USB re-enumeration before typing the backup command |

## Seeding and fallback

On a mounted filesystem, firmware creates:

```
/chill_vandu
/chill_vandu/config
/chill_vandu/backups
/chill_vandu/logs
/chill_vandu/host
```

It then creates any missing `system.txt`, `mode1.txt`, `mode2.txt` from the
defaults above.  Existing files are never overwritten.  If a default file had
to be created, the boot session reports a config warning (red 2-blink
pattern).  The next valid reload clears that warning.  A corrupt/invalid file
still produces the warning until the user fixes it.

The primary mounted volume is microSD.  If the SD is absent or cannot be
mounted, the 4 MiB QSPI fallback is used; the red LED blinks once.  If no
storage is available at all, it blinks three times.  Firmware never formats
a microSD card.  Use FAT or exFAT on the fallback volume; an unrecognized
fallback filesystem can be reformatted by firmware on the next mount attempt.

## CDC CLI

The CLI is available on the CDC ACM interface when `CDC_ENABLED=1`.  Open
the port with DTR asserted (e.g. 115200 8N1) and press Enter.  Commands are
case-insensitive; the config section and keys are also case-insensitive.

```
HELP
VERSION
STATUS
SHOW [MODE1|MODE2|SYSTEM]
GET <MODE1|MODE2|SYSTEM> <KEY>
SET <MODE1|MODE2|SYSTEM> <KEY>=<VALUE>
SAVE
RELOAD
DEFAULTS
```

Examples:

```
SET MODE1 MSG=Authorized test typing
SET MODE1 DELAY=10
SET MODE2 URL=https://example.com/demo
SET MODE2 ACTION=rickroll
SET SYSTEM HOST_OS=windows
SHOW MODE2
STATUS
SAVE
```

`SET` values use the same validators as the files and take effect in RAM
immediately.  They are not persistent until `SAVE`.  Configuration-changing
commands require Safe Idle or Editor mode.

### `SAVE` and ownership rules

* **Safe Idle:** `SAVE` writes all three files to the mounted volume
  immediately, then reloads them.
* **Editor:** the host may have the MSC volume mounted, so `SAVE` is refused
  until the host ejects the CHILLVANDU volume.  Eject it in the OS, then run
  `SAVE` over CDC.  The firmware then:
  1. unmounts the MSC bridge,
  2. remounts the same storage backend through FatFs,
  3. writes the configuration,
  4. re-exposes the volume,
  5. re-enumerates USB.
  The USB serial port may disappear/reappear during this sequence.  If the
  host had already resumed reading/writing the volume, the eject gate is
  cleared and `SAVE` refuses again.
* **Executing/selected:** `SAVE` is refused.

`RELOAD` is only available in Safe Idle.  `DEFAULTS` replaces RAM with the
safe defaults without saving; follow it with `SAVE` if desired.

`STATUS` reports the UI state, storage backend/mount state, USB mount state,
MSC descriptor/active/ejected flags, per-file config status, and host OS.

The CLI output is best-effort over CDC and can be truncated if the host stops
reading; the interface still works without any serial host attached.

## Error LED quick reference

Red LED in Safe Idle:

* 1 blink: using QSPI fallback because SD is absent/unmountable.
* 2 blinks: configuration problem or defaults freshly created.
* 3 blinks: no usable storage.
* 4 blinks: action failed to start/aborted (transient 2.5 s).

Mode colors are solid: red Mode 1, blue Mode 2, green Mode 3.  All status
LEDs are active-LOW.

## Reset/recovery notes

The 8 s watchdog resets a hung main loop into Safe Idle.  Normal SD/QSPI I/O
feeds the watchdog.  A USB host disconnect aborts the running action and
releases HID keys.  A removed/reinserted SD while an MSC volume is exposed is
deliberately treated as "media lost until Editor is exited and re-entered";
this prevents stale card state from being served to the host.
