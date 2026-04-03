#include "Audio.h"
#include "config.h"
#include "gui.h"
#include "web_server.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WebServer.h>
#include <WiFiManager.h>
#include <XPT2046_Touchscreen.h>
#include <qrcode.h>
#include <time.h>

// Hardware Objects
TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);
Audio audio;  // I2S output to MAX98357A DAC amplifier
Preferences prefs;
WebServer server(80);

// Global State
std::vector<Station> stations;
int currentStationIndex = -1;
float weatherLat = LATITUDE;
float weatherLon = LONGITUDE;
int volume = 10;  // Default volume (MAX98357A has clean output)
int screenRotation = 1;  // Default rotation (landscape)
String detectedCity = "";
String detectedCountry = "";
String detectedTimezone = "";

// Function Prototypes
void setupDisplay();
void setupAudio();
void setupWiFi();
void setupWebServer();
void loadSettings();
void saveStations();
void playStation(int index);
void updateWeather();
void detectLocation();
void audioTask(void *param);

void setup() {
  Serial.begin(115200);
  delay(500);  // Give serial time to connect
  Serial.println("\n=== ESP32-S3 Internet Radio ===");

  // 1. Load settings first (for screen rotation)
  Serial.println("BOOT: loadSettings...");
  loadSettings();
  Serial.println("BOOT: loadSettings OK");

  // 2. Hardware Init
  Serial.println("BOOT: setupDisplay...");
  setupDisplay();
  Serial.println("BOOT: setupDisplay OK");
  Serial.println("BOOT: setupAudio...");
  setupAudio();
  Serial.println("BOOT: setupAudio OK");

  // 3. WiFi
  setupWiFi();

  // 4. Network Services - detect location by IP
  detectLocation();
  
  // Configure NTP with detected timezone or default
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  if (detectedTimezone.length() > 0) {
    setenv("TZ", detectedTimezone.c_str(), 1);
  } else {
    // Default: CET (UTC+1 winter) / CEST (UTC+2 summer)
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  }
  tzset();
  
  setupWebServer();
  
  // 5. Draw main UI after everything is ready
  gui_setup();
  gui_set_ip(WiFi.localIP().toString());
  
  // 6. Start playing & fetch weather
  updateWeather();

  if (!stations.empty()) {
    int startIndex = currentStationIndex;
    if (startIndex < 0 || startIndex >= (int)stations.size()) {
      startIndex = 0;
    }
    playStation(startIndex);
  }

  // 7. Launch audio on dedicated Core 0
  xTaskCreatePinnedToCore(audioTask, "audio", 8192, NULL,
    configMAX_PRIORITIES - 1, NULL, 0);
  Serial.println("BOOT: audioTask on Core 0");
}

// Audio on Core 0 — isolated from SPI on Core 1
void audioTask(void *param) {
  while (true) {
    audio.loop();
    vTaskDelay(1);
  }
}

void loop() {
  // Core 1: GUI + WebServer
  gui_loop();
  server.handleClient();

  static unsigned long lastWeather = 0;
  if (millis() - lastWeather > 600000) {
    lastWeather = millis();
    updateWeather();
  }
}

// -------------------------------------------------------------------------
// Implementations
// -------------------------------------------------------------------------

// Touch SPI - shares FSPI bus with TFT display
SPIClass touchSpi(FSPI);

void setupDisplay() {
  // Manual RST pulse — prevents white screen on cold boot / watchdog reset
  pinMode(TFT_RST, OUTPUT);
  digitalWrite(TFT_RST, HIGH); delay(10);
  digitalWrite(TFT_RST, LOW);  delay(50);
  digitalWrite(TFT_RST, HIGH); delay(150);

  Serial.println("  display: tft.init...");
  tft.init();
  Serial.println("  display: tft.init OK");
  tft.setRotation(screenRotation);
  tft.invertDisplay(false);
  tft.fillScreen(TFT_BLACK);
  Serial.println("  display: TFT configured");

  // Touch shares SPI bus with TFT (same MOSI/MISO/SCLK, different CS)
  Serial.println("  display: touch SPI begin...");
  touchSpi.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TOUCH_CS);
  Serial.println("  display: touch SPI OK");
  ts.begin(touchSpi);
  ts.setRotation(screenRotation);
  Serial.println("  display: touch configured");
}

