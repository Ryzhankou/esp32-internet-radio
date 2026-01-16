#include "gui.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <XPT2046_Touchscreen.h>

extern TFT_eSPI tft;
extern XPT2046_Touchscreen ts;
extern void playStation(int index);
extern int currentStationIndex;
extern std::vector<struct Station> stations;
#include "Audio.h"
extern Audio audio;

// Helper to disable touchscreen CS during TFT drawing
void lockTouch() {
#if defined(TOUCH_CS)
  digitalWrite(TOUCH_CS, HIGH);
#endif
}

// Helper to enable touchscreen CS during touch polling
void unlockTouch() {
#if defined(TOUCH_CS)
  digitalWrite(TOUCH_CS, LOW);
#endif
}

// Transliteration table for Cyrillic UTF-8 to Latin
String transliterate(const String &input) {
  String result = "";
  const uint8_t *str = (const uint8_t *)input.c_str();
  size_t len = input.length();

  for (size_t i = 0; i < len;) {
    uint8_t c = str[i];

    // ASCII character
    if (c < 0x80) {
      result += (char)c;
      i++;
      continue;
    }

    // UTF-8 2-byte sequence (Cyrillic is 0xD0-0xD1 range)
    if (i + 1 < len && (c == 0xD0 || c == 0xD1)) {
      uint8_t c2 = str[i + 1];
      uint16_t code = (c << 8) | c2;

      // Cyrillic uppercase (А-Я) and lowercase (а-я)
      switch (code) {
      // Uppercase
      case 0xD090:
        result += "A";
        break; // А
      case 0xD091:
        result += "B";
        break; // Б
      case 0xD092:
        result += "V";
        break; // В
      case 0xD093:
        result += "G";
        break; // Г
      case 0xD094:
        result += "D";
        break; // Д
      case 0xD095:
        result += "E";
        break; // Е
      case 0xD081:
        result += "Yo";
        break; // Ё
      case 0xD096:
        result += "Zh";
        break; // Ж
      case 0xD097:
        result += "Z";
        break; // З
      case 0xD098:
        result += "I";
        break; // И
      case 0xD099:
        result += "Y";
        break; // Й
      case 0xD09A:
        result += "K";
        break; // К
      case 0xD09B:
        result += "L";
        break; // Л
      case 0xD09C:
        result += "M";
        break; // М
      case 0xD09D:
        result += "N";
        break; // Н
      case 0xD09E:
        result += "O";
        break; // О
      case 0xD09F:
        result += "P";
        break; // П
      case 0xD0A0:
        result += "R";
        break; // Р
      case 0xD0A1:
        result += "S";
        break; // С
      case 0xD0A2:
        result += "T";
        break; // Т
      case 0xD0A3:
        result += "U";
        break; // У
      case 0xD0A4:
        result += "F";
        break; // Ф
      case 0xD0A5:
        result += "Kh";
        break; // Х
      case 0xD0A6:
        result += "Ts";
        break; // Ц
      case 0xD0A7:
        result += "Ch";
        break; // Ч
      case 0xD0A8:
        result += "Sh";
        break; // Ш
      case 0xD0A9:
        result += "Sch";
        break; // Щ
      case 0xD0AA:
        result += "";
        break; // Ъ
      case 0xD0AB:
        result += "Y";
        break; // Ы
      case 0xD0AC:
        result += "";
        break; // Ь
      case 0xD0AD:
        result += "E";
        break; // Э
      case 0xD0AE:
        result += "Yu";
        break; // Ю
      case 0xD0AF:
        result += "Ya";
        break; // Я
      // Lowercase
      case 0xD0B0:
        result += "a";
        break; // а
      case 0xD0B1:
        result += "b";
        break; // б
      case 0xD0B2:
        result += "v";
        break; // в
      case 0xD0B3:
        result += "g";
        break; // г
      case 0xD0B4:
        result += "d";
        break; // д
      case 0xD0B5:
        result += "e";
        break; // е
      case 0xD191:
        result += "yo";
        break; // ё
      case 0xD0B6:
        result += "zh";
        break; // ж
      case 0xD0B7:
        result += "z";
        break; // з
      case 0xD0B8:
        result += "i";
        break; // и
      case 0xD0B9:
        result += "y";
        break; // й
      case 0xD0BA:
        result += "k";
        break; // к
      case 0xD0BB:
        result += "l";
        break; // л
      case 0xD0BC:
        result += "m";
        break; // м
      case 0xD0BD:
        result += "n";
        break; // н
      case 0xD0BE:
        result += "o";
        break; // о
      case 0xD0BF:
        result += "p";
        break; // п
      case 0xD180:
        result += "r";
        break; // р
      case 0xD181:
        result += "s";
        break; // с
      case 0xD182:
        result += "t";
        break; // т
      case 0xD183:
        result += "u";
        break; // у
      case 0xD184:
        result += "f";
        break; // ф
      case 0xD185:
        result += "kh";
        break; // х
      case 0xD186:
        result += "ts";
        break; // ц
      case 0xD187:
        result += "ch";
        break; // ч
      case 0xD188:
        result += "sh";
        break; // ш
      case 0xD189:
        result += "sch";
        break; // щ
      case 0xD18A:
        result += "";
        break; // ъ
      case 0xD18B:
        result += "y";
        break; // ы
      case 0xD18C:
        result += "";
        break; // ь
      case 0xD18D:
        result += "e";
        break; // э
      case 0xD18E:
        result += "yu";
        break; // ю
      case 0xD18F:
        result += "ya";
        break; // я
      // Ukrainian specific
      case 0xD086:
        result += "I";
        break; // І
      case 0xD196:
        result += "i";
        break; // і
      case 0xD087:
        result += "Yi";
        break; // Ї
      case 0xD197:
        result += "yi";
        break; // ї
      case 0xD084:
        result += "Ye";
        break; // Є
      case 0xD194:
        result += "ye";
        break; // є
      case 0xD290:
        result += "G";
        break; // Ґ
      case 0xD291:
        result += "g";
        break; // ґ
      default:
        result += "?";
        break;
      }
      i += 2;
      continue;
    }

    // Skip unknown multi-byte sequences
    if ((c & 0xE0) == 0xC0) {
      i += 2;
      result += "?";
    } else if ((c & 0xF0) == 0xE0) {
      i += 3;
      result += "?";
    } else if ((c & 0xF8) == 0xF0) {
      i += 4;
      result += "?";
    } else {
      i++;
      result += "?";
    }
  }

  return result;
}

