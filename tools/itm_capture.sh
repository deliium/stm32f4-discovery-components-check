#!/usr/bin/env bash
set -euo pipefail

TRACECLK_HZ="${TRACECLK_HZ:-16000000}"
SWO_HZ="${SWO_HZ:-2000000}"
ITM_PORT="${ITM_PORT:-0}"
FIFO_PATH="${FIFO_PATH:-/tmp/itm.fifo}"
ELF_PATH="${1:-blink.elf}"

if ! command -v openocd >/dev/null 2>&1; then
  echo "openocd not found in PATH" >&2
  exit 1
fi

if ! command -v nc >/dev/null 2>&1; then
  echo "nc (netcat) not found in PATH" >&2
  exit 1
fi

if [[ ! -f "$ELF_PATH" ]]; then
  echo "ELF file not found: $ELF_PATH" >&2
  echo "Usage: $0 [path/to/firmware.elf]" >&2
  exit 1
fi

rm -f "$FIFO_PATH"
mkfifo "$FIFO_PATH"

cleanup() {
  if [[ -n "${OCD_PID:-}" ]] && kill -0 "$OCD_PID" 2>/dev/null; then
    kill "$OCD_PID" 2>/dev/null || true
    wait "$OCD_PID" 2>/dev/null || true
  fi
  rm -f "$FIFO_PATH"
}
trap cleanup EXIT INT TERM

echo "[1/4] Starting OpenOCD"
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg > /tmp/openocd-itm.log 2>&1 &
OCD_PID=$!

echo "[2/4] Waiting for OpenOCD telnet port"
for _ in $(seq 1 50); do
  if nc -z 127.0.0.1 4444 >/dev/null 2>&1; then
    break
  fi
  sleep 0.1
done

if ! nc -z 127.0.0.1 4444 >/dev/null 2>&1; then
  echo "OpenOCD did not open telnet port 4444. Check /tmp/openocd-itm.log" >&2
  exit 1
fi

echo "[3/4] Launching ITM decoder"
python3 tools/itm_decode.py --fifo "$FIFO_PATH" --port "$ITM_PORT" &
DECODER_PID=$!

echo "[4/4] Programming target and enabling SWO"
{
  echo "reset halt"
  echo "program $ELF_PATH verify"
  echo "reset halt"
  echo "stm32f4x.tpiu disable"
  echo "stm32f4x.tpiu configure -protocol uart -traceclk $TRACECLK_HZ -pin-freq $SWO_HZ -output $FIFO_PATH -formatter off"
  echo "stm32f4x.tpiu enable"
  echo "itm ports off"
  echo "itm port $ITM_PORT on"
  echo "resume"
} | nc 127.0.0.1 4444 >/tmp/openocd-itm-telnet.log 2>&1 || true

wait "$DECODER_PID"
