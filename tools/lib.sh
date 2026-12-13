# Shared helpers for the Phalanx tooling. Source after config.sh.

log()  { printf '\033[1;34m[phalanx]\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[phalanx]\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31m[phalanx]\033[0m %s\n' "$*" >&2; exit 1; }

require_tools() {
  [ -x "$ARDUINO_CLI" ] || die "arduino-cli missing. Run tools/setup.sh first."
  [ -x "$ESPTOOL" ]     || die "esptool missing. Run tools/setup.sh first."
}

# Group that owns the serial port (uucp on Debian/Arch, dialout on some distros).
serial_group() {
  stat -c '%G' "$SERIAL_PORT" 2>/dev/null || stat -f '%Sg' "$SERIAL_PORT" 2>/dev/null
}

can_open_port() {
  [ -r "$SERIAL_PORT" ] && [ -w "$SERIAL_PORT" ]
}

# Run a command that needs the serial port. If this session (or the harness)
# predates being added to the port's group, the group is not in our supplementary
# set, so re-run under sg/newgrp, which can adopt a group we're already eligible
# for without a full re-login.
run_on_device() {
  if can_open_port; then
    "$@"
    return $?
  fi

  [ -e "$SERIAL_PORT" ] || die "Serial port $SERIAL_PORT does not exist. Set SERIAL_PORT to the right device."

  local group
  group="$(serial_group)"

  if command -v sg >/dev/null 2>&1; then
    sg "$group" -c "$(printf '%q ' "$@")"
    return $?
  fi

  if command -v newgrp >/dev/null 2>&1; then
    # newgrp execs the login shell. `exec bash <script>` is valid in sh/bash/zsh/fish.
    local script rc
    script="$(mktemp)"
    printf '#!/usr/bin/env bash\nexec %s\n' "$(printf '%q ' "$@")" > "$script"
    chmod +x "$script"
    printf 'exec bash %s\n' "$script" | newgrp "$group"
    rc=$?
    rm -f "$script"
    return $rc
  fi

  warn "Cannot open $SERIAL_PORT (owned by group '$group', which this session lacks)."
  die  "Add yourself and start a new session: sudo usermod -aG $group $USER"
}
