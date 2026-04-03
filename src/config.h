#pragma once
#include <Arduino.h>
#include <vector>

// ============================================================
// Hardware: ESP32-S3 N16R8 + ST7789V 2.8" TFT + MAX98357A
// ============================================================
//
// VERIFIED physical wiring:
//
//  TFT Display (SPI2/FSPI):
//    MOSI=GPIO11, MISO=GPIO13, SCLK=GPIO12
//    CS=GPIO10, DC=GPIO9, RST=GPIO8
//    LED=3.3V (always on, no GPIO control)
//
//  Touch (XPT2046 - same SPI bus as TFT):
//    T_CS=GPIO7, T_IRQ=GPIO5
//
//  I2S Audio Output (MAX98357A) — RIGHT side of board:
//    BCLK=GPIO39, LRC=GPIO40, DIN=GPIO41, SD=GPIO42
//
//  I2S Microphone (INMP441 / HW-906) — RIGHT side, separate I2S port:
//    SCK=GPIO19, WS=GPIO20, SD=GPIO21, L/R=GND
// ============================================================

// I2S Audio Output (MAX98357A) — RIGHT side of board, away from SPI
#define I2S_BCLK 39
#define I2S_LRC  40
#define I2S_DOUT 41

// Amplifier shutdown (same pin as in board docs — internal pull-up keeps amp on if left unconfigured)
#define AMP_SD 42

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
