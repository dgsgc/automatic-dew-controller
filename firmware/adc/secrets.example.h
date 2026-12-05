// Optional. Copy this file to secrets.h (same folder) and fill it in to give a
// box these values from the start; without it, set them on the box's page
// (Network and passwords) or with the install web page. Values saved on the
// board override these. secrets.h is gitignored: never commit real values.
// Release builds (tools/build_release.sh) never include it.
#pragma once

#define WIFI_SSID     "your-home-wifi"
#define WIFI_PASS     "your-home-wifi-password"

// Password for the box's own hotspot (field use). At least 8 characters.
#define AP_PASSWORD   "change-me-ap"

// Password needed to upload firmware over WiFi.
#define OTA_PASSWORD  "change-me-ota"

// Optional: key that signs master/remote link packets. Every box in a group
// needs the same one. If left out, the update password is used.
// #define LINK_KEY      "change-me-link"
