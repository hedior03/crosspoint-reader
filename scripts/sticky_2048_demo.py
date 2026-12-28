#!/usr/bin/env python3
"""Send one bounded 2048 demo command to an explicitly chosen Sticky USB port."""

import argparse
import time

COMMANDS = {
    "open": "OPEN",
    "start": "START",
    "left": "MOVE LEFT",
    "right": "MOVE RIGHT",
    "up": "MOVE UP",
    "down": "MOVE DOWN",
    "undo": "UNDO",
    "state": "STATE",
    "back": "BACK",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Sticky USB bridge port")
    parser.add_argument("action", choices=COMMANDS)
    parser.add_argument("--confirm-reset", action="store_true",
                        help="confirm a pending New Game prompt (start only)")
    args = parser.parse_args()
    if args.confirm_reset and args.action != "start":
        parser.error("--confirm-reset requires start")
    command = "START CONFIRM" if args.confirm_reset else COMMANDS[args.action]

    import serial

    with serial.Serial(port=None, baudrate=115200, timeout=0.25, write_timeout=1) as port:
        port.dtr = port.rts = False
        port.port = args.port
        port.open()
        port.reset_input_buffer()
        port.write(f"CMD:2048 {command}\n".encode("ascii"))
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            line = port.read_until(b"\n", 256)
            if line.startswith(b"2048 ") and line.endswith(b"\n"):
                print(line.decode("ascii", errors="replace").strip())
                return int(line.startswith(b"2048 ERR"))
    parser.exit(1, "No reply. Check the development image and foreground screen.\n")


if __name__ == "__main__":
    raise SystemExit(main())
