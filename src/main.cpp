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
#include "BluetoothA2DPSource.h"
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_bt_device.h>
#include <esp_gap_bt_api.h>

// Hardware Objects
TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);
Audio audio(true, I2S_DAC_CHANNEL_BOTH_EN); // Use internal DAC (GPIO25/26)
Preferences prefs;
WebServer server(80);

// Global State
std::vector<Station> stations;
int currentStationIndex = -1;
float weatherLat = LATITUDE;
float weatherLon = LONGITUDE;
int volume = 8;  // Lower default volume reduces DAC noise

// Bluetooth A2DP State
BluetoothA2DPSource a2dp_source;
bool btEnabled = false;
bool btConnected = false;
bool btScanning = false;
String btConnectedDevice = "";
String btScannedDevices[10];
int btScannedCount = 0;
String btTargetDevice = "";

// Audio buffer for Bluetooth streaming (ring buffer)
#define BT_AUDIO_BUFFER_SIZE 8192
int16_t btAudioBuffer[BT_AUDIO_BUFFER_SIZE];
volatile int btAudioWritePos = 0;
volatile int btAudioReadPos = 0;
volatile bool btAudioReady = false;

// Function Prototypes
void setupDisplay();
void setupAudio();
void setupWiFi();
void setupWebServer();
void loadSettings();
void saveStations();
void playStation(int index);
void updateWeather();

// Bluetooth functions
void bt_toggle();
void bt_startScan();
void bt_connect(int index);
void bt_disconnect();
bool bt_isConnected();
String bt_getDeviceName();
String* bt_getScannedDevices();
int bt_getScannedCount();
void bt_savePairedDevice();
void bt_loadPairedDevice();
void bt_gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param);

