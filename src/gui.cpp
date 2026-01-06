#include "gui.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>

extern TFT_eSPI tft;
extern XPT2046_Touchscreen ts;
extern void playStation(int index);
extern int currentStationIndex;
extern std::vector<struct Station> stations;
#include "Audio.h"
extern Audio audio;

// Color Palette - Minimal Dark Theme
#define BG_COLOR      TFT_BLACK
#define TEXT_PRIMARY  0xFFFF  // White
#define TEXT_DIM      0x8410  // Gray
#define TEXT_MUTED    0x4208  // Dark gray

// Visualizer gradient colors (bottom to top)
#define VIS_COLOR_LOW   0x2945  // Dark blue-gray (bottom)
#define VIS_COLOR_MID   0x4A69  // Medium gray-blue
#define VIS_COLOR_HIGH  0x6B4D  // Lighter (top)
#define VIS_COLOR_PEAK  0x8C71  // Brightest (peak)
#define VIS_REFLECT     0x1082  // Very dim for reflection

// UI State
enum Scene { SCENE_MAIN, SCENE_LIST, SCENE_BT };
Scene currentScene = SCENE_MAIN;

String currentStationName = "No Station";
String currentSongTitle = "";
float currentTemp = 0.0;
String currentIP = "0.0.0.0";

// Visualizer state
#define VIS_BARS 24
#define VIS_HEIGHT 70
#define VIS_Y 90
float visValues[VIS_BARS] = {0};
float visTargets[VIS_BARS] = {0};
unsigned long lastVisUpdate = 0;
bool isPlaying = false;

// Button positions
#define BTN_LIST_X 270
#define BTN_LIST_Y 218
#define BTN_LIST_W 45
#define BTN_LIST_H 20

#define BTN_BT_X 220
#define BTN_BT_Y 218
#define BTN_BT_W 45
#define BTN_BT_H 20

#define BTN_VOL_UP_X 280
#define BTN_VOL_UP_Y 65
#define BTN_VOL_DN_X 40
#define BTN_VOL_DN_Y 65
#define BTN_VOL_SIZE 40

// Bluetooth state (defined in main.cpp)
extern bool btEnabled;
extern bool btConnected;
String btDeviceName = "";

// External Bluetooth functions (from main.cpp)
extern void bt_toggle();
extern void bt_startScan();
extern void bt_connect(int index);
extern void bt_disconnect();
extern bool bt_isConnected();
extern String bt_getDeviceName();
extern String* bt_getScannedDevices();
extern int bt_getScannedCount();

void gui_set_ip(String ip) {
  currentIP = ip;
  if (currentScene == SCENE_MAIN) {
    // Redraw IP on screen
    tft.fillRect(50, 220, 100, 18, BG_COLOR);
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.setTextDatum(BC_DATUM);
    tft.drawString(currentIP, 100, 235, 1);
  }
}

void showVolume(int vol) {
  tft.fillRect(130, 50, 60, 30, BG_COLOR);
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(String(vol), 160, 65, 4);
}

