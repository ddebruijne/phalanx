# Shared configuration for the Phalanx build/flash/monitor tooling.
# Source this file; do not execute it directly.

# Serial port the board is on. Override with SERIAL_PORT env var.
SERIAL_PORT="${SERIAL_PORT:-/dev/ttyUSB0}"
SERIAL_BAUD="${SERIAL_BAUD:-115200}"

# Board + options, matching .vscode/arduino.json (esp8285, 1MB/64KB SPIFFS).
FQBN="esp8266:esp8266:esp8285:xtal=80,vt=flash,exception=disabled,stacksmash=disabled,ssl=all,mmu=3232,non32xfer=fast,ResetMethod=nodemcu,CrystalFreq=26,eesz=1M64,led=2,sdk=nonosdk_190703,ip=lm2f,dbg=Disabled,lvl=None____,wipe=none,baud=115200"
ESP8266_CORE_VERSION="3.1.2"

# Repo layout. TOOLS_DIR holds downloaded/installed tooling and is gitignored.
SKETCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_DIR="$SKETCH_DIR/.tools"
BUILD_DIR="$TOOLS_DIR/build"
OUT_DIR="$TOOLS_DIR/out"
SKETCH_NAME="phalanx"
APP_BIN="$OUT_DIR/$SKETCH_NAME.ino.bin"

ARDUINO_CLI="$TOOLS_DIR/arduino-cli"
VENV_DIR="$TOOLS_DIR/venv"
VENV_PYTHON="$VENV_DIR/bin/python"
ESPTOOL="$VENV_DIR/bin/esptool"
