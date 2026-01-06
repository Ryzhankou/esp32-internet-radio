#pragma once
#include <Arduino.h>
#include <vector>

// Audio I2S Pins
#define I2S_DOUT 22 // Onboard DAC or I2S
#define I2S_BCLK 27
#define I2S_LRC 25

// WiFi Manager Defaults
#define WIFI_AP_NAME "ESP32-Radio-Setup"
#define WIFI_AP_PASS "admin1234"

// OpenMeteo Defaults
#define LATITUDE 52.52
#define LONGITUDE 13.41

struct Station {
  String name;
  String url;
};

extern std::vector<Station> stations;
extern int currentStationIndex;