void setup() {
  Serial.begin(115200);

  // 1. Hardware Init
  setupDisplay();
  setupAudio();

  // 2. WiFi & Config
  loadSettings();
  setupWiFi();

  // 3. Network Services
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  // Poland timezone: CET (UTC+1 winter) / CEST (UTC+2 summer)
  // POSIX format with automatic DST switching
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  
  setupWebServer();
  
  // 3.5 Register Bluetooth GAP callback for device discovery
  esp_bt_gap_register_callback(bt_gap_callback);
  
  // 4. Draw main UI after everything is ready
  gui_setup();
  gui_set_ip(WiFi.localIP().toString());
  
  // 5. Start playing & fetch weather
  updateWeather();
  
  if (!stations.empty()) {
    playStation(0);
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

// Touch SPI
SPIClass touchSpi(VSPI);

void setupDisplay() {
  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(false);  // Fix color inversion
  tft.fillScreen(TFT_BLACK);

  // Initialize Touch SPI (CLK=25, MISO=39, MOSI=32, CS=33)
  touchSpi.begin(25, 39, 32, 33);
  ts.begin(touchSpi);
  ts.setRotation(1);
}

void setupAudio() {
  // CYD uses internal DAC on GPIO25/GPIO26 for audio output
  audio.forceMono(true);        // Mono reduces noise
  audio.setTone(-2, 0, -3);     // Reduce bass/treble to minimize DAC noise
  audio.setVolume(volume);
}

void setupWiFi() {
  WiFiManager wm;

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

void setupWebServer() {
  server.on("/", HTTP_GET,
            []() { server.send_P(200, "text/html", index_html); });

  server.on("/api/status", HTTP_GET, []() {
    DynamicJsonDocument doc(512);
    doc["volume"] = audio.getVolume();
    doc["rssi"] = WiFi.RSSI();
    doc["currentStation"] =
        (currentStationIndex >= 0 && currentStationIndex < (int)stations.size())
            ? stations[currentStationIndex].name
            : "Stopped";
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

  // Bluetooth API endpoints
  server.on("/api/bt/status", HTTP_GET, []() {
    DynamicJsonDocument doc(256);
    doc["connected"] = btConnected;
    doc["scanning"] = btScanning;
    doc["device"] = btConnectedDevice;
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/bt/devices", HTTP_GET, []() {
    DynamicJsonDocument doc(1024);
    JsonArray arr = doc.to<JsonArray>();
    for (int i = 0; i < btScannedCount; i++) {
      arr.add(btScannedDevices[i]);
    }
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.on("/api/bt/scan", HTTP_POST, []() {
    bt_startScan();
    server.send(200, "application/json", "{\"status\":\"scanning\"}");
  });

  server.on("/api/bt/connect", HTTP_POST, []() {
    if (server.hasArg("index")) {
      int idx = server.arg("index").toInt();
      bt_connect(idx);
      server.send(200, "application/json", "{\"status\":\"connecting\"}");
    } else {
      server.send(400);
    }
  });

  server.on("/api/bt/disconnect", HTTP_POST, []() {
    bt_disconnect();
    server.send(200, "application/json", "{\"status\":\"disconnected\"}");
  });

  server.begin();
}

void loadSettings() {
  prefs.begin("radio", false);
  volume = prefs.getInt("vol", 12);
  weatherLat = prefs.getFloat("lat", LATITUDE);
  weatherLon = prefs.getFloat("lon", LONGITUDE);
  String stationJson = prefs.getString("stations", "[]");
  btConnectedDevice = prefs.getString("btDevice", "");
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
        {"Radio Paradise", "http://stream.radioparadise.com/aac-320"});
  }
  
  if (btConnectedDevice.length() > 0) {
    Serial.print("BT: Loaded saved device: ");
    Serial.println(btConnectedDevice);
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
  }
}

// -------------------------------------------------------------------------
// Bluetooth A2DP Implementation
// -------------------------------------------------------------------------

// Callback for A2DP connection state
void bt_connection_state_callback(esp_a2d_connection_state_t state, void *ptr) {
  if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    btConnected = true;
    Serial.println("BT: Connected!");
    gui_set_bt_status(true, btConnectedDevice);
    bt_savePairedDevice();
  } else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
    btConnected = false;
    Serial.println("BT: Disconnected");
    gui_set_bt_status(false, "");
  }
}

// Sound generation for BT streaming
float btPhase = 0;
uint32_t btSampleRate = 44100;

// Get audio samples from ring buffer or generate test tone
int32_t bt_audio_data_callback(Frame *frame, int32_t frame_count) {
  // Check if we have data in the ring buffer
  int available = (btAudioWritePos - btAudioReadPos + BT_AUDIO_BUFFER_SIZE) % BT_AUDIO_BUFFER_SIZE;
  
  if (btAudioReady && available >= frame_count * 2) {
    // Read from ring buffer (stereo interleaved)
    for (int i = 0; i < frame_count; i++) {
      frame[i].channel1 = btAudioBuffer[btAudioReadPos];
      btAudioReadPos = (btAudioReadPos + 1) % BT_AUDIO_BUFFER_SIZE;
      frame[i].channel2 = btAudioBuffer[btAudioReadPos];
      btAudioReadPos = (btAudioReadPos + 1) % BT_AUDIO_BUFFER_SIZE;
    }
  } else {
    // No data - output silence
    for (int i = 0; i < frame_count; i++) {
      frame[i].channel1 = 0;
      frame[i].channel2 = 0;
    }
  }
  return frame_count;
}

// Write PCM samples to BT ring buffer (called from audio library)
void bt_write_audio(int16_t* samples, int count) {
  if (!btConnected) return;
  
  for (int i = 0; i < count; i++) {
    btAudioBuffer[btAudioWritePos] = samples[i];
    btAudioWritePos = (btAudioWritePos + 1) % BT_AUDIO_BUFFER_SIZE;
  }
  btAudioReady = true;
}

void bt_toggle() {
  if (btEnabled) {
    bt_disconnect();
    btEnabled = false;
  } else {
    btEnabled = true;
    bt_startScan();
  }
}

void bt_startScan() {
  Serial.println("BT: Starting scan...");
  btScanning = true;
  btScannedCount = 0;
  gui_show_bt_scan();
  
  // Initialize Bluetooth if not done
  if (!btStarted()) {
    if (!btStart()) {
      Serial.println("BT: Failed to start Bluetooth");
      btScanning = false;
      gui_hide_bt_scan();
      return;
    }
  }
  
  if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_UNINITIALIZED) {
    if (esp_bluedroid_init() != ESP_OK) {
      Serial.println("BT: Failed to init bluedroid");
      btScanning = false;
      gui_hide_bt_scan();
      return;
    }
  }
  
  if (esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED) {
    if (esp_bluedroid_enable() != ESP_OK) {
      Serial.println("BT: Failed to enable bluedroid");
      btScanning = false;
      gui_hide_bt_scan();
      return;
    }
  }
  
  // Start discovery
  esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
  
  // Set a timer to stop scanning
  static unsigned long scanStart = millis();
  scanStart = millis();
}

// GAP callback for device discovery
void bt_gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param) {
  if (event == ESP_BT_GAP_DISC_RES_EVT) {
    // Device found
    char bda_str[18];
    sprintf(bda_str, "%02x:%02x:%02x:%02x:%02x:%02x",
            param->disc_res.bda[0], param->disc_res.bda[1], param->disc_res.bda[2],
            param->disc_res.bda[3], param->disc_res.bda[4], param->disc_res.bda[5]);
    
    String deviceName = "";
    for (int i = 0; i < param->disc_res.num_prop; i++) {
      if (param->disc_res.prop[i].type == ESP_BT_GAP_DEV_PROP_EIR) {
        uint8_t *eir = (uint8_t *)param->disc_res.prop[i].val;
        uint8_t *name = NULL;
        uint8_t name_len = 0;
        name = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &name_len);
        if (!name) {
          name = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &name_len);
        }
        if (name && name_len > 0) {
          deviceName = String((char *)name).substring(0, name_len);
        }
      }
      if (param->disc_res.prop[i].type == ESP_BT_GAP_DEV_PROP_BDNAME) {
        deviceName = String((char *)param->disc_res.prop[i].val);
      }
    }
    
    if (deviceName.length() == 0) {
      deviceName = String(bda_str);
    }
    
    // Check for A2DP sink capability (audio device)
    bool isAudioDevice = false;
    for (int i = 0; i < param->disc_res.num_prop; i++) {
      if (param->disc_res.prop[i].type == ESP_BT_GAP_DEV_PROP_COD) {
        uint32_t cod = *(uint32_t *)param->disc_res.prop[i].val;
        // Check if it's an audio device (major service class includes Audio)
        if (esp_bt_gap_is_valid_cod(cod)) {
          uint32_t major = esp_bt_gap_get_cod_major_dev(cod);
          if (major == ESP_BT_COD_MAJOR_DEV_AV) {
            isAudioDevice = true;
          }
        }
      }
    }
    
    // Add to list if it looks like an audio device or has a name
    if (btScannedCount < 10 && (isAudioDevice || deviceName.length() > 0)) {
      // Check for duplicates
      bool isDuplicate = false;
      for (int i = 0; i < btScannedCount; i++) {
        if (btScannedDevices[i] == deviceName) {
          isDuplicate = true;
          break;
        }
      }
      if (!isDuplicate) {
        btScannedDevices[btScannedCount] = deviceName;
        btScannedCount++;
        Serial.print("BT: Found device: ");
        Serial.println(deviceName);
        gui_update_bt_devices(btScannedDevices, btScannedCount);
      }
    }
  } else if (event == ESP_BT_GAP_DISC_STATE_CHANGED_EVT) {
    if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
      btScanning = false;
      Serial.println("BT: Scan complete");
      gui_hide_bt_scan();
    }
  }
}