void setupAudio() {
  // Enable MAX98357A amplifier (SD pin must be HIGH to exit shutdown)
  Serial.printf("  audio: enabling AMP_SD pin %d\n", AMP_SD);
  pinMode(AMP_SD, OUTPUT);
  digitalWrite(AMP_SD, HIGH);
  delay(10);  // Let amp wake up

  // Use PSRAM for large audio stream buffer (prevents stuttering)
  Serial.printf("  audio: PSRAM available = %d bytes\n", ESP.getPsramSize());
  if (ESP.getPsramSize() > 0) {
    audio.setBufsize(16000, 600000);  // 16KB RAM + 600KB PSRAM buffer
    Serial.println("  audio: large PSRAM buffer set");
  } else {
    audio.setBufsize(24000, 0);  // Fallback: larger RAM buffer
    Serial.println("  audio: RAM-only buffer set");
  }

  // I2S output to MAX98357A DAC amplifier
  Serial.printf("  audio: setPinout BCLK=%d LRC=%d DOUT=%d\n", I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.forceMono(true);   // MAX98357A is mono amp — save CPU
  audio.setVolume(volume);
  audio.setTone(-3, 0, 1);  // Mild bass cut for small 4Ohm 3W speaker
  Serial.println("  audio: configured OK");
}

void setupWiFi() {
  // Ensure WiFi credentials are saved persistently
  WiFi.persistent(true);
  WiFi.setAutoReconnect(true);

  WiFiManager wm;
  wm.setWiFiAutoReconnect(true);

  // Display Setup Info
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  tft.setCursor(10, 10);
  tft.println("Connect to WiFi:");

  tft.setTextSize(1);
  tft.setCursor(10, 40);
  tft.print("SSID: ");
  tft.println(WIFI_AP_NAME);

  tft.setCursor(10, 55);
  tft.print("Pass: ");
  tft.println(WIFI_AP_PASS);

  // Generate QR Code
  // WIFI:S:SSID;T:WPA;P:PASSWORD;;
  String qrData = "WIFI:S:" + String(WIFI_AP_NAME) +
                  ";T:WPA;P:" + String(WIFI_AP_PASS) + ";;";
  QRCode qrcode;
  uint8_t qrcodeData[qrcode_getBufferSize(3)];
  qrcode_initText(&qrcode, qrcodeData, 3, 0, qrData.c_str());

  int scale = 4;
  int startX = (tft.width() - (qrcode.size * scale)) / 2;
  int startY = 80;

  // Draw Background for QR
  tft.fillRect(startX - 5, startY - 5, (qrcode.size * scale) + 10,
               (qrcode.size * scale) + 10, TFT_WHITE);

  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        tft.fillRect(startX + (x * scale), startY + (y * scale), scale, scale,
                     TFT_BLACK);
      }
    }
  }

  // Callback when entering AP mode
  wm.setAPCallback([](WiFiManager *myWiFiManager) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(10, 10);
    tft.println("WiFi Setup Mode");
    tft.setTextSize(1);
    tft.setCursor(10, 40);
    tft.println("Connect to WiFi network:");
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, 55);
    tft.print("SSID: ");
    tft.println(myWiFiManager->getConfigPortalSSID());
    tft.setCursor(10, 70);
    tft.print("Pass: ");
    tft.println(WIFI_AP_PASS);
    tft.setCursor(10, 90);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.println("Then open 192.168.4.1");
    tft.println("in your browser");
  });

  // IMPORTANT: Do NOT call ESP.restart() on WiFi failure!
  // Software reset causes QIO bootloader crash on this Zbit flash chip.
  // Instead, keep retrying the config portal until WiFi is configured.
  wm.setConnectTimeout(15);
  // Config portal stays open for 5 minutes, then retries connection
  wm.setConfigPortalTimeout(300);

  while (true) {
    Serial.println("WiFi: Attempting autoConnect...");
    bool res = wm.autoConnect(WIFI_AP_NAME, WIFI_AP_PASS);
    if (res) {
      Serial.println("WiFi: Connected!");
      break;
    }
    Serial.println("WiFi: Config portal timed out, retrying...");
    // Show retry message on screen
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(10, 100);
    tft.println("Retrying WiFi...");
    delay(3000);
  }
  // WiFi connected - main screen will be drawn in setup()
}

void updateWeather() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Weather: No WiFi");
    return;
  }

  Serial.println("Weather: Fetching...");
  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(10000);
  
  HTTPClient http;
  http.setTimeout(10000);
  String url =
      "https://api.open-meteo.com/v1/forecast?latitude=" + String(weatherLat) +
      "&longitude=" + String(weatherLon) + "&current_weather=true";

  http.begin(client, url);
  int code = http.GET();
  Serial.print("Weather HTTP code: ");
  Serial.println(code);
  
  if (code == 200) {
    String payload = http.getString();
    DynamicJsonDocument doc(1024);
    deserializeJson(doc, payload);
    float temp = doc["current_weather"]["temperature"];
    int wcode = doc["current_weather"]["weathercode"];
    Serial.print("Weather temp: ");
    Serial.println(temp);
    gui_update_weather(temp, wcode);
  }
  http.end();
}

