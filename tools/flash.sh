#!/usr/bin/env bash
# Flash the compiled firmware to the board.
#
#   tools/flash.sh            flash .tools/out/phalanx.ino.bin
#   tools/flash.sh --build    compile first, then flash
#   tools/flash.sh path.bin   flash a specific binary
set -euo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
source "$SKETCH_DIR/tools/lib.sh"

require_tools

DO_BUILD=0
BIN="$APP_BIN"
for arg in "$@"; do
  case "$arg" in
    --build|-b) DO_BUILD=1 ;;
    *) BIN="$arg" ;;
  esac
done

if [ "$DO_BUILD" = 1 ]; then
  "$SKETCH_DIR/tools/build.sh"
fi

[ -f "$BIN" ] || die "No binary at $BIN. Run tools/build.sh (or pass --build)."

log "Flashing $BIN to $SERIAL_PORT @ $SERIAL_BAUD"
run_on_device "$ESPTOOL" \
  --chip esp8266 \
  --port "$SERIAL_PORT" \
  --baud "$SERIAL_BAUD" \
  write-flash 0x0 "$BIN"

log "Flash complete."
