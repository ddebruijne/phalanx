# tools/

Local build, flash, and monitor scripts for the Phalanx firmware. Everything
installs into `.tools/` (gitignored), nothing system-wide.

## First time

```sh
tools/setup.sh
```

Downloads `arduino-cli` into `.tools/`, installs the `esp8266` core, and creates
a venv with `esptool`.

## Compile

```sh
tools/build.sh
```

Output: `.tools/out/phalanx.ino.bin`.

## Flash

```sh
tools/flash.sh            # flash the last build
tools/flash.sh --build    # compile, then flash
```

## Monitor

```sh
tools/monitor.sh                      # stream until Ctrl+C (resets the board)
tools/monitor.sh -t 10                # capture 10s, e.g. a boot log
tools/monitor.sh -s '[TRANS] none'    # send a command, then monitor
```

The firmware treats a line starting with `[` as a command. Useful ones:
`[MODE] normal`, `[MODE] serial`, `[MODE] config`, `[TRANS] fade`, `[TRANS] none`.

## Configuration

Defaults live in `tools/config.sh`. Override with environment variables:

```sh
SERIAL_PORT=/dev/ttyACM0 tools/flash.sh
```

The board options match `.vscode/arduino.json` (esp8285, 1MB flash / 64KB
SPIFFS). Keep the FQBN in sync if that file changes.

## Serial permissions

The scripts re-run themselves under `sg` or `newgrp` when the port belongs to a
group this session lacks, which happens when you were added to `uucp` (or
`dialout`) after logging in. If neither is available:

```sh
sudo usermod -aG uucp "$USER"   # then start a new login session
```
