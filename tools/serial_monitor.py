#!/usr/bin/env python3
"""Serial monitor/console for Phalanx.

Streams the board's serial output, optionally sending command lines first (the
firmware reads lines starting with '[' as commands, e.g. '[TRANS] fade').
When stdout is a terminal it also forwards typed lines to the board.
"""
import argparse
import sys
import threading
import time

import serial


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("port")
    ap.add_argument("-b", "--baud", type=int, default=115200)
    ap.add_argument("-t", "--seconds", type=float, default=0.0,
                    help="stop after N seconds (0 = run until interrupted)")
    ap.add_argument("-s", "--send", action="append", default=[],
                    metavar="LINE", help="send a line to the board (repeatable)")
    ap.add_argument("--no-reset", action="store_true",
                    help="attach without rebooting the board first")
    args = ap.parse_args()

    ser = serial.Serial(args.port, args.baud, timeout=0.2)

    if not args.no_reset:
        # Hard reset into normal boot, the way esptool does it:
        # DTR high -> GPIO0 high (normal boot), pulse RTS -> EN low then release.
        ser.setDTR(False)
        ser.setRTS(True)
        time.sleep(0.1)
        ser.setRTS(False)

    # Let the board settle after the reset before sending anything.
    time.sleep(0.3)
    for line in args.send:
        ser.write((line + "\n").encode())
        time.sleep(0.05)

    stop = threading.Event()

    def pump_stdin() -> None:
        for line in sys.stdin:
            ser.write(line.encode())
            ser.flush()
        stop.set()

    if sys.stdin.isatty():
        threading.Thread(target=pump_stdin, daemon=True).start()

    deadline = time.time() + args.seconds if args.seconds > 0 else None
    try:
        while not stop.is_set():
            chunk = ser.read(4096)
            if chunk:
                sys.stdout.write(chunk.decode(errors="replace"))
                sys.stdout.flush()
            if deadline and time.time() >= deadline:
                break
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
