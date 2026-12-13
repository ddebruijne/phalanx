#!/usr/bin/env bash
# Compile the Phalanx sketch. Output: .tools/out/phalanx.ino.bin
set -euo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
source "$SKETCH_DIR/tools/lib.sh"

require_tools

mkdir -p "$BUILD_DIR" "$OUT_DIR"

log "Compiling ($FQBN)"
"$ARDUINO_CLI" compile \
  --no-color \
  --fqbn "$FQBN" \
  --build-path "$BUILD_DIR" \
  --output-dir "$OUT_DIR" \
  "$SKETCH_DIR"

[ -f "$APP_BIN" ] || die "Build finished but $APP_BIN was not produced."
log "Built $(basename "$APP_BIN") ($(stat -c '%s' "$APP_BIN") bytes)"
