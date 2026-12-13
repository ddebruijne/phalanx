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
  `OnTick`, `OnTimer`, `SetTransition`). Each board implements it: `DisplayIV4`,
  `DisplayIV6`, `DisplayIV12`.
- IV-4 drives a shift register statically: `InternalShiftDigit` shifts a 20-bit
  digit into a 20-byte buffer, `CommitFrame` latches a frame over SPI from the
  main loop. IV-6 and IV-12 instead do all SPI from the timer ISR and blank by
  writing zero frames (see the warning below).
- Device modes (`DeviceModeNormal`, `Config`, `SerialText`, `Spotify`,
  `StockTicker`) are swapped in `setDeviceMode()` in `phalanx.ino`.
- Serial commands are handled in `handleCommand()`; a line starting with `[` is a
  command. `[MODE] normal|config|serial`, `[TRANS] fade|none`.

## Transitions (fades)

`DisplayIV4` animates content changes. See `PresentFrame` and `AdvanceTransition`.

- Small changes, at most `CrossFadeMaxTubes` tubes differ (the clock ticking):
  cross-fade. `AdvanceTransition` alternately latches the old and new frame each
  tick, so only the tubes that differ animate and the rest stay steady.
- Big changes (a mode switch, blanking): a global fade through black, using
  blank-pin brightness.

Three things that are easy to get wrong here:

1. Brightness is software PWM on the blank pin, `GPIO_Blank` (GPIO12). On this
   core GPIO12 is also HSPI MISO, so `SPI.begin()` takes the pin. `Initialize()`
   re-runs `pinMode(GPIO_Blank, OUTPUT)` after `SPI.begin()` to reclaim it. Remove
   that and the blank signal never reaches the pin.
2. SPI must stay in the main loop. The timer1 callback runs with interrupts
   forced off (`xt_rsil(15)` inside the core's `timer1_isr_handler`), and there
   the SPI busy bit never clears, so any polled transfer spins until the
   watchdog resets the chip. It is not about flash vs IRAM; a pure register
   write hangs the same way. See the trap section below.
3. `PresentFrame()` skips the fade out of a blank frame, so boot messages shown
   right before a blocking network step aren't stuck invisible.

Tunables in `DisplayIV4.h`: `CrossFadeDurationMs`, `CrossFadeLevels`,
`CrossFadeMaxTubes`, `FadeOutDurationMs`, `FadeInDurationMs`.

## Trap: never touch SPI from the timer ISR

Reproduced on hardware with a throwaway sketch (timer1 attached at 200us):

- ISR writes 20 register-level SPI bytes (`SPI1W0`, `SPI1CMD`) with no wait:
  runs fine, ~5000 ticks/s, no reset.
- The same writes with `while (SPI1CMD & SPIBUSY) {}` around them: hangs,
  watchdog reset.
- The library `SPI.transfer()` (flash resident, same busy-wait): hangs too.

The completion poll never returns because the callback runs with interrupts
disabled. So `OnTimer` must not touch SPI at all; only GPIO register writes (the
blank pin) are safe there.

This is why IV-6 and IV-12 dimming, which writes zero frames from `OnTimer`,
resets, and it is the leading suspect for the "occasional reset" bug in the
README. The fix is to move their SPI into the main loop like IV-4: latch frames
from the loop, use the timer only for the blank pin. Dimming then becomes
blank-pin PWM, so those boards need the blank pin (GPIO12) wired to the driver.
