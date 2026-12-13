#!/usr/bin/env bash
# Compile the Phalanx sketch. Output: .tools/out/phalanx.ino.bin
set -euo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
source "$SKETCH_DIR/tools/lib.sh"

require_tools

# Keep a separate object cache per display so switching boards can't reuse a
# stale compile. The output binary is shared; the last build wins.
if [ -n "${DISPLAY:-}" ]; then
  BUILD_DIR="$BUILD_DIR-$DISPLAY"
fi

mkdir -p "$BUILD_DIR" "$OUT_DIR"

build_props=()
extra_flags=""
if [ -n "${DISPLAY:-}" ]; then
  log "Display type: $DISPLAY"
  extra_flags+="-DDISPLAYTYPE_${DISPLAY}"
fi
if [ -n "${DEFINES:-}" ]; then
  log "Extra defines: $DEFINES"
  extra_flags+=" ${DEFINES}"
fi
if [ -n "$extra_flags" ]; then
  build_props+=(--build-property "build.extra_flags=${extra_flags}")
fi

log "Compiling ($FQBN)"
"$ARDUINO_CLI" compile \
  --no-color \
  --fqbn "$FQBN" \
  --build-path "$BUILD_DIR" \
  --output-dir "$OUT_DIR" \
  "${build_props[@]}" \
  "$SKETCH_DIR"

[ -f "$APP_BIN" ] || die "Build finished but $APP_BIN was not produced."
log "Built $(basename "$APP_BIN") ($(stat -c '%s' "$APP_BIN") bytes)"
