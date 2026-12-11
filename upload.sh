#!/usr/bin/env bash
#
# Put the image from build/ onto the board, either over the cable or over the
# air. Run ./build.sh first.
#
#   ./upload.sh usb            # USB serial, port auto-detected
#   ./upload.sh usb /dev/ttyUSB0
#   ./upload.sh ota            # board's access point, 192.168.4.1:8080
#   ./upload.sh ota 192.168.4.1 8080
#
# The board has to sit on the OTA page (About > long press OK) for "ota", and
# the computer has to be joined to the board's access point.
#
# Override the target with the environment:
#   FQBN=esp32:esp32:esp32:PartitionScheme=app3M_fat9M_16MB,FlashSize=16M ./upload.sh usb
#
set -euo pipefail

cd "$(dirname "$0")"

MODE="${1:-}"
BIN="build/HackerLink.ino.bin"

usage() {
  sed -n '3,15p' "$0" | sed 's/^# \{0,1\}//'
  exit 2
}

[ -f "$BIN" ] || {
  echo "no $BIN - run ./build.sh first" >&2
  exit 1
}

case "$MODE" in

  usb)
    PORT="${2:-}"

    if [ -z "$PORT" ]; then
      # arduino-cli prints a table; take the first USB serial device it lists.
      PORT="$(arduino-cli board list 2>/dev/null \
              | awk '/ttyUSB|ttyACM|usbmodem|cu\.usb/ {print $1; exit}')"
    fi

    if [ -z "$PORT" ]; then
      echo "no serial port found - pass one explicitly:" >&2
      echo "  ./upload.sh usb /dev/ttyUSB0" >&2
      exit 1
    fi

    FQBN="${FQBN:-esp32:esp32:esp32:PartitionScheme=min_spiffs}"

    echo "port   $PORT"
    echo "image  $BIN"

    arduino-cli upload --fqbn "$FQBN" -p "$PORT" --input-dir build .
    ;;

  ota)
    HOST="${2:-192.168.4.1}"
    PORT="${3:-8080}"

    command -v python3 >/dev/null 2>&1 || {
      echo "python3 is required for the OTA uploader" >&2
      exit 127
    }

    python3 tools/ota_upload.py --host "$HOST" --port "$PORT" "$BIN"
    ;;

  *)
    usage
    ;;
esac
