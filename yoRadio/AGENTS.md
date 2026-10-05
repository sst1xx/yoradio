# AGENTS.md

## Project

ёRadio (yoRadio) — ESP32 web-radio firmware (version `YOVERSION` in
`src/core/options.h`). Audio via `ESP32-audioI2S` (I2S DAC) or `ESP32-vs1053_ext`
(VS1053 module). Supports ~28 display models, a touchscreen, encoders/buttons,
a web UI, Home Assistant/MQTT and Nextion. Universal for both Arduino IDE and
PlatformIO; all real code lives in `src/`.

## Repository and worktrees

- The Git root is the **parent** directory of this working tree
  (i.e. `$(git rev-parse --show-toplevel)`, one level above this `yoRadio/` checkout);
  the firmware itself is in `yoRadio/`. Sibling directories (`examples/`, `HA/`, `nextion/`, `images/`, `broken204/`)
  belong to the same repository but are out of scope unless the task says otherwise.
- Work is allowed in any branch.
- Before starting a new distinct functionality/fix, ask the user whether to use a
  separate Git worktree/branch or work in the current checkout, and proceed
  according to their answer. Do not mix unrelated changes in one worktree/branch.
- `AGENTS.md` and any `README.md` belong to the branch/worktree and must describe
  that worktree's current code.
- `.pi/` is agent configuration stored once in `yoRadio/`. Do not copy or symlink
  it into unrelated worktrees.
- Do not commit unless the user explicitly requests a commit ("commit" /
  "закоммить" / "сделай коммит"). Before committing, show `git status`,
  `git diff --stat`, propose a message, and ask for confirmation. Task completion
  alone is not a commit request.
- Do not install, upgrade, or remove packages/libraries/toolchains (PlatformIO
  packages, Arduino libraries, `brew`, etc.) without explicit user approval.
- Do not upload/flash firmware, perform OTA, or touch Wi-Fi credentials/settings
  on a real device without an explicit user request.

## Delegation policy

- The main session is a coordinator only. It reads context, plans, routes tasks,
  reviews results, and talks to the user. It does not itself write files, run
  builds, or run diagnostic commands for actual task work.
- All execution work (reading/scouting the codebase, editing code, running
  `pio run`/`pio check`, reviewing diffs, research) is delegated to project
  subagents defined in `.pi/agents/`:
  - `scout` — recon and compressed context before a change.
  - `worker` (aliases `developer`, `coder`, `implementer`, `develop`) — the only
    writer; makes edits.
  - `devops` — local build/diagnostic runner (`pio run -e esp32wrover`,
    `pio check -e esp32wrover`) via the local Ollama model.
  - `reviewer` — reviews diffs/plans before they are considered done.
  - `oracle`/`advisor`, `researcher`, `delegate` — decision consistency, research,
    and small read-only chores.
- The coordinator may still read a file directly for its own understanding while
  planning or reviewing a subagent's report, but must not perform the task's actual
  work (edits, builds, verification runs) itself when a subagent role for that work
  exists.
- Keep one writer (`worker`) per branch/worktree at a time; do not run overlapping
  writers on the same working tree.
- Coordinator decisions, final acceptance, user communication, and commit
  confirmation stay with the main session; they are never delegated.

## Stack

- Arduino framework, ESP32 with PSRAM (`espressif32@6.9.0`, Arduino core 2.0.17,
  board `esp32dev` + `-DBOARD_HAS_PSRAM -mfix-esp32-psram-cache-issue`, which is
  exactly the Arduino IDE board "ESP32 Wrover Module")
- PlatformIO project; single environment `esp32wrover` in `platformio.ini`
- PSRAM is assumed present: `psramFound()`/`ps_malloc` in `src/audioI2S/`,
  `src/displays/tools/psframebuffer.h`; m3u8 playlists require it.
- Partitions: `huge_app.csv` (3 MB app, no OTA slot); data partition 896 KB
  (0xE0000) at 0x310000, subtype `spiffs`, SPIFFS image built from `data/`.
