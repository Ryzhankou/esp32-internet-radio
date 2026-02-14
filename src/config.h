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
//  I2S Audio Output (MAX98357A):
//    BCLK=GPIO17, LRC=GPIO18, DIN=GPIO16, SD=GPIO14
//
//  I2S Microphone (INMP441 / HW-906):
//    SCK=GPIO17, WS=GPIO18, SD=GPIO15, L/R=GND
//
// Note: Mic and Amp share BCLK/LRC (GPIO17/18)
// ============================================================

// I2S Audio Output (MAX98357A)
#define I2S_BCLK 17
#define I2S_LRC  18
#define I2S_DOUT 16

// Amplifier shutdown pin
#define AMP_SD 14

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