// Detect location by IP address using ip-api.com
void detectLocation() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Location: No WiFi");
    return;
  }

  Serial.println("Location: Detecting by IP...");
  WiFiClient client;
  HTTPClient http;
  http.setTimeout(5000);
  
  // ip-api.com provides free IP geolocation (no HTTPS needed)
  http.begin(client, "http://ip-api.com/json/?fields=status,country,city,lat,lon,timezone");
  int code = http.GET();
  
  Serial.print("Location HTTP code: ");
  Serial.println(code);
  
  if (code == 200) {
    String payload = http.getString();
    Serial.println("Location response: " + payload);
    
    DynamicJsonDocument doc(512);
    deserializeJson(doc, payload);
    
    if (doc["status"] == "success") {
      detectedCity = doc["city"].as<String>();
      detectedCountry = doc["country"].as<String>();
      String tz = doc["timezone"].as<String>();
      float lat = doc["lat"];
      float lon = doc["lon"];
      
      Serial.printf("Location: %s, %s (%.4f, %.4f) TZ: %s\n", 
                    detectedCity.c_str(), detectedCountry.c_str(), lat, lon, tz.c_str());
      
      // Update weather coordinates if not manually set
      if (weatherLat == LATITUDE && weatherLon == LONGITUDE) {
        weatherLat = lat;
        weatherLon = lon;
        Serial.println("Location: Updated weather coordinates from IP");
      }
      
      // Convert timezone to POSIX format for common timezones
      if (tz.startsWith("Europe/")) {
        // Most European timezones use CET/CEST
        detectedTimezone = "CET-1CEST,M3.5.0,M10.5.0/3";
        if (tz == "Europe/London" || tz == "Europe/Dublin" || tz == "Europe/Lisbon") {
          detectedTimezone = "GMT0BST,M3.5.0/1,M10.5.0";
        } else if (tz == "Europe/Moscow" || tz == "Europe/Minsk") {
          detectedTimezone = "MSK-3";
        } else if (tz == "Europe/Kiev" || tz == "Europe/Kyiv") {
          detectedTimezone = "EET-2EEST,M3.5.0/3,M10.5.0/4";
        }
      } else if (tz.startsWith("America/")) {
        if (tz == "America/New_York") {
          detectedTimezone = "EST5EDT,M3.2.0,M11.1.0";
        } else if (tz == "America/Los_Angeles") {
          detectedTimezone = "PST8PDT,M3.2.0,M11.1.0";
        } else if (tz == "America/Chicago") {
          detectedTimezone = "CST6CDT,M3.2.0,M11.1.0";
        }
      } else if (tz.startsWith("Asia/")) {
        if (tz == "Asia/Tokyo") {
          detectedTimezone = "JST-9";
        } else if (tz == "Asia/Shanghai" || tz == "Asia/Hong_Kong") {
          detectedTimezone = "CST-8";
        }
      }
    }
  }
  http.end();
}

