#!/bin/bash
# Build the firmware and upload it to a box over WiFi.
#   tools/ota_upload.sh <host>     the box's name.local or IP address, e.g. adc-rc6.local
#   BOARD=c3 tools/ota_upload.sh   for a box built on the ESP32-C3 Super Mini
#                                  (default: the full-size ESP32 DevKit)
#   BOARD=s3 tools/ota_upload.sh   for a box built on an ESP32-S3 board
#   BOARD=s2                       for an ESP32-S2 board
#   BOARD=pcb tools/ota_upload.sh  for the ADC PCB (ESP32-C3-WROOM-02)
#   ASK=1 tools/ota_upload.sh ...  type the update password (a box set up with its own)
#   CHANNELS=1 tools/ota_upload.sh adc-102ed.local
#                                  strap channels built in, 1 to 3 (default 2)
# Reads OTA_PASSWORD from firmware/adc/secrets.h (gitignored).
set -euo pipefail
cd "$(dirname "$0")/.."

HOST="${1:?Give the box: tools/ota_upload.sh <name>.local or its IP address}"
CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
ESPOTA="$(ls ~/Library/Arduino15/packages/esp32/hardware/esp32/*/tools/espota.py | tail -1)"
BUILD="$(mktemp -d)"
trap 'rm -rf "$BUILD"' EXIT

PASS="$(sed -n 's/^#define OTA_PASSWORD *"\(.*\)"/\1/p' firmware/adc/secrets.h)"
[ -n "$PASS" ] || { echo "OTA_PASSWORD not found in secrets.h"; exit 1; }

case "${BOARD:-esp32}" in
  c3|pcb) FQBN="esp32:esp32:esp32c3:CDCOnBoot=cdc" ;;
  s3) FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc" ;;
  s2) FQBN="esp32:esp32:esp32s2:CDCOnBoot=cdc" ;;
  esp32)  FQBN="esp32:esp32:esp32" ;;
  *)      echo "BOARD must be esp32, c3, s3 or pcb"; exit 1 ;;
esac

FLAGS=""
[ -n "${CHANNELS:-}" ] && FLAGS="-DDEW_CHANNELS=$CHANNELS"
[ "${BOARD:-}" = pcb ] && FLAGS="$FLAGS -DDEW_PCB"
EXTRA=()
[ -n "$FLAGS" ] && EXTRA=(--build-property "compiler.cpp.extra_flags=$FLAGS")
"$CLI" compile --fqbn "$FQBN" --output-dir "$BUILD" ${EXTRA[@]+"${EXTRA[@]}"} firmware/adc
# A weak WiFi link can drop the password exchange or the upload, and a failed
# attempt leaves the box running its old firmware, so just try again.
# A wrong password fails the same way every time, so stop and say so.
# ASK=1 asks for the update password instead (a box set up with its own one).
if [ -n "${ASK:-}" ]; then read -r -s -p "Update password for $HOST: " PASS; echo; fi
LOG="$BUILD/espota.log"
for try in 1 2 3 4; do
  if python3 "$ESPOTA" -i "$HOST" -a "$PASS" -f "$BUILD/adc.ino.bin" 2>&1 | tee "$LOG"; [ "${PIPESTATUS[0]}" -eq 0 ]; then
    echo "Uploaded on attempt $try. The box restarts on the new firmware."
    exit 0
  fi
  # A busy box can fail the password exchange once; twice means the wrong password.
  if grep -q "Authentication Failed" "$LOG"; then AUTHFAIL=$((${AUTHFAIL:-0} + 1)); fi
  if [ "${AUTHFAIL:-0}" -ge 2 ]; then
    if [ -n "${ASK:-}" ]; then echo "The box refused that update password: check it and run again."
    else echo "The box refused the update password. It was set up with a different one: run again with ASK=1 in front to type it."; fi
    exit 1
  fi
  echo "Attempt $try failed, retrying..."
  sleep 5
done
echo "Upload failed 4 times: move the box nearer the router, or use USB (12V unplugged)."
exit 1
