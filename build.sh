#!/usr/bin/env bash
#
# Compile HackerLink with arduino-cli and leave the uploadable image in build/.
#
#   ./build.sh          # 4 MB partition table (works on 4 MB and 16 MB boards)
#   ./build.sh 16m      # use the whole 16 MB: 3 MB app slots instead of 1.9 MB
#
# Override anything with the environment:
#   FQBN=esp32:esp32:esp32 ./build.sh
#
set -euo pipefail

cd "$(dirname "$0")"

BOARD="${1:-4m}"

# Bluedroid (BLE + classic) costs about 730 KB of flash, which does not fit the
# 1.9 MB app slot of the 4 MB table - the image lands at 102%. The small profile
# therefore compiles the Bluetooth screens out via HL_ENABLE_BT; the menu keeps
# its five rows and they open the placeholder screen instead.
EXTRA=()

case "$BOARD" in
  4m)
    FQBN="${FQBN:-esp32:esp32:esp32:PartitionScheme=min_spiffs}"
    EXTRA=(--build-property "compiler.cpp.extra_flags=-DHL_ENABLE_BT=0 -DHL_ENABLE_PLUGINS=0")
    ;;
  16m)
    FQBN="${FQBN:-esp32:esp32:esp32:PartitionScheme=app3M_fat9M_16MB,FlashSize=16M}"
    ;;
  -h|--help|help)
    sed -n '3,9p' "$0" | sed 's/^# \{0,1\}//'
    exit 0
    ;;
  *)
    echo "unknown board profile: $BOARD (expected 4m or 16m)" >&2
    exit 2
    ;;
esac

if ! command -v arduino-cli >/dev/null 2>&1; then
  cat >&2 <<'EOF'
arduino-cli not found in PATH. Install it with:

  curl -fL https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Linux_64bit.tar.gz \
    -o /tmp/cli.tar.gz && tar xzf /tmp/cli.tar.gz -C /tmp \
    && install -m 0755 /tmp/arduino-cli ~/.local/bin/

The ESP32 core (3.3.12) and the two libraries have to be installed once:

  arduino-cli core install esp32:esp32@3.3.12
  arduino-cli lib install U8g2 "SmartRC-CC1101-Driver-Lib"
EOF
  exit 127
fi

OUT="build"

echo "fqbn   $FQBN"
echo "output $OUT/HackerLink.ino.bin"
echo

arduino-cli compile --fqbn "$FQBN" "${EXTRA[@]}" --output-dir "$OUT" .

echo
ls -l "$OUT/HackerLink.ino.bin"
echo
echo "next: ./upload.sh usb     (cable)"
echo "      ./upload.sh ota     (over the board's access point)"