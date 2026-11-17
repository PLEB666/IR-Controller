// Template for secrets.h. Copy this file to secrets.h (same folder) and enter
// your Wi-Fi network there. secrets.h is listed in .gitignore and never committed.
// Without secrets.h, IR_Remote makes its own Wi-Fi network "IR-Remote" (password "irremote").
#pragma once

#define WIFI_SSID "YourWiFiName"      // 2.4 GHz network (the ESP32-C6 doesn't do 5 GHz)
#define WIFI_PASS "YourWiFiPassword"
