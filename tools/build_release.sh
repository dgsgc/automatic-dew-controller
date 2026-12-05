#!/bin/bash
# Build the release firmware for the install web page (docs/guide).
#   tools/build_release.sh
# Builds one image per chip (ESP32, -C3, -S3, -S2) WITHOUT secrets.h (WiFi and passwords are set on
# the board after installing), and writes docs/guide/firmware/:
#   adc-<version>-<chip>-{bootloader,partitions,boot_app0,app}.bin: the four
#   parts at their own offsets (not the merged image, which is padded to 4 MB
#   and would wipe the saved settings when used as an update)
#   manifest.json  (for ESP Web Tools: which file suits which chip; no WiFi question in the
#   install window, as the box's own setup page asks on the phone)
# Older images in that folder are removed.
set -euo pipefail
cd "$(dirname "$0")/.."

CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
OUT=docs/guide/firmware
VER="$(sed -n 's/^#define FW_VERSION "\(.*\)"/\1/p' firmware/adc/adc.ino)"
[ -n "$VER" ] || { echo "FW_VERSION not found"; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/adc"
cp firmware/adc/*.ino firmware/adc/*.h "$WORK/adc/"
rm -f "$WORK/adc/secrets.h"        # never in a release
# A value from secrets.h must never be in a release: check the sources and, below, the images.
SECRETS="$(awk -F'"' '/^#define (WIFI_SSID|WIFI_PASS|OTA_PASSWORD|AP_PASSWORD|LINK_KEY) /{ if (length($2) > 3) print $2 }' \
  firmware/adc/secrets.h 2>/dev/null || true)"
has_secret() {   # file or folder
  [ -n "$SECRETS" ] || return 1
  while IFS= read -r v; do grep -rqaF -- "$v" "$1" && return 0; done <<< "$SECRETS"
  return 1
}
if has_secret "$WORK/adc"; then echo "A value from secrets.h is in the sources: no release"; exit 1; fi

mkdir -p "$OUT"
rm -f "$OUT"/dew-*.bin "$OUT"/adc-*.bin
BOOT_APP0="$(ls ~/Library/Arduino15/packages/esp32/hardware/esp32/*/tools/partitions/boot_app0.bin | tail -1)"
build() {   # chip-name fqbn file-suffix
  local o="$WORK/out-$3" p="$OUT/adc-$VER-$3"
  # Keep this computer's folder names (the user's home) out of the image's file paths
  local map="-ffile-prefix-map=$HOME=~ -ffile-prefix-map=$WORK=."
  "$CLI" compile --clean --fqbn "$2" --output-dir "$o" --build-property "compiler.c.extra_flags=$map" \
    --build-property "compiler.cpp.extra_flags=$map" "$WORK/adc" >/dev/null
  if grep -qaF -- "$HOME" "$o/adc.ino.bin"; then echo "The $1 image still has a home folder path: no release"; exit 1; fi
  if has_secret "$o/adc.ino.bin"; then echo "A secret is in the $1 image: no release"; exit 1; fi
  cp "$o/adc.ino.bootloader.bin" "$p-bootloader.bin"
  cp "$o/adc.ino.partitions.bin" "$p-partitions.bin"
  cp "$BOOT_APP0" "$p-boot_app0.bin"
  cp "$o/adc.ino.bin" "$p-app.bin"
  echo "$1: app $(wc -c < "$p-app.bin" | tr -d ' ') bytes"
}
build ESP32 esp32:esp32:esp32 esp32
build ESP32-C3 "esp32:esp32:esp32c3:CDCOnBoot=cdc" esp32c3
build ESP32-S3 "esp32:esp32:esp32s3:CDCOnBoot=cdc" esp32s3
build ESP32-S2 "esp32:esp32:esp32s2:CDCOnBoot=cdc" esp32s2

cat > "$OUT/manifest.json" <<EOF
{
  "name": "Automatic Dew Controller (ADC)",
  "version": "$VER",
  "home_assistant_domain": "",
  "new_install_prompt_erase": true,
  "new_install_improv_wait_time": 0,
  "builds": [
    { "chipFamily": "ESP32", "parts": [
      { "path": "adc-$VER-esp32-bootloader.bin", "offset": 4096 },
      { "path": "adc-$VER-esp32-partitions.bin", "offset": 32768 },
      { "path": "adc-$VER-esp32-boot_app0.bin", "offset": 57344 },
      { "path": "adc-$VER-esp32-app.bin", "offset": 65536 } ] },
    { "chipFamily": "ESP32-C3", "parts": [
      { "path": "adc-$VER-esp32c3-bootloader.bin", "offset": 0 },
      { "path": "adc-$VER-esp32c3-partitions.bin", "offset": 32768 },
      { "path": "adc-$VER-esp32c3-boot_app0.bin", "offset": 57344 },
      { "path": "adc-$VER-esp32c3-app.bin", "offset": 65536 } ] },
    { "chipFamily": "ESP32-S3", "parts": [
      { "path": "adc-$VER-esp32s3-bootloader.bin", "offset": 0 },
      { "path": "adc-$VER-esp32s3-partitions.bin", "offset": 32768 },
      { "path": "adc-$VER-esp32s3-boot_app0.bin", "offset": 57344 },
      { "path": "adc-$VER-esp32s3-app.bin", "offset": 65536 } ] },
    { "chipFamily": "ESP32-S2", "parts": [
      { "path": "adc-$VER-esp32s2-bootloader.bin", "offset": 4096 },
      { "path": "adc-$VER-esp32s2-partitions.bin", "offset": 32768 },
      { "path": "adc-$VER-esp32s2-boot_app0.bin", "offset": 57344 },
      { "path": "adc-$VER-esp32s2-app.bin", "offset": 65536 } ] }
  ]
}
EOF
echo "Wrote $OUT/manifest.json for version $VER"