- Most dependencies are **vendored inside `src/`**: `audioI2S`, `audioVS1053`,
  `AsyncWebServer`, `async-mqtt-client`, `ILI9488`, `SSD1322`, `ST7920`,
  `Adafruit_*` forks, `IRremoteESP8266`, `OneButton`, `yoEncoder`,
  `GT911_Touchscreen`, `LiquidCrystalI2C`. Do not replace them with registry
  libraries.
- `platformio.ini` declares a **superset** of the registry display libraries, so a
  display change is a one-line `DSP_MODEL` edit in `myoptions.h` and needs no
  `platformio.ini` edit. With `lib_ldf_mode = deep+` only libraries reachable from
  the active `#include` graph are compiled, so unused entries cost nothing in the
  firmware (measured: byte-identical to the old 3-library list) — only extra
  download/scan time on the first run. See **Local development** for the list.
- `yoRadio.ino` is an intentionally empty (comment-only) sketch — it exists only so
  Arduino IDE can open/compile the project. The real entry point is `src/main.cpp`.

## Configuration: `myoptions.h`

- `myoptions.h` holds the user's hardware/pin/locale settings. It lives in the
  firmware directory `yoRadio/`, beside `platformio.ini` and `yoRadio.ino` — **not**
  in the Git root one level up.
- It is **git-ignored but required** — `src/core/options.h` pulls it in via
  `#if __has_include("../../myoptions.h")`, which from `src/core/` resolves to
  exactly `yoRadio/myoptions.h`. The same relative path works for both Arduino IDE
  and PlatformIO.
- Never delete, overwrite, reformat, or regenerate it. Propose diffs to the user
  instead. The optional `mytheme.h` and `mqttoptions.h` sit in the same `yoRadio/`
  directory and follow the same rule.
- Defaults for everything not set there live in `src/core/options.h`.

## Local development

Build/check from `yoRadio/`:

```bash
pio run -e esp32wrover
pio check -e esp32wrover
```

Reference build sizes:

- `DSP_DUMMY` (default): RAM ~20.2%, Flash ~42.0%.
- `DSP_MODEL=DSP_SSD1306`: RAM 20.7% (67,956 / 327,680 bytes),
  Flash 45.4% (1,428,437 / 3,145,728 bytes).

PlatformIO installed via the standalone installer or an IDE extension may not put
`pio` on `PATH`. In that case use the venv path `~/.platformio/penv/bin/pio`; the
plain `pio ...` examples here and below assume it is resolvable.

### Build artifacts

Everything lands in `.pio/build/esp32wrover/`:

| File             | Flash offset | Notes                                        |
| ---------------- | ------------ | -------------------------------------------- |
| `bootloader.bin` | `0x1000`     |                                               |
| `partitions.bin` | `0x8000`     |                                               |
| `firmware.bin`   | `0x10000`    | the application image                         |
| `firmware.elf`   | —            | debug symbols only (~31 MB), never flashed    |
| `spiffs.bin`     | `0x310000`   | filesystem image, always 917,504 B (`0xE0000`)|

`spiffs.bin` is **not** produced by a plain `pio run` — it needs its own target
(mkspiffs always emits a full-partition-size image):

```bash
pio run -e esp32wrover -t buildfs    # builds spiffs.bin only, touches no device
pio run -e esp32wrover -t uploadfs   # builds and flashes it (explicit user request;
                                     # see the data-loss note in "Web UI assets")
```

`pio run -t clean` deletes `spiffs.bin` too, so rebuild it after a clean.
OTA via `http://<device-ip>/update` takes the two files in turn: `firmware.bin`,
then `spiffs.bin` (called `yoRadio.spiffs.bin` in the README).

### Display libraries

`platformio.ini` already lists a superset of the registry display libraries, so
switching displays is a one-line `DSP_MODEL` change in `myoptions.h`:

