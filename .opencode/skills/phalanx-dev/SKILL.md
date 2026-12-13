---
name: Phalanx Firmware
description: Build, flash, and monitor the Phalanx ESP8266 VFD clock firmware, and work on its display or device-mode code. Use for compiling, uploading, or reading the serial console of this repo, or when changing DisplayBase / DisplayIV4 / DisplayIV6 / DisplayIV12, the device modes, or the display transitions.
---

# Phalanx firmware

Arduino sketch (ESP8266, board esp8285) driving VFD tubes. The active display is
selected by `DISPLAYTYPE_*` in `defines.h`. The hardware in this repo is Ameise,
an 8-tube IV-4 display (`DISPLAYTYPE_IV4`).

## Build, flash, monitor

Use the scripts in `tools/` (see `tools/README.md`). They install everything into
`.tools/`, so nothing is added system-wide.

```sh
tools/setup.sh                 # once: arduino-cli, esp8266 core, esptool venv
tools/build.sh                 # -> .tools/out/phalanx.ino.bin
tools/flash.sh --build         # compile then flash
tools/monitor.sh -t 10         # read the serial console (resets the board)
tools/monitor.sh -s '[TRANS] none'
```

Board options live in `tools/config.sh` and must match `.vscode/arduino.json`
(esp8285, 1MB flash / 64KB SPIFFS). Keep the FQBN in sync if that file changes.

Serial access: `tools/lib.sh` re-runs the esptool/monitor commands under `sg` or
`newgrp` when the port's group (`uucp`, or `dialout` on some distros) is missing
from the current session, which happens when the user was added to the group
after logging in. This is why the harness can flash without a re-login.

## Architecture

- `DisplayBase.h` is the interface (`ShiftCurrentTime`, `ShiftText`, `ShiftBlank`,
  `OnTick`, `OnTimer`, `SetTransition`).
- `DisplayShiftRegister` (`DisplayShiftRegister.h/.cpp`) is the shared base for
  the direct-drive displays. It owns the frame buffers, the timer-driven shift
  register refresh, the zero-frame dimming, and the transition engine. IV-4,
  IV-6, IV-12 derive from it and only supply layout and encoding: they fill
  `displayData` and call `PresentFrame()`.
- IV-4 packs 20 bits per tube into 20 bytes and adds text scrolling. IV-6 and
  IV-12 use one byte per tube; IV-6 rotates the time position and keeps its colon
  dot on, IV-12 is fixed. `InitializeBus()` holds GPIO12 low as an enable (the
  IV-4 needs it; dimming no longer uses the blank pin).
- Device modes (`DeviceModeNormal`, `Config`, `SerialText`, `Spotify`,
  `StockTicker`) are swapped in `setDeviceMode()` in `phalanx.ino`.
- Serial commands are handled in `handleCommand()`; a line starting with `[` is a
  command. `[MODE] normal|config|serial`, `[TRANS] fade|none`.

## Transitions

`DisplayShiftRegister::PresentFrame` picks per change, and the ISR runs it:

- At most `CrossFadeMaxBytes` bytes differ (`DisplayBytes / 2`): cross-fade. The
  ISR alternates the old and new frame as the duty ramps, so only the tubes that
  differ animate and the rest stay steady.
- More: a global fade through black, by blanking whole frames.

Both are timed off `millis()` from `AdvanceTransition`. `PresentFrame` skips the
fade out of a blank frame, so boot messages shown right before a blocking network
step aren't stuck invisible. IV-4 gates its text scroll on `IsTransitioning()`.

Tunables in `DisplayShiftRegister.h`: `CrossFadeDurationMs`, `CrossFadeLevels`,
`FadeOutDurationMs`, `FadeInDurationMs`, `PwmPeriod`.

## The timer ISR and SPI

The timer1 callback runs with interrupts forced off (`xt_rsil(15)` in the core's
`timer1_isr_handler`). Polling `SPIBUSY` there never returns, so a busy-wait
spins until the watchdog resets the chip. That is what the old IV-6/IV-12
`OnTimer` did (it called `SPI.transfer`, which busy-waits), and it is the cause
of the occasional reset.

The fix is not to avoid SPI in the ISR, but to avoid waiting: start the transfer
(write the SPI FIFO, set `USR`) and latch the result at the top of the next tick,
by which point it has completed. Verified on hardware: started == completed,
stuck == 0, over thousands of ticks. `DisplayShiftRegister::OnTimer` does this,
and it is why the refresh, dimming, and transitions can all live in the ISR.