void setupWebServer() {
  server.on("/", HTTP_GET,
            []() { server.send_P(200, "text/html", index_html); });

  server.on("/api/status", HTTP_GET, []() {
    DynamicJsonDocument doc(768);
    doc["volume"] = audio.getVolume();
    doc["muted"] = gui_is_muted();
    doc["rssi"] = WiFi.RSSI();
    doc["currentStation"] =
        (currentStationIndex >= 0 && currentStationIndex < (int)stations.size())
            ? stations[currentStationIndex].name
            : "Stopped";
    doc["currentIndex"] = currentStationIndex;
    doc["city"] = detectedCity;
    doc["country"] = detectedCountry;
    doc["lat"] = weatherLat;
    doc["lon"] = weatherLon;
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/stations", HTTP_GET, []() {
    DynamicJsonDocument doc(4096);
    JsonArray arr = doc.to<JsonArray>();
    for (const auto &s : stations) {
      JsonObject obj = arr.createNestedObject();
      obj["name"] = s.name;
      obj["url"] = s.url;
    }
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/add-station", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      String body = server.arg("plain");
      DynamicJsonDocument doc(512);
      deserializeJson(doc, body);
      stations.push_back({doc["name"].as<String>(), doc["url"].as<String>()});
      saveStations();
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  server.on("/api/play", HTTP_POST, []() {
    if (server.hasArg("index")) {
      int idx = server.arg("index").toInt();
      playStation(idx);
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  server.on("/api/delete-station", HTTP_POST, []() {
    if (server.hasArg("index")) {
      int idx = server.arg("index").toInt();
      if (idx >= 0 && idx < (int)stations.size()) {
        stations.erase(stations.begin() + idx);
        saveStations();
      }
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  // Play URL directly (for Radio Browser integration)
  server.on("/api/play-url", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      String body = server.arg("plain");
      DynamicJsonDocument doc(1024);
      deserializeJson(doc, body);
      String url = doc["url"].as<String>();
      String name = doc["name"].as<String>();
      if (url.length() > 0) {
        currentStationIndex = -1;  // Not from station list
        audio.connecttohost(url.c_str());
        gui_set_station(name.length() > 0 ? name : "Online Radio");
        server.send(200, "application/json", "{\"status\":\"ok\"}");
      } else {
        server.send(400, "application/json", "{\"error\":\"No URL\"}");
      }
    } else {
      server.send(400);
    }
  });

  server.on("/api/save-config", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      String body = server.arg("plain");
      DynamicJsonDocument doc(512);
      deserializeJson(doc, body);
      weatherLat = doc["lat"];
      weatherLon = doc["lon"];
      prefs.begin("radio", false);
      prefs.putFloat("lat", weatherLat);
      prefs.putFloat("lon", weatherLon);
      prefs.end();
      updateWeather();
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  // Volume control
  server.on("/api/volume", HTTP_GET, []() {
    DynamicJsonDocument doc(64);
    doc["volume"] = audio.getVolume();
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/volume", HTTP_POST, []() {
    if (server.hasArg("value")) {
      int vol = server.arg("value").toInt();
      vol = constrain(vol, 0, 15);  // Limit for 3W speaker
      if (gui_is_muted()) {
        gui_set_mute(false);  // Unmute when changing volume
      }
      audio.setVolume(vol);
      volume = vol;
      gui_update_volume(vol);  // Update display
      prefs.begin("radio", false);
      prefs.putInt("vol", vol);
      prefs.end();
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  // Mute control
  server.on("/api/mute", HTTP_POST, []() {
    if (server.hasArg("value")) {
      bool mute = server.arg("value") == "true" || server.arg("value") == "1";
      gui_set_mute(mute);
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      // Toggle mute
      gui_toggle_mute();
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    }
  });

  // Screen rotation
  server.on("/api/rotation", HTTP_GET, []() {
    DynamicJsonDocument doc(64);
    doc["rotation"] = screenRotation;
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/rotation", HTTP_POST, []() {
    if (server.hasArg("value")) {
      int rot = server.arg("value").toInt();
      rot = constrain(rot, 0, 3);
      screenRotation = rot;
      tft.setRotation(rot);
      ts.setRotation(rot);
      prefs.begin("radio", false);
      prefs.putInt("rotation", rot);
      prefs.end();
      gui_setup();  // Redraw screen
      gui_set_ip(WiFi.localIP().toString());
      server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
      server.send(400);
    }
  });

  server.begin();
}

void loadSettings() {
  prefs.begin("radio", false);
  volume = prefs.getInt("vol", 12);
  weatherLat = prefs.getFloat("lat", LATITUDE);
  weatherLon = prefs.getFloat("lon", LONGITUDE);
  screenRotation = prefs.getInt("rotation", 1);
  currentStationIndex = prefs.getInt("lastStation", 0);
  String stationJson = prefs.getString("stations", "[]");
  prefs.end();

  DynamicJsonDocument doc(4096);
  deserializeJson(doc, stationJson);
  JsonArray arr = doc.as<JsonArray>();
  stations.clear();
  for (JsonObject obj : arr) {
    stations.push_back({obj["name"].as<String>(), obj["url"].as<String>()});
  }

  if (stations.empty()) {
    stations.push_back(
        {"Lofi Girl", "https://play.streamafrica.net/lofiradio"});
    stations.push_back(
        {"Radio Paradise", "http://stream.radioparadise.com/aac-128"});
    stations.push_back(
        {"SomaFM Groove Salad", "http://ice1.somafm.com/groovesalad-128-mp3"});
  }
}

void saveStations() {
  DynamicJsonDocument doc(4096);
  JsonArray arr = doc.to<JsonArray>();
  for (const auto &s : stations) {
    JsonObject obj = arr.createNestedObject();
    obj["name"] = s.name;
    obj["url"] = s.url;
  }
  String out;
  serializeJson(doc, out);
  prefs.begin("radio", false);
  prefs.putString("stations", out);
  prefs.end();
}

void playStation(int index) {
  if (index >= 0 && index < (int)stations.size()) {
    currentStationIndex = index;
    audio.connecttohost(stations[index].url.c_str());
    gui_set_station(stations[index].name);
    
    // Save last played station
    prefs.begin("radio", false);
    prefs.putInt("lastStation", index);
    prefs.end();
  }
}

// Audio Callbacks
void audio_info(const char *info) {
  Serial.print("info        ");
  Serial.println(info);
}
void audio_showstation(const char *info) {
  // gui_update_meta(String(info));
}
void audio_showstreamtitle(const char *info) { gui_update_meta(String(info)); }