```
adafruit/Adafruit GFX Library
adafruit/Adafruit BusIO
adafruit/Adafruit ST7735 and ST7789 Library
adafruit/Adafruit SSD1306
adafruit/Adafruit SSD1305
adafruit/Adafruit SSD1327
adafruit/Adafruit SH110X
adafruit/Adafruit PCD8544 Nokia 5110 LCD library
adafruit/Adafruit ILI9341
arduino-libraries/LiquidCrystal      (parallel DSP_1602/2002/2004 only)
paulstoffregen/XPT2046_Touchscreen   (TS_MODEL_XPT2046 only)
```

plus `FS`, `SD`, `SD_MMC`. `lib_ldf_mode = deep+` keeps unused entries out of the
build; the superset is free in firmware size and only adds first-run
download/scan time.

These drivers are **vendored in `src/`** and need no registry entry: ILI9488/
ILI9486, SSD1322, ST7920, GC9106, GC9A01A, ILI9225, ST7796, the I2C character
LCDs (`LiquidCrystalI2C`), and the GT911 touchscreen.

`DSP_CUSTOM` includes `src/displays/displayCustom.h`, which does not exist in the
repo — it is user-supplied, and any external dependencies it needs must be added
to `lib_deps` manually.

PlatformIO auto-installs declared `lib_deps` on first run; do not add or change
dependencies without explicit approval. The display superset above is already
approved and in place, so routine display swaps need no new approval.

### Cyrillic font patch (glcdfont.c)

Adafruit GFX ships a stock `glcdfont.c` that is ASCII/CP437 only. yoRadio needs
the patched `fonts/glcdfont.c`, whose upper half holds CP1251 Cyrillic glyphs, or
`L10N_LANGUAGE = RU` renders garbage on GFX-based displays. The text path is
`utf8Rus()` (`src/displays/tools/utf8Rus.cpp`): it maps UTF-8 to single CP1251
bytes, which the built-in font must have glyphs for.

- PlatformIO: automatic via `extra_scripts = pre:scripts/patch_glcdfont.py`,
  which copies `fonts/glcdfont.c` over the libdep copy only when they differ.
- Arduino IDE: still manual — replace
  `Arduino/libraries/Adafruit_GFX_Library/glcdfont.c` by hand, per README.

The font is compiled into the firmware, so changing it needs a rebuild + reflash,
but no filesystem (`uploadfs`) re-upload.

### Web UI assets (data/www)

- No build pipeline and no uncompressed sources: upstream ships only pre-gzipped
  artifacts (`.html.gz`, `.js.gz`, `.css.gz`). `data/www/theme.css` is the one
  deliberately plain file (editable on-device).
- Edit cycle:

```bash
gunzip -c data/www/script.js.gz > /tmp/script.js
# edit /tmp/script.js
gzip -9 -n -c /tmp/script.js > data/www/script.js.gz
```

  `-n` matters: it keeps the mtime out of the gzip header and avoids gratuitous
  binary churn.
- Serving is automatic: `netserver.cpp` does `serveStatic("/", SPIFFS, "/www/")`,
  and the vendored `src/AsyncWebServer/WebHandlers.cpp` transparently tries
  `<path>.gz` and sets `Content-Encoding: gzip`. No per-file registration needed.
- The index page is not on the filesystem: `index_html` is a PROGMEM string in
  `src/core/netserver.h`.
- `_isFSempty()` in `src/core/config.cpp` hard-codes the required file list (11
  entries) and `reqiredFilesSize`. Adding/removing a `data/www` file **requires**
  updating that list, or the device boots into the Web Board uploader forever.
- Deploy: `pio run -e esp32wrover -t uploadfs` reflashes the whole filesystem; for a
  single file use `http://<device-ip>/webboard` (what the README recommends — it
  avoids wiping playlists/settings). A reflash wipes the data partition:
  `/data/playlist.csv` and `/data/wifi.csv` (Wi-Fi credentials) are lost, while all
  settings survive because `Config::store` lives in EEPROM/NVS, not the filesystem.
  `data/data/` is git-ignored, so a user's real playlist/wifi.csv are **not**
  recoverable from git — back them up before `uploadfs`.
