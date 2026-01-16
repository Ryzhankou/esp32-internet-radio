#pragma once

// Driver - ST7789_2 is often better for 240x320 modules without CS/MISO issues
#define ST7789_2_DRIVER
#define TFT_WIDTH 240
#define TFT_HEIGHT 320

// RGB/BGR Order - ST7789 often needs inversion or BGR
// #define TFT_RGB_ORDER TFT_RGB
// #define TFT_RGB_ORDER TFT_BGR

// Pins for ESP32-S3 DevKit manual wiring
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS 10
#define TFT_DC 9
#define TFT_RST 8
#define TFT_MISO 13 // Shared with touch

// Backlight
#define TFT_BL 21
#define TFT_BACKLIGHT_ON HIGH

// Port selection
// REQUIRED on S3 to avoid NULL pointer crash (StoreProhibited 0x10)
#define USE_HSPI_PORT

// Support transactions for shared SPI bus
#define SUPPORT_TRANSACTIONS

// Frequency
#define SPI_FREQUENCY 20000000
#define SPI_READ_FREQUENCY 20000000

// Fonts
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF
#define SMOOTH_FONT