// Color Palette - Minimal Dark Theme
#define BG_COLOR TFT_BLACK
#define TEXT_PRIMARY 0xFFFF // White
#define TEXT_DIM 0x8410     // Gray
#define TEXT_MUTED 0x4208   // Dark gray

// Visualizer gradient colors (bottom to top)
#define VIS_COLOR_LOW 0x2945  // Dark blue-gray (bottom)
#define VIS_COLOR_MID 0x4A69  // Medium gray-blue
#define VIS_COLOR_HIGH 0x6B4D // Lighter (top)
#define VIS_COLOR_PEAK 0x8C71 // Brightest (peak)
#define VIS_REFLECT 0x1082    // Very dim for reflection

// UI State
enum Scene { SCENE_MAIN, SCENE_LIST };
Scene currentScene = SCENE_MAIN;

String currentStationName = "No Station";
String currentSongTitle = "";
float currentTemp = 0.0;
String currentIP = "0.0.0.0";

// Scrolling song title
String fullSongTitle = ""; // Full transliterated title
int scrollPosition = 0;    // Current scroll position
unsigned long lastScrollTime = 0;
bool needsScrolling = false;
#define SONG_MAX_CHARS 30 // Max chars that fit in 320px with font 2
#define SCROLL_DELAY 250  // Scroll update interval (ms)
#define SCROLL_PAUSE 2000 // Pause at start/end before scrolling
#define SONG_Y 38         // Y position for song title
int scrollPauseCount = 0; // Counter for pause at edges