- Review caveat: these files are binary to git, so `git diff` is useless and merge
  conflicts must be resolved decompressed — gunzip both sides and diff.

**Filesystem (RESOLVED):** the project is SPIFFS end-to-end — the firmware mounts
`SPIFFS.begin(true)` (`src/core/config.cpp:94`), the `huge_app.csv` data partition
has subtype `spiffs`, the README documents SPIFFS, and `platformio.ini` now sets
`board_build.filesystem = spiffs` to match. Do **not** flip it to littlefs without
also migrating the ~40 `SPIFFS` call sites in
`src/core/{config,netserver,telnet,commandhandler}.cpp` and the OTA `U_SPIFFS`
target — the mismatch silently formats the data partition.

Arduino IDE must keep working too: it compiles `yoRadio.ino` plus the whole `src/`
tree. Any change to the layout, include paths, or entry point must stay valid for
**both** build systems.

Uploading/monitoring touches real hardware and requires explicit user request:

```bash
pio run -e esp32wrover -t upload
pio run -e esp32wrover -t uploadfs
pio device monitor -b 115200
```

## Docker build

- `Dockerfile.platformio` (in `yoRadio/`) provides a minimal, reproducible
  PlatformIO build image pinned to `platformio==6.1.18`. It does not install
  or change any project dependencies beyond what `pio run` pulls in from
  `platformio.ini`.
- The old `docker-builder/` (Arduino CLI based builder) has been removed and
  is **not used anymore**; `Dockerfile.platformio` + PlatformIO is the only
  supported Docker build path.
- Build the image and run `esp32wrover` from the firmware directory `yoRadio/`,
  mounting the project and a persistent PlatformIO cache directory so
  packages/toolchains aren't re-downloaded on every run:

```bash
docker build -f Dockerfile.platformio -t yoradio-pio .

docker run --rm \
  -v "$PWD":/workspace \
  -v ~/.platformio-docker:/root/.platformio \
  yoradio-pio \
  pio run -e esp32wrover
```

- The image's default `CMD` already runs `pio run -e esp32wrover`, so the
  trailing command can be omitted for a plain build; override it (e.g. with
  `pio check -e esp32wrover`) to run other PlatformIO targets inside the
  container.

## Project layout

```
yoRadio/              # firmware directory (this checkout); all paths below are
                      # relative to it, not to the Git root one level up
yoRadio.ino           # empty sketch, Arduino IDE entry point only
platformio.ini        # single env: esp32wrover (ESP32 + PSRAM)
myoptions.h           # user settings, git-ignored but REQUIRED
src/
  main.cpp            # setup()/loop(), real entry point
  core/               # config, player, network, netserver, display, controls, telnet...
  displays/           # per-model display drivers + tools/
  plugins/            # optional features
  pluginsManager/     # plugin registration
  <vendored libs>/    # audioI2S, audioVS1053, AsyncWebServer, Adafruit_*, ...
data/                 # SPIFFS image source (web UI in data/www)
locale/               # translations
fonts/                # display fonts
```

## Low-resource / embedded constraints

- Target is a resource-constrained ESP32; avoid speculative abstractions, large
  buffers, or heavy dependencies. Audio runs in real time — do not add blocking
  work to the audio or display loops.
- Keep changes minimal and consistent with existing patterns in `src/core/` and
  `src/displays/`; do not refactor or reformat unrelated code.
- Do not "clean up" vendored third-party sources under `src/` — they are upstream
  forks and local edits must be deliberate and minimal.
- Display/audio code is heavily `#ifdef`-gated by `myoptions.h` values. A change
  that compiles for one `DSP_MODEL` may break another; state which configurations
  you verified.
- Verify compile-affecting changes with `pio run -e esp32wrover` (or
  `pio check -e esp32wrover` for static analysis) before reporting them as done, when
  the tool is available.
- Flag flash/RAM/partition-size concerns explicitly rather than guessing they are fine.
