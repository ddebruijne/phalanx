#!/usr/bin/env bash
# Install the local toolchain: arduino-cli, the ESP8266 core, and an esptool venv.
# Everything lands in .tools/ (gitignored); nothing is installed system-wide.
set -euo pipefail

source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
source "$SKETCH_DIR/tools/lib.sh"

mkdir -p "$TOOLS_DIR"

# --- arduino-cli -----------------------------------------------------------
if [ ! -x "$ARDUINO_CLI" ]; then
  case "$(uname -m)" in
    x86_64|amd64) ARCH=Linux_64bit ;;
    aarch64|arm64) ARCH=Linux_ARM64 ;;
    armv7l|armv6l) ARCH=Linux_ARMv7 ;;
    *) die "Unsupported architecture: $(uname -m). Install arduino-cli manually." ;;
  esac
  url="https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_${ARCH}.tar.gz"
  log "Downloading arduino-cli ($ARCH)..."
  tmp="$(mktemp -d)"
  curl -fsSL --max-time 180 -o "$tmp/cli.tar.gz" "$url"
  tar -xzf "$tmp/cli.tar.gz" -C "$tmp" arduino-cli
  mv "$tmp/arduino-cli" "$ARDUINO_CLI"
  rm -rf "$tmp"
else
  log "arduino-cli already present."
fi
"$ARDUINO_CLI" version

# --- esptool in a venv -----------------------------------------------------
if [ ! -x "$ESPTOOL" ]; then
  log "Creating esptool venv..."
  python3 -m venv "$VENV_DIR"
  "$VENV_DIR/bin/pip" install --quiet --upgrade pip esptool
else
  log "esptool venv already present."
fi
"$ESPTOOL" version

# --- ESP8266 core ----------------------------------------------------------
if ! "$ARDUINO_CLI" core list 2>/dev/null | grep -q "esp8266:esp8266[[:space:]]*$ESP8266_CORE_VERSION"; then
  log "Installing esp8266 core $ESP8266_CORE_VERSION..."
  "$ARDUINO_CLI" core update-index
  "$ARDUINO_CLI" core install "esp8266:esp8266@$ESP8266_CORE_VERSION"
else
  log "esp8266 core $ESP8266_CORE_VERSION already installed."
fi

log "Setup complete. Try: tools/build.sh"