void bt_connect(int index) {
  if (index < 0 || index >= btScannedCount) return;
  
  btTargetDevice = btScannedDevices[index];
  btConnectedDevice = btTargetDevice;
  Serial.print("BT: Connecting to ");
  Serial.println(btTargetDevice);
  
  // Stop any ongoing scan
  esp_bt_gap_cancel_discovery();
  
  // Start A2DP source connection
  a2dp_source.set_auto_reconnect(false);
  a2dp_source.set_on_connection_state_changed(bt_connection_state_callback);
  
  // Start the A2DP source and connect to the device
  a2dp_source.start(btTargetDevice.c_str(), bt_audio_data_callback);
  
  gui_show_bt_scan(); // Show "Connecting..."
}

void bt_disconnect() {
  Serial.println("BT: Disconnecting...");
  a2dp_source.disconnect();
  a2dp_source.end(false);
  btConnected = false;
  btConnectedDevice = "";
  gui_set_bt_status(false, "");
}

bool bt_isConnected() {
  return btConnected;
}

String bt_getDeviceName() {
  return btConnectedDevice;
}

String* bt_getScannedDevices() {
  return btScannedDevices;
}

int bt_getScannedCount() {
  return btScannedCount;
}

void bt_savePairedDevice() {
  if (btConnectedDevice.length() > 0) {
    prefs.begin("radio", false);
    prefs.putString("btDevice", btConnectedDevice);
    prefs.end();
    Serial.print("BT: Saved paired device: ");
    Serial.println(btConnectedDevice);
  }
}

void bt_loadPairedDevice() {
  prefs.begin("radio", true);
  btConnectedDevice = prefs.getString("btDevice", "");
  prefs.end();
  if (btConnectedDevice.length() > 0) {
    Serial.print("BT: Loaded paired device: ");
    Serial.println(btConnectedDevice);
  }
}

// Auto-reconnect to saved device
void bt_autoReconnect() {
  if (btConnectedDevice.length() > 0 && !btConnected) {
    Serial.println("BT: Auto-reconnecting...");
    a2dp_source.set_auto_reconnect(true);
    a2dp_source.set_on_connection_state_changed(bt_connection_state_callback);
    a2dp_source.start(btConnectedDevice.c_str(), bt_audio_data_callback);
  }
}

// -------------------------------------------------------------------------
// Audio Callbacks
// -------------------------------------------------------------------------

void audio_info(const char *info) {
  Serial.print("info        ");
  Serial.println(info);
}
void audio_showstation(const char *info) {
  // gui_update_meta(String(info));
}
void audio_showstreamtitle(const char *info) { gui_update_meta(String(info)); }