// Station list scroll
int listOffset = 0;
#define LIST_VISIBLE_ITEMS 6

// WiFi signal indicator position (between time and LIST button)
#define WIFI_X 222
#define WIFI_Y 220
int lastWifiLevel = -1;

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

#define BTN_VOL_UP_X 280
#define BTN_VOL_UP_Y 72
#define BTN_VOL_DN_X 40
#define BTN_VOL_DN_Y 72
#define BTN_VOL_SIZE 40

// Mute button (top right corner, above volume up)
#define BTN_MUTE_X 295
#define BTN_MUTE_Y 20
#define BTN_MUTE_W 22
#define BTN_MUTE_H 16
bool isMuted = false;
int savedVolume = 0; // Store volume when muting

void gui_set_ip(String ip) {
  lockTouch();
  currentIP = ip;
  if (currentScene == SCENE_MAIN) {
    // Redraw IP on screen
    tft.fillRect(35, 218, 125, 22, BG_COLOR);
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.setTextDatum(BL_DATUM);
    tft.drawString(currentIP, 35, 238, 2);
  }
}

void showVolume(int vol) {
  lockTouch();
  if (currentScene != SCENE_MAIN)
    return;
  tft.fillRect(140, 62, 40, 20, BG_COLOR);
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(String(vol), 160, 72, 2); // Centered between volume buttons
}

// Draw WiFi signal strength indicator (4 bars like mobile phones)
void drawWifiSignal(int level) {
  lockTouch();
  if (currentScene != SCENE_MAIN)
    return;
  if (level == lastWifiLevel)
    return; // No change, skip redraw
  lastWifiLevel = level;

  // Clear area
  tft.fillRect(WIFI_X, WIFI_Y, 22, 16, BG_COLOR);

  // Bar dimensions (smaller, matching info bar style)
  const int barWidth = 3;
  const int barGap = 2;
  const int baseY = WIFI_Y + 14;       // Bottom of bars
  const int heights[] = {3, 6, 9, 12}; // Heights for 4 bars

  // Draw 4 bars - unified gray style
  for (int i = 0; i < 4; i++) {
    int x = WIFI_X + i * (barWidth + barGap);
    int h = heights[i];
    int y = baseY - h;

    if (i < level) {
      // Active bar - solid gray (same as other info elements)
      tft.fillRect(x, y, barWidth, h, TEXT_MUTED);
    } else {
      // Inactive bar - dim outline only
      tft.drawRect(x, y, barWidth, h, TEXT_MUTED & 0x4208);
    }
  }
}

// Convert RSSI to signal level (0-4 bars)
int rssiToLevel(int rssi) {
  if (rssi >= -50)
    return 4; // Excellent
  else if (rssi >= -60)
    return 3; // Good
  else if (rssi >= -70)
    return 2; // Fair
  else if (rssi >= -80)
    return 1; // Poor
  else
    return 0; // No signal
}

// Update WiFi signal display
void updateWifiSignal() {
  if (currentScene != SCENE_MAIN)
    return;
  int rssi = WiFi.RSSI();
  int level = rssiToLevel(rssi);
  drawWifiSignal(level);
}

void gui_update_volume(int vol) { showVolume(vol); }