void drawVolumeButtons() {
  // Minimal square buttons
  tft.drawRect(BTN_VOL_DN_X - 15, BTN_VOL_DN_Y - 12, 30, 24, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("-", BTN_VOL_DN_X, BTN_VOL_DN_Y, 4);

  tft.drawRect(BTN_VOL_UP_X - 15, BTN_VOL_UP_Y - 12, 30, 24, TEXT_DIM);
  tft.drawString("+", BTN_VOL_UP_X, BTN_VOL_UP_Y, 4);
}

void drawMainScreen() {
  currentScene = SCENE_MAIN;
  tft.fillScreen(BG_COLOR);

  // Station Name (top)
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(TC_DATUM);
  String name = currentStationName;
  if (name.length() > 18) name = name.substring(0, 16) + "..";
  tft.drawString(name, 160, 8, 4);

  // Song Title
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(TC_DATUM);
  String song = currentSongTitle.length() > 0 ? currentSongTitle : "---";
  if (song.length() > 28) song = song.substring(0, 26) + "..";
  tft.drawString(song, 160, 40, 2);

  // Volume display
  tft.setTextColor(TEXT_MUTED, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(String(audio.getVolume()), 160, 65, 4);

  drawVolumeButtons();

  // Bottom bar
  tft.drawFastHLine(0, 215, 320, TEXT_MUTED);

  // Bottom info: [Temp] [IP] [Time] [LIST]
  tft.setTextColor(TEXT_MUTED, BG_COLOR);
  tft.setTextDatum(BL_DATUM);
  if (currentTemp != 0) {
    tft.drawString(String(currentTemp, 0) + "C", 8, 235, 2);
  }
  tft.setTextDatum(BC_DATUM);
  tft.drawString(currentIP, 100, 235, 1);

  // BT button (bottom bar, before LIST)
  uint16_t btColor = btConnected ? 0x07FF : TEXT_DIM; // Cyan if connected
  tft.drawRect(BTN_BT_X, BTN_BT_Y, BTN_BT_W, BTN_BT_H, btColor);
  tft.setTextColor(btColor, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("BT", BTN_BT_X + BTN_BT_W/2, BTN_BT_Y + BTN_BT_H/2, 1);

  // LIST button (bottom bar, right side)
  tft.drawRect(BTN_LIST_X, BTN_LIST_Y, BTN_LIST_W, BTN_LIST_H, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("LIST", BTN_LIST_X + BTN_LIST_W/2, BTN_LIST_Y + BTN_LIST_H/2, 1);
}

void drawStationList() {
  currentScene = SCENE_LIST;
  tft.fillScreen(BG_COLOR);
  
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("STATIONS", 160, 8, 4);
  tft.drawFastHLine(40, 35, 240, TEXT_MUTED);

  int y = 48;
  for (size_t i = 0; i < stations.size(); i++) {
    if (y > 175) break;
    
    tft.setTextDatum(TL_DATUM);
    if ((int)i == currentStationIndex) {
      tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
      tft.fillRect(8, y, 3, 16, TEXT_PRIMARY);
    } else {
      tft.setTextColor(TEXT_DIM, BG_COLOR);
    }
    
    String name = stations[i].name;
    if (name.length() > 26) name = name.substring(0, 24) + "..";
    tft.drawString(name, 18, y, 2);
    y += 22;
  }

  tft.drawRect(250, 195, 60, 35, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("BACK", 280, 212, 2);
}

// Bluetooth device list storage for GUI
String btDevices[10];
int btDeviceCount = 0;

void drawBluetoothScreen() {
  currentScene = SCENE_BT;
  tft.fillScreen(BG_COLOR);
  
  tft.setTextColor(0x07FF, BG_COLOR); // Cyan title
  tft.setTextDatum(TC_DATUM);
  tft.drawString("BLUETOOTH", 160, 8, 4);
  tft.drawFastHLine(40, 35, 240, TEXT_MUTED);

  // Status
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.drawString("Status: ", 15, 45, 2);
  
  if (btConnected) {
    tft.setTextColor(0xA6E3, BG_COLOR); // Green
    tft.drawString("Connected", 80, 45, 2);
    tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
    String devName = btDeviceName.length() > 20 ? btDeviceName.substring(0, 18) + ".." : btDeviceName;
    tft.drawString(devName, 15, 65, 2);
    
    // Disconnect button
    tft.drawRect(200, 55, 100, 25, 0xF800); // Red
    tft.setTextColor(0xF800, BG_COLOR);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("DISCONNECT", 250, 67, 1);
  } else {
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.drawString("Not connected", 80, 45, 2);
    
    // Scan button
    tft.drawRect(200, 55, 100, 25, 0x07FF); // Cyan
    tft.setTextColor(0x07FF, BG_COLOR);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("SCAN", 250, 67, 1);
  }
  
  // Device list
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.drawString("Available devices:", 15, 95, 2);
  
  int y = 115;
  for (int i = 0; i < btDeviceCount && i < 5; i++) {
    if (y > 180) break;
    
    tft.setTextColor(TEXT_DIM, BG_COLOR);
    String name = btDevices[i];
    if (name.length() > 24) name = name.substring(0, 22) + "..";
    tft.drawString(name, 25, y, 2);
    y += 20;
  }
  
  if (btDeviceCount == 0) {
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.drawString("Press SCAN to search", 25, 120, 2);
  }

  // Back button
  tft.drawRect(250, 195, 60, 35, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("BACK", 280, 212, 2);
}

void gui_set_bt_status(bool connected, String deviceName) {
  btConnected = connected;
  btDeviceName = deviceName;
  
  if (currentScene == SCENE_MAIN) {
    // Update BT button color
    uint16_t btColor = btConnected ? 0x07FF : TEXT_DIM;
    tft.fillRect(BTN_BT_X - 1, BTN_BT_Y - 1, BTN_BT_W + 2, BTN_BT_H + 2, BG_COLOR);
    tft.drawRect(BTN_BT_X, BTN_BT_Y, BTN_BT_W, BTN_BT_H, btColor);
    tft.setTextColor(btColor, BG_COLOR);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("BT", BTN_BT_X + BTN_BT_W/2, BTN_BT_Y + BTN_BT_H/2, 1);
  } else if (currentScene == SCENE_BT) {
    drawBluetoothScreen();
  }
}

void gui_show_bt_scan() {
  if (currentScene == SCENE_BT) {
    tft.fillRect(15, 110, 290, 80, BG_COLOR);
    tft.setTextColor(0x07FF, BG_COLOR);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Scanning...", 160, 140, 2);
  }
}

void gui_update_bt_devices(String devices[], int count) {
  btDeviceCount = min(count, 10);
  for (int i = 0; i < btDeviceCount; i++) {
    btDevices[i] = devices[i];
  }
  if (currentScene == SCENE_BT) {
    drawBluetoothScreen();
  }
}

void gui_hide_bt_scan() {
  if (currentScene == SCENE_BT) {
    drawBluetoothScreen();
  }
}

void gui_update_weather(float temp, int code) {
  currentTemp = temp;
  if (currentScene == SCENE_MAIN) {
    tft.fillRect(0, 225, 70, 15, BG_COLOR);
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.setTextDatum(BL_DATUM);
    tft.drawString(String(temp, 0) + "C", 10, 237, 2);
  }
}

void gui_update_meta(String title) {
  currentSongTitle = title;
  if (currentScene == SCENE_MAIN) {
    tft.fillRect(0, 35, 320, 22, BG_COLOR);
    tft.setTextColor(TEXT_DIM, BG_COLOR);
    tft.setTextDatum(TC_DATUM);
    String song = title.length() > 0 ? title : "---";
    if (song.length() > 28) song = song.substring(0, 26) + "..";
    tft.drawString(song, 160, 40, 2);
  }
}

void gui_set_station(String name) {
  currentStationName = name;
  if (currentScene == SCENE_MAIN) {
    tft.fillRect(0, 3, 320, 30, BG_COLOR);
    tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
    tft.setTextDatum(TC_DATUM);
    if (name.length() > 18) name = name.substring(0, 16) + "..";
    tft.drawString(name, 160, 8, 4);
  }
}

// Simple animated visualizer (no ADC)
void updateVisualizer() {
  if (currentScene != SCENE_MAIN) return;
  if (millis() - lastVisUpdate < 80) return;
  lastVisUpdate = millis();
  
  isPlaying = audio.isRunning();
  
  // Generate smooth wave targets
  float t = millis() / 400.0;
  for (int i = 0; i < VIS_BARS; i++) {
    if (isPlaying) {
      // Active visualization when playing
      float wave1 = sin(t + i * 0.25) * 0.4 + 0.5;
      float wave2 = sin(t * 1.7 + i * 0.15) * 0.3;
      float wave3 = sin(t * 0.5 + i * 0.4) * 0.2;
      float combined = wave1 + wave2 + wave3;
      combined = constrain(combined, 0.1, 1.0);
      visTargets[i] = combined * (VIS_HEIGHT - 8);
    } else {
      // Idle - very subtle
      float wave = sin(t * 0.3 + i * 0.2) * 0.2 + 0.25;
      visTargets[i] = wave * 12;
    }
  }
  
  // Smooth interpolation
  float speed = isPlaying ? 0.25 : 0.1;
  for (int i = 0; i < VIS_BARS; i++) {
    visValues[i] += (visTargets[i] - visValues[i]) * speed;
  }
}

// Segmented equalizer with gradient and reflection
void drawVisualizer() {
  if (currentScene != SCENE_MAIN) return;
  
  const int barWidth = 10;
  const int barGap = 2;
  const int segmentH = 5;
  const int segmentGap = 1;
  const int totalBarW = barWidth + barGap;
  const int startX = 16;
  const int maxSegments = 12;  // Max segments per bar
  const int reflectSegments = 3;  // Reflection segments
  
  // Main visualizer area
  int mainAreaH = maxSegments * (segmentH + segmentGap);
  int reflectAreaH = reflectSegments * (segmentH + segmentGap);
  int baseY = VIS_Y + mainAreaH;  // Bottom of main bars
  
  for (int i = 0; i < VIS_BARS; i++) {
    int x = startX + i * totalBarW;
    
    // Calculate how many segments to show (0-12)
    int segments = map(constrain((int)visValues[i], 0, VIS_HEIGHT), 0, VIS_HEIGHT, 0, maxSegments);
    
    // Clear entire bar column (main + reflection)
    tft.fillRect(x, VIS_Y, barWidth, mainAreaH + reflectAreaH + 5, BG_COLOR);
    
    // Draw main bar segments (bottom to top)
    for (int s = 0; s < segments; s++) {
      int segY = baseY - (s + 1) * (segmentH + segmentGap);
      
      // Gradient color based on segment position
      uint16_t color;
      if (s < 4) {
        color = VIS_COLOR_LOW;    // Bottom segments
      } else if (s < 7) {
        color = VIS_COLOR_MID;    // Middle segments  
      } else if (s < 10) {
        color = VIS_COLOR_HIGH;   // Upper segments
      } else {
        color = VIS_COLOR_PEAK;   // Peak segments
      }
      
      tft.fillRect(x, segY, barWidth, segmentH, color);
    }
    
    // Draw reflection (mirrored, dimmer, fewer segments)
    int reflectSegs = min(segments, reflectSegments);
    for (int s = 0; s < reflectSegs; s++) {
      int segY = baseY + 3 + s * (segmentH + segmentGap);
      // Fade out reflection
      uint16_t alpha = (reflectSegments - s);
      uint16_t color = (alpha > 1) ? VIS_REFLECT : 0x0841;
      tft.fillRect(x, segY, barWidth, segmentH, color);
    }
  }
}

void handleTouch() {
  if (!ts.touched()) return;
  
  TS_Point p = ts.getPoint();
  int x = map(p.x, 200, 3800, 0, 320);
  int y = map(p.y, 200, 3800, 0, 240);

  static unsigned long lastTouch = 0;
  if (millis() - lastTouch < 300) return;
  lastTouch = millis();

  if (currentScene == SCENE_MAIN) {
    // BT button
    if (x >= BTN_BT_X && x <= BTN_BT_X + BTN_BT_W && 
        y >= BTN_BT_Y && y <= BTN_BT_Y + BTN_BT_H) {
      drawBluetoothScreen();
    }
    // LIST button
    else if (x >= BTN_LIST_X && x <= BTN_LIST_X + BTN_LIST_W && 
        y >= BTN_LIST_Y && y <= BTN_LIST_Y + BTN_LIST_H) {
      drawStationList();
    }
    else if (abs(x - BTN_VOL_DN_X) < BTN_VOL_SIZE/2 &&
             abs(y - BTN_VOL_DN_Y) < BTN_VOL_SIZE/2) {
      int v = audio.getVolume();
      if (v > 0) {
        audio.setVolume(v - 1);
        showVolume(v - 1);
      }
    }
    else if (abs(x - BTN_VOL_UP_X) < BTN_VOL_SIZE/2 &&
             abs(y - BTN_VOL_UP_Y) < BTN_VOL_SIZE/2) {
      int v = audio.getVolume();
      if (v < 21) {
        audio.setVolume(v + 1);
        showVolume(v + 1);
      }
    }
  } else if (currentScene == SCENE_LIST) {
    if (x > 240 && y > 180) {
      drawMainScreen();
    } else if (y >= 48 && y < 200) {
      int idx = (y - 48) / 22;
      if (idx >= 0 && idx < (int)stations.size()) {
        playStation(idx);
        drawMainScreen();
      }
    }
  } else if (currentScene == SCENE_BT) {
    // Back button
    if (x > 240 && y > 180) {
      drawMainScreen();
    }
    // Scan/Disconnect button
    else if (x >= 200 && x <= 300 && y >= 55 && y <= 80) {
      if (btConnected) {
        bt_disconnect();
      } else {
        bt_startScan();
      }
    }
    // Device selection (tap on device name)
    else if (y >= 115 && y < 195 && x >= 15 && x < 280) {
      int idx = (y - 115) / 20;
      if (idx >= 0 && idx < btDeviceCount) {
        bt_connect(idx);
      }
    }
  }
}

void gui_setup() { 
  for (int i = 0; i < VIS_BARS; i++) {
    visValues[i] = 5;
    visTargets[i] = 5;
  }
  drawMainScreen(); 
}

void gui_loop() {
  handleTouch();
  
  if (currentScene == SCENE_MAIN) {
    updateVisualizer();
    
    static unsigned long lastDraw = 0;
    if (millis() - lastDraw > 100) {
      lastDraw = millis();
      drawVisualizer();
    }
  }

  // Time update
  static unsigned long lastTime = 0;
  if (millis() - lastTime > 1000 && currentScene == SCENE_MAIN) {
    lastTime = millis();
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      // Time between IP and LIST button
      tft.fillRect(180, 220, 50, 18, BG_COLOR);
      tft.setTextColor(TEXT_MUTED, BG_COLOR);
      tft.setTextDatum(BC_DATUM);
      char timeStr[6];
      strftime(timeStr, 6, "%H:%M", &timeinfo);
      tft.drawString(timeStr, 205, 235, 2);
    }
  }
}
