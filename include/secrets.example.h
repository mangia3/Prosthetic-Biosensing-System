// TEMPLATE ONLY: this file IS committed, so never put real credentials here.
//
// Copy it to include/secrets.h (git-ignored) and fill in your values there:
//     cp include/secrets.example.h include/secrets.h
//
// If secrets.h is missing (or the network can't be reached), the board starts
// its own Wi-Fi access point instead (name: AP_SSID in config.h).
#pragma once

#define WIFI_SSID     "your-network"
#define WIFI_PASSWORD "your-password"

// Password for the board's own fallback access point (min. 8 characters).
#define AP_PASSWORD   "choose-a-password"
