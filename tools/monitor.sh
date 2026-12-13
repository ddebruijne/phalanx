#!/usr/bin/env bash
# Stream serial output from the board, optionally sending command lines.
#
#   tools/monitor.sh                      monitor until Ctrl+C
#   tools/monitor.sh -t 10                capture 10 seconds of boot output
#   tools/monitor.sh -s '[TRANS] none'    send a command, then monitor
#
# Note: opening the port resets the board, so a plain run usually shows a boot log.
set -euo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
source "$SKETCH_DIR/tools/lib.sh"

[ -x "$VENV_PYTHON" ] || die "Toolchain missing. Run tools/setup.sh first."

# Collect -b/--baud here; everything else is forwarded to the python monitor.
BAUD="$SERIAL_BAUD"
forward=()
while [ $# -gt 0 ]; do
  case "$1" in
    -b|--baud) BAUD="$2"; shift 2 ;;
    *) forward+=("$1"); shift ;;
  esac
done

run_on_device "$VENV_PYTHON" "$SKETCH_DIR/tools/serial_monitor.py" \
  "$SERIAL_PORT" --baud "$BAUD" "${forward[@]}"
