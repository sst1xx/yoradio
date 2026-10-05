#!/usr/bin/env bash
# Build yoRadio (esp32wrover) inside the Dockerfile.platformio image, using the
# current checkout as the PlatformIO project (bind-mounted, not cloned/copied).
#
# Usage:
#   ./compile.sh                 # pio run -e esp32wrover
#   ./compile.sh check           # pio check -e esp32wrover
#   ./compile.sh <pio args...>   # any other `pio` subcommand/args
#
# Requires:
#   - Docker
#   - myoptions.h in the repo root (git-ignored, user-provided hardware config)
#
# Notes:
#   - PlatformIO cache persists in ~/.platformio-docker on the host across runs,
#     bind-mounted to the container's standard global PlatformIO home
#     (/root/.platformio).
#   - Some DSP_MODEL values (e.g. DSP_SSD1306) need external libraries
#     (Adafruit GFX/SSD1306/BusIO) that are not vendored in src/ and are not in
#     platformio.ini's lib_deps. If they are already installed in the host's
#     global PlatformIO library storage (~/.platformio/lib), this script
#     bind-mounts each of those library directories read-only directly into
#     the container's standard global library directory
#     (/root/.platformio/lib/<name>), i.e. as nested mounts on subpaths of the
#     already-mounted persistent PIO_CACHE_DIR volume. This is the path
#     PlatformIO's Library Dependency Finder already searches by default, so
#     no platformio.ini/myoptions.h changes or extra LDF env vars are needed.
#     lib_ldf_mode is already "deep+" in platformio.ini, so no LDF mode
#     override is needed either.

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

if ! command -v docker >/dev/null 2>&1; then
  echo "error: docker is not installed or not in PATH" >&2
  exit 1
fi

if ! docker info >/dev/null 2>&1; then
  echo "error: docker daemon is not reachable (is Docker running?)" >&2
  exit 1
fi

if [ ! -f myoptions.h ]; then
  echo "error: myoptions.h not found in $(pwd)" >&2
  echo "       it is git-ignored but required; see AGENTS.md" >&2
  exit 1
fi

IMAGE=yoradio-pio
PIO_CACHE_DIR="${PIO_CACHE_DIR:-$HOME/.platformio-docker}"
HOST_PIO_LIB_DIR="${HOST_PIO_LIB_DIR:-$HOME/.platformio/lib}"

mkdir -p "$PIO_CACHE_DIR"
PIO_CACHE_DIR="$(CDPATH= cd -- "$PIO_CACHE_DIR" && pwd)"
if [ -d "$HOST_PIO_LIB_DIR" ]; then
  HOST_PIO_LIB_DIR="$(CDPATH= cd -- "$HOST_PIO_LIB_DIR" && pwd)"
fi

docker build -f Dockerfile.platformio -t "$IMAGE" .

DOCKER_RUN_ARGS=(
  --rm
  -v "$PWD":/workspace
  -v "$PIO_CACHE_DIR":/root/.platformio
)

# Expose any already-installed external libraries (e.g. Adafruit_GFX_Library,
# Adafruit_SSD1306, Adafruit_BusIO) from the host's global PlatformIO library
# storage into the container's standard global library directory
# (/root/.platformio/lib), without touching platformio.ini/myoptions.h.
# /root/.platformio is already bind-mounted from PIO_CACHE_DIR above, so each
# library is mounted read-only on its own subpath (a nested mount) rather than
# mounting the whole host lib dir over /root/.platformio/lib, which would hide
# the persistent cache's own lib subdirectory. Harmless no-op if the host
# directory doesn't exist or has no library subdirectories.
if [ -d "$HOST_PIO_LIB_DIR" ]; then
  for lib_path in "$HOST_PIO_LIB_DIR"/*/; do
    [ -d "$lib_path" ] || continue
    lib_name="$(basename "$lib_path")"
    DOCKER_RUN_ARGS+=(-v "${lib_path%/}":"/root/.platformio/lib/$lib_name":ro)
  done
fi

PIO_ARGS=(run -e esp32wrover)
if [ "$#" -gt 0 ]; then
  if [ "$1" = "check" ]; then
    shift
    PIO_ARGS=(check -e esp32wrover "$@")
    set --
  else
    PIO_ARGS=("$@")
    set --
  fi
fi

exec docker run "${DOCKER_RUN_ARGS[@]}" "$IMAGE" pio "${PIO_ARGS[@]}"
