#pragma once
#include <Arduino.h>
#include <vector>

// Audio I2S Pins
// Audio I2S Pins
#if defined(ESP32_S3_N16R8)
// ESP32-S3 N16R8 Custom Board
#define I2S_BCLK 17
#define I2S_LRC 18
#define I2S_DOUT 16 // To MAX98357A DIN
#define I2S_DIN 15  // From HW-906 SD
#define AMP_SD 14   // Amplifier Enable

// Audio Configuration
#define AUDIO_INTERNAL_DAC false

// Touch SPI Pins
#define TOUCH_SPI_SCK 12
#define TOUCH_SPI_MISO 13
#define TOUCH_SPI_MOSI 11

#else
// Default: ESP32-2432S028R (CYD)
#define I2S_DOUT 22 // Not used if internal DAC is active
#define I2S_BCLK 27 // Not used if internal DAC is active
#define I2S_LRC 25  // Not used if internal DAC is active

// Audio Configuration
#define AUDIO_INTERNAL_DAC true

// Touch SPI Pins (VSPI default on CYD)
#define TOUCH_SPI_SCK 25
#define TOUCH_SPI_MISO 39
#define TOUCH_SPI_MOSI 32
#endif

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
