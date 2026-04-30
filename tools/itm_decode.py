#!/usr/bin/env python3
"""
Decode ITM SWO byte stream and print text from stimulus port 0.

Input is expected to be raw ITM packets (for example from OpenOCD TPIU output
with formatter disabled).
"""

from __future__ import annotations

import argparse
import sys
import time
from typing import BinaryIO


def decode_itm_stream(stream: BinaryIO, port: int) -> None:
    """Decode and print ITM stimulus packets from selected port."""
    sync = 0

    while True:
        b = stream.read(1)
        if not b:
            time.sleep(0.01)
            continue

        header = b[0]

        # Sync packets contain multiple 0x00 bytes ending with 0x80.
        if header == 0x00:
            sync += 1
            continue
        if header == 0x80 and sync >= 5:
            sync = 0
            continue
        sync = 0

        size_code = header & 0x3
        if size_code == 0:
            # Not a source packet with payload bytes.
            continue

        payload_size = 1 << (size_code - 1)  # 1,2,4 bytes
        channel = (header >> 3) & 0x1F

        payload = stream.read(payload_size)
        if len(payload) != payload_size:
            continue

        if channel != port:
            continue

        for ch in payload:
            if ch == 0:
                continue
            sys.stdout.write(chr(ch))
        sys.stdout.flush()


def main() -> int:
    parser = argparse.ArgumentParser(description="Decode raw ITM stream")
    parser.add_argument(
        "--fifo",
        default="/tmp/itm.fifo",
        help="Path to FIFO/raw ITM byte stream (default: /tmp/itm.fifo)",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=0,
        help="ITM stimulus port to decode (default: 0)",
    )
    args = parser.parse_args()

    try:
        with open(args.fifo, "rb", buffering=0) as stream:
            decode_itm_stream(stream, args.port)
    except KeyboardInterrupt:
        return 0
    except FileNotFoundError:
        print(f"ITM input not found: {args.fifo}", file=sys.stderr)
        print("Create it first: mkfifo /tmp/itm.fifo", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