// Draw mute button - ON/OFF text in top right corner
void drawMuteButton() {
  lockTouch();
  if (currentScene != SCENE_MAIN)
    return;

  // Clear button area
  tft.fillRect(BTN_MUTE_X - BTN_MUTE_W / 2 - 1, BTN_MUTE_Y - BTN_MUTE_H / 2 - 1,
               BTN_MUTE_W + 2, BTN_MUTE_H + 2, BG_COLOR);

  // Button color and text: white "OFF" when muted, gray "ON" when sound on
  uint16_t color = isMuted ? TEXT_PRIMARY : TEXT_DIM;
  const char *text = isMuted ? "OFF" : "ON";

  // Draw button frame
  tft.drawRect(BTN_MUTE_X - BTN_MUTE_W / 2, BTN_MUTE_Y - BTN_MUTE_H / 2,
               BTN_MUTE_W, BTN_MUTE_H, color);

  // Draw text
  tft.setTextColor(color, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(text, BTN_MUTE_X, BTN_MUTE_Y, 1);
}

// Draw song title (with scrolling support)
void drawSongTitle() {
  // Clear song title area (full width)
  tft.fillRect(0, SONG_Y - 2, 320, 20, BG_COLOR);

  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(TC_DATUM);

  String displayText;
  if (needsScrolling) {
    // Get substring for scrolling
    int totalLen = fullSongTitle.length();
    // Add spaces at the end for smooth loop
    String scrollText = fullSongTitle + "     " + fullSongTitle;
    displayText =
        scrollText.substring(scrollPosition, scrollPosition + SONG_MAX_CHARS);
  } else {
    displayText = fullSongTitle;
  }

  // Draw centered
  tft.drawString(displayText, 160, SONG_Y, 2);
}

void drawVolumeButtons() {
  // Minimal square buttons for volume
  tft.drawRect(BTN_VOL_DN_X - 15, BTN_VOL_DN_Y - 12, 30, 24, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("-", BTN_VOL_DN_X, BTN_VOL_DN_Y, 4);

  tft.drawRect(BTN_VOL_UP_X - 15, BTN_VOL_UP_Y - 12, 30, 24, TEXT_DIM);
  tft.drawString("+", BTN_VOL_UP_X, BTN_VOL_UP_Y, 4);
}

void drawMainScreen() {
  lockTouch();
  currentScene = SCENE_MAIN;
  tft.fillScreen(BG_COLOR);

  // Mute button (top right) - draw first
  drawMuteButton();

  // Station Name - centered in available space (0 to 270, center at 135)
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(TC_DATUM);
  String name = transliterate(currentStationName);
  // Max ~17 chars fit in 270px with font 4
  if (name.length() > 17)
    name = name.substring(0, 15) + "..";
  tft.drawString(name, 135, 8, 4); // Center of 0-270 area

  // Song Title - full width with scrolling support
  fullSongTitle =
      currentSongTitle.length() > 0 ? transliterate(currentSongTitle) : "---";
  needsScrolling = (fullSongTitle.length() > SONG_MAX_CHARS);
  scrollPosition = 0;
  scrollPauseCount = SCROLL_PAUSE / SCROLL_DELAY; // Pause at start
  lastScrollTime = millis();
  drawSongTitle();

  // Volume display (centered between volume buttons)
  tft.setTextColor(TEXT_MUTED, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(String(audio.getVolume()), 160, 72, 2);

  drawVolumeButtons();

  // Bottom bar
  tft.drawFastHLine(0, 215, 320, TEXT_MUTED);

  // Bottom info bar - unified style: [Temp] [IP] [Time] [WiFi] [LIST]
  // All elements use TEXT_MUTED color and font 2 for better readability
  tft.setTextColor(TEXT_MUTED, BG_COLOR);

  // Temperature (left)
  if (currentTemp != 0) {
    tft.setTextDatum(BL_DATUM);
    tft.drawString(String(currentTemp, 0) + "C", 3, 238, 2);
  }

  // IP address
  tft.setTextDatum(BL_DATUM);
  tft.drawString(currentIP, 35, 238, 2);

  // WiFi signal indicator (before LIST button)
  lastWifiLevel = -1; // Force redraw
  updateWifiSignal();

  // LIST button (bottom bar, right side)
  tft.drawRect(BTN_LIST_X, BTN_LIST_Y, BTN_LIST_W, BTN_LIST_H, TEXT_MUTED);
  tft.setTextColor(TEXT_MUTED, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("LIST", BTN_LIST_X + BTN_LIST_W / 2,
                 BTN_LIST_Y + BTN_LIST_H / 2, 1);
}

void drawStationList() {
  lockTouch();
  currentScene = SCENE_LIST;
  tft.fillScreen(BG_COLOR);

  // Ensure offset is valid
  int maxOffset = max(0, (int)stations.size() - LIST_VISIBLE_ITEMS);
  if (listOffset > maxOffset)
    listOffset = maxOffset;
  if (listOffset < 0)
    listOffset = 0;

  // Header
  tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("STATIONS", 160, 8, 4);
  tft.drawFastHLine(40, 35, 240, TEXT_MUTED);

  // Show station count
  tft.setTextColor(TEXT_MUTED, BG_COLOR);
  tft.setTextDatum(TR_DATUM);
  String countStr =
      String(listOffset + 1) + "-" +
      String(min(listOffset + LIST_VISIBLE_ITEMS, (int)stations.size())) + "/" +
      String(stations.size());
  tft.drawString(countStr, 310, 10, 1);

  // Station list
  int y = 48;
  for (int i = listOffset;
       i < min(listOffset + LIST_VISIBLE_ITEMS, (int)stations.size()); i++) {
    tft.setTextDatum(TL_DATUM);
    if (i == currentStationIndex) {
      tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
      tft.fillRect(8, y, 3, 16, TEXT_PRIMARY);
    } else {
      tft.setTextColor(TEXT_DIM, BG_COLOR);
    }

    String name = transliterate(stations[i].name);
    if (name.length() > 24)
      name = name.substring(0, 22) + "..";
    tft.drawString(name, 18, y, 2);
    y += 22;
  }

  // Right side controls (stacked vertically)
  // UP button (top right)
  if (listOffset > 0) {
    tft.fillTriangle(295, 60, 280, 80, 310, 80, TEXT_DIM); // Up arrow
  }

  // DOWN button (middle right)
  if (listOffset + LIST_VISIBLE_ITEMS < (int)stations.size()) {
    tft.fillTriangle(295, 170, 280, 150, 310, 150, TEXT_DIM); // Down arrow
  }

  // BACK button (bottom right)
  tft.drawRect(250, 200, 60, 30, TEXT_DIM);
  tft.setTextColor(TEXT_DIM, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("BACK", 280, 215, 2);
}

void gui_update_weather(float temp, int code) {
  currentTemp = temp;
  if (currentScene == SCENE_MAIN) {
    tft.fillRect(0, 218, 34, 22, BG_COLOR);
    tft.setTextColor(TEXT_MUTED, BG_COLOR);
    tft.setTextDatum(BL_DATUM);
    tft.drawString(String(temp, 0) + "C", 3, 238, 2);
  }
}

void gui_update_meta(String title) {
  lockTouch();
  currentSongTitle = title;
  if (currentScene == SCENE_MAIN) {
    // Setup scrolling parameters
    fullSongTitle = title.length() > 0 ? transliterate(title) : "---";
    needsScrolling = (fullSongTitle.length() > SONG_MAX_CHARS);
    scrollPosition = 0;
    scrollPauseCount = SCROLL_PAUSE / SCROLL_DELAY; // Pause at start
    lastScrollTime = millis();
    drawSongTitle();
  }
}

void gui_set_station(String name) {
  lockTouch();
  currentStationName = name;
  if (currentScene == SCENE_MAIN) {
    // Clear station name area (0 to 270, leaving mute button)
    tft.fillRect(0, 3, 270, 30, BG_COLOR);
    tft.setTextColor(TEXT_PRIMARY, BG_COLOR);
    tft.setTextDatum(TC_DATUM);
    String displayName = transliterate(name);
    if (displayName.length() > 17)
      displayName = displayName.substring(0, 15) + "..";
    tft.drawString(displayName, 135, 8, 4); // Center of 0-270 area
  }
}

// Simple animated visualizer (no ADC)
void updateVisualizer() {
  if (currentScene != SCENE_MAIN)
    return;
  if (millis() - lastVisUpdate < 80)
    return;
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
  lockTouch();
  if (currentScene != SCENE_MAIN)
    return;

  const int barWidth = 10;
  const int barGap = 2;
  const int segmentH = 5;
  const int segmentGap = 1;
  const int totalBarW = barWidth + barGap;
  const int startX = 16;
  const int maxSegments = 12;    // Max segments per bar
  const int reflectSegments = 3; // Reflection segments

  // Main visualizer area
  int mainAreaH = maxSegments * (segmentH + segmentGap);
  int reflectAreaH = reflectSegments * (segmentH + segmentGap);
  int baseY = VIS_Y + mainAreaH; // Bottom of main bars

  for (int i = 0; i < VIS_BARS; i++) {
    int x = startX + i * totalBarW;

    // Calculate how many segments to show (0-12)
    int segments = map(constrain((int)visValues[i], 0, VIS_HEIGHT), 0,
                       VIS_HEIGHT, 0, maxSegments);

    // Clear entire bar column (main + reflection)
    tft.fillRect(x, VIS_Y, barWidth, mainAreaH + reflectAreaH + 5, BG_COLOR);

    // Draw main bar segments (bottom to top)
    for (int s = 0; s < segments; s++) {
      int segY = baseY - (s + 1) * (segmentH + segmentGap);

      // Gradient color based on segment position
      uint16_t color;
      if (s < 4) {
        color = VIS_COLOR_LOW; // Bottom segments
      } else if (s < 7) {
        color = VIS_COLOR_MID; // Middle segments
      } else if (s < 10) {
        color = VIS_COLOR_HIGH; // Upper segments
      } else {
        color = VIS_COLOR_PEAK; // Peak segments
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
  unlockTouch();
  bool touched = ts.touched();
  TS_Point p;
  if (touched)
    p = ts.getPoint();
  lockTouch();

  if (!touched)
    return;

  int x = map(p.x, 200, 3800, 0, 320);
  int y = map(p.y, 200, 3800, 0, 240);

  static unsigned long lastTouch = 0;
  if (millis() - lastTouch < 300)
    return;
  lastTouch = millis();

  if (currentScene == SCENE_MAIN) {
    if (x >= BTN_LIST_X && x <= BTN_LIST_X + BTN_LIST_W && y >= BTN_LIST_Y &&
        y <= BTN_LIST_Y + BTN_LIST_H) {
      drawStationList();
    }
    // Mute button (top right)
    else if (x >= BTN_MUTE_X - BTN_MUTE_W / 2 - 5 &&
             x <= BTN_MUTE_X + BTN_MUTE_W / 2 + 5 &&
             y >= BTN_MUTE_Y - BTN_MUTE_H / 2 - 5 &&
             y <= BTN_MUTE_Y + BTN_MUTE_H / 2 + 5) {
      gui_toggle_mute();
    } else if (abs(x - BTN_VOL_DN_X) < BTN_VOL_SIZE / 2 &&
               abs(y - BTN_VOL_DN_Y) < BTN_VOL_SIZE / 2) {
      if (isMuted) {
        gui_toggle_mute(); // Unmute first
      }
      int v = audio.getVolume();
      if (v > 0) {
        audio.setVolume(v - 1);
        showVolume(v - 1);
      }
    } else if (abs(x - BTN_VOL_UP_X) < BTN_VOL_SIZE / 2 &&
               abs(y - BTN_VOL_UP_Y) < BTN_VOL_SIZE / 2) {
      if (isMuted) {
        gui_toggle_mute(); // Unmute first
      }
      int v = audio.getVolume();
      if (v < 21) {
        audio.setVolume(v + 1);
        showVolume(v + 1);
      }
    }
  } else if (currentScene == SCENE_LIST) {
    // BACK button (bottom right)
    if (x >= 250 && x <= 310 && y >= 200 && y <= 230) {
      listOffset = 0; // Reset scroll when leaving
      drawMainScreen();
    }
    // UP arrow (top right)
    else if (x >= 275 && x <= 315 && y >= 50 && y <= 90 && listOffset > 0) {
      listOffset -= LIST_VISIBLE_ITEMS;
      if (listOffset < 0)
        listOffset = 0;
      drawStationList();
    }
    // DOWN arrow (middle right)
    else if (x >= 275 && x <= 315 && y >= 140 && y <= 180) {
      int maxOffset = max(0, (int)stations.size() - LIST_VISIBLE_ITEMS);
      if (listOffset < maxOffset) {
        listOffset += LIST_VISIBLE_ITEMS;
        if (listOffset > maxOffset)
          listOffset = maxOffset;
        drawStationList();
      }
    }
    // Station selection
    else if (y >= 48 && y < 180 && x < 270) {
      int visibleIdx = (y - 48) / 22;
      int actualIdx = listOffset + visibleIdx;
      if (actualIdx >= 0 && actualIdx < (int)stations.size()) {
        playStation(actualIdx);
        listOffset = 0; // Reset scroll
        drawMainScreen();
      }
    }
  }
}

// Toggle mute state
void gui_toggle_mute() {
  if (isMuted) {
    // Unmute - restore volume
    isMuted = false;
    audio.setVolume(savedVolume);
    showVolume(savedVolume);
  } else {
    // Mute - save current volume and set to 0
    savedVolume = audio.getVolume();
    if (savedVolume == 0)
      savedVolume = 8; // Default if already 0
    isMuted = true;
    audio.setVolume(0);
    showVolume(0);
  }
  drawMuteButton();
}

// Set mute state (for web API)
void gui_set_mute(bool mute) {
  if (mute && !isMuted) {
    savedVolume = audio.getVolume();
    if (savedVolume == 0)
      savedVolume = 8;
    isMuted = true;
    audio.setVolume(0);
    showVolume(0);
  } else if (!mute && isMuted) {
    isMuted = false;
    audio.setVolume(savedVolume);
    showVolume(savedVolume);
  }
  drawMuteButton();
}

// Get mute state
bool gui_is_muted() { return isMuted; }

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

    // Scrolling song title update
    if (needsScrolling && millis() - lastScrollTime > SCROLL_DELAY) {
      lastScrollTime = millis();

      if (scrollPauseCount > 0) {
        // Pause at start/end
        scrollPauseCount--;
      } else {
        scrollPosition++;
        int totalLen = fullSongTitle.length() + 5; // 5 spaces separator
        if (scrollPosition >= totalLen) {
          scrollPosition = 0;
          scrollPauseCount = SCROLL_PAUSE / SCROLL_DELAY; // Pause when looping
        }
        drawSongTitle();
      }
    }
  }

  // Time update
  static unsigned long lastTime = 0;
  if (millis() - lastTime > 1000 && currentScene == SCENE_MAIN) {
    lastTime = millis();
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      lockTouch();
      // Time between IP and WiFi indicator - unified style
      tft.fillRect(165, 218, 52, 22, BG_COLOR);
      tft.setTextColor(TEXT_MUTED, BG_COLOR);
      tft.setTextDatum(BL_DATUM);
      char timeStr[6];
      strftime(timeStr, 6, "%H:%M", &timeinfo);
      tft.drawString(timeStr, 165, 238, 2);
    }
  }

  // WiFi signal update (every 3 seconds)
  static unsigned long lastWifi = 0;
  if (millis() - lastWifi > 3000 && currentScene == SCENE_MAIN) {
    lastWifi = millis();
    updateWifiSignal();
  }
}
