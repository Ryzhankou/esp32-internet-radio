#include "Audio.h"
#include "config.h"
#include "gui.h"
#include "web_server.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <XPT2046_Touchscreen.h>
#include <qrcode.h>
#include <time.h>

// Hardware Objects
TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);

#if defined(ESP32_S3_N16R8)
// S3 does NOT have internal DAC, must use no-args constructor
Audio audio;
#else
// Standard ESP32 can use internal DAC if configured
#if AUDIO_INTERNAL_DAC
Audio audio(true, I2S_DAC_CHANNEL_BOTH_EN);
#else
Audio audio;
#endif
#endif

Preferences prefs;
WebServer server(80);

// Global State
std::vector<Station> stations;
int currentStationIndex = -1;
float weatherLat = LATITUDE;
float weatherLon = LONGITUDE;
int volume = 8;         // Lower default volume reduces DAC noise
int screenRotation = 1; // Default rotation (landscape)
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

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n\n--- BOOT START ---");
  Serial.flush();

  // 1. Load settings first (for screen rotation)
  loadSettings();
  Serial.println("Step 1: Settings loaded");
  Serial.flush();

  // Add pin check
#if defined(TFT_MOSI) && defined(TFT_SCLK) && defined(TFT_CS)
  Serial.printf("TFT Pins: MOSI=%d SCLK=%d CS=%d DC=%d RST=%d MISO=%d\n",
                TFT_MOSI, TFT_SCLK, TFT_CS, TFT_DC, TFT_RST, TFT_MISO);
  Serial.flush();
#endif

  // 2. Hardware Init
  Serial.println("Step 2: Setting up Display...");
  Serial.flush();
  setupDisplay();
  Serial.println("Display initialized.");
  Serial.flush();

  Serial.println("Step 3: Setting up Audio...");
  Serial.flush();
  setupAudio();
  Serial.println("Audio initialized.");
  Serial.flush();

  // 4. GUI Init - Draw UI early so user doesn't see white screen during
  // WiFi/services
  gui_setup();

  // 3. WiFi (Blocked until connected or AP setup)
  setupWiFi();

  // 5. Network Services - detect location by IP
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
  gui_set_ip(WiFi.localIP().toString());

  // 6. Start playing & fetch weather
  updateWeather();

  if (!stations.empty()) {
    // Resume last played station, or first if invalid
    int startIndex = currentStationIndex;
    if (startIndex < 0 || startIndex >= (int)stations.size()) {
      startIndex = 0;
    }
    playStation(startIndex);
  }
}

void loop() {
  audio.loop();
  gui_loop();
  server.handleClient(); // Standard WebServer needs polling

  static unsigned long lastWeather = 0;
  if (millis() - lastWeather > 600000) { // 10 mins
    lastWeather = millis();
    updateWeather();
  }
}

// -------------------------------------------------------------------------
// Implementations
// -------------------------------------------------------------------------

// Touch SPI passed to XPT2046
// Removed to avoid conflict if sharing pins

void setupDisplay() {
  // 1. Force backlight ON (GPIO 21 on Sunton S3)
  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);

  // 2. Force TOUCH_CS HIGH to avoid SPI bus conflict during TFT init
#if defined(TOUCH_CS)
  pinMode(TOUCH_CS, OUTPUT);
  digitalWrite(TOUCH_CS, HIGH);
  delay(10);
#endif

  // 3. Explicitly start SPI on target pins for S3 Stability
  // TFT_MISO is 13 (shared with touch), TFT_SCLK is 12, TFT_MOSI is 11, TFT_CS
  // is 10
  SPI.begin(12, 13, 11, 10);
  delay(5);

  tft.init();
  tft.setRotation(screenRotation);
  tft.invertDisplay(false);
  tft.fillScreen(TFT_BLACK);

  // Quick diagnostic text
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.drawString("TFT OK", 10, 10, 2);
  delay(500); // Give user time to see it

  // 4. Initialize Touch
  ts.begin(SPI);
  ts.setRotation(screenRotation);
}

void setupAudio() {
#if AUDIO_INTERNAL_DAC
  // CYD uses internal DAC on GPIO25/GPIO26 for audio output
  audio.forceMono(true);    // Mono reduces noise
  audio.setTone(-2, 0, -3); // Reduce bass/treble to minimize DAC noise
#else
  // External I2S (MAX98357A etc)
  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.forceMono(true);

#ifdef AMP_SD
  pinMode(AMP_SD, OUTPUT);
  digitalWrite(AMP_SD, HIGH); // Enable Amplifier
#endif
#endif
  audio.setVolume(volume);
}

void setupWiFi() {
  // Ensure WiFi credentials are saved persistently
  WiFi.persistent(true);
  WiFi.setAutoReconnect(true);

  WiFiManager wm;
  wm.setWiFiAutoReconnect(true);

  // Display Setup Info
  lockTouch();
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
  lockTouch();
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
    lockTouch();
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(10, 10);
    tft.println("Connection Failed!");
    tft.println("Starting Config AP...");
    tft.print("SSID: ");
    tft.println(myWiFiManager->getConfigPortalSSID());
  });

  // Set connect timeout (seconds)
  wm.setConnectTimeout(30);

  bool res = wm.autoConnect(WIFI_AP_NAME, WIFI_AP_PASS);
  if (!res) {
    ESP.restart();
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
  http.begin(
      client,
      "http://ip-api.com/json/?fields=status,country,city,lat,lon,timezone");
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
                    detectedCity.c_str(), detectedCountry.c_str(), lat, lon,
                    tz.c_str());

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
        if (tz == "Europe/London" || tz == "Europe/Dublin" ||
            tz == "Europe/Lisbon") {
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
        currentStationIndex = -1; // Not from station list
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
      vol = constrain(vol, 0, 21);
      if (gui_is_muted()) {
        gui_set_mute(false); // Unmute when changing volume
      }
      audio.setVolume(vol);
      volume = vol;
      gui_update_volume(vol); // Update display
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
      gui_setup(); // Redraw screen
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

  Serial.println("Parsing stations...");
  Serial.flush();

  if (stationJson == "[]" || stationJson.length() < 3) {
    Serial.println("Empty/Default JSON, skipping parse.");
  } else {
    // 4096 is quite large, but S3 has 320KB RAM.
    // Static ensures it doesn't blow the stack.
    static StaticJsonDocument<4096> doc;
    doc.clear();
    DeserializationError error = deserializeJson(doc, stationJson);
    if (error) {
      Serial.print("JSON Error: ");
      Serial.println(error.c_str());
    } else {
      JsonArray arr = doc.as<JsonArray>();
      stations.clear();
      for (JsonObject obj : arr) {
        stations.push_back({obj["name"].as<String>(), obj["url"].as<String>()});
      }
    }
  }

  if (stations.empty()) {
    Serial.println("Using default stations");
    stations.push_back(
        {"Lofi Girl", "https://play.streamafrica.net/lofiradio"});
    stations.push_back(
        {"Radio Paradise", "http://stream.radioparadise.com/aac-320"});
  }
  Serial.println("Stations loaded");
  Serial.flush();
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
