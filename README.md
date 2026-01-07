# ESP32 Internet Radio

A feature-rich internet radio player built on ESP32 with a touchscreen display (CYD - Cheap Yellow Display).

![ESP32 Radio](https://img.shields.io/badge/ESP32-Internet_Radio-blue)
![PlatformIO](https://img.shields.io/badge/PlatformIO-Build-orange)
![License](https://img.shields.io/badge/License-MIT-green)

## Features

- 🎵 **Internet Radio Streaming** - Play thousands of online radio stations
- 📻 **Radio Browser Integration** - Search and discover stations from [Radio Browser](https://www.radio-browser.info/) database
- 📺 **Touch Interface** - Intuitive touchscreen UI with animated audio visualizer
- 🌐 **Web Interface** - Full control via responsive web UI from any device
- 🔇 **Mute Control** - Quick mute/unmute from device or web interface
- 📜 **Scrolling Titles** - Long song titles scroll automatically (marquee effect)
- 🌡️ **Weather Display** - Current temperature auto-detected by IP location
- ⏰ **Time Display** - Synchronized time via NTP with auto-detected timezone
- 📍 **Auto Location** - City, country, and coordinates detected by IP
- 📶 **WiFi Signal Indicator** - Visual signal strength display
- 💾 **Persistent Storage** - Saved stations and settings survive reboots
- 🔄 **Screen Rotation** - Configurable display orientation

## Hardware

- **ESP32-2432S028R** (Cheap Yellow Display / CYD)
  - ESP32-WROOM-32 module
  - 2.8" TFT display 320x240 (ILI9341/ST7789)
  - Resistive touchscreen (XPT2046)
  - Built-in DAC (GPIO25/26)
  - Built-in speaker amplifier

## Screenshots

### Device Interface
- Station name and scrolling song title
- Animated audio visualizer
- Volume controls with mute button
- Bottom info bar: Temperature, IP, Time, WiFi signal

### Web Interface
- Station management (add/edit/delete)
- Radio Browser search (by name, country, popularity)
- Volume and rotation controls
- Save favorite stations

## Installation

### Requirements
- [PlatformIO](https://platformio.org/) (VSCode extension or CLI)
- USB cable for flashing

### Build & Upload

```bash
# Clone the repository
git clone https://github.com/Ryzhankou/esp32-internet-radio.git
cd esp32-internet-radio

# Build the project
pio run

# Upload to device
pio run --target upload

# Monitor serial output (optional)
pio device monitor --baud 115200
```

## First Setup

1. **WiFi Configuration**: On first boot, the device creates an access point named `RadioSetup`. Connect to it and configure your WiFi credentials.

2. **Access Web Interface**: After connecting to WiFi, the device displays its IP address on screen. Open this IP in your browser.

3. **Add Stations**: Use the web interface to search Radio Browser or manually add station URLs.

## Web Interface

Access the web interface by opening the device's IP address in any browser:

- **My Stations** - Manage your saved radio stations
- **Radio Browser** - Search millions of stations by name, country, or popularity
- **Audio Settings** - Volume control and mute
- **Display Settings** - Screen rotation
- **Weather & Location** - Auto-detected city/country, manual coordinate override

## API Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/status` | GET | Device status (current station, volume, mute state) |
| `/api/stations` | GET | List of saved stations |
| `/api/add-station` | POST | Add new station `{name, url}` |
| `/api/play?index=N` | POST | Play station by index |
| `/api/play-url` | POST | Play URL directly `{url}` |
| `/api/delete-station?index=N` | POST | Delete station |
| `/api/volume` | POST | Set volume `{volume: 0-21}` |
| `/api/mute` | POST | Toggle mute state |
| `/api/set-rotation` | POST | Set screen rotation `{rotation: 0-3}` |
| `/api/save-config` | POST | Save weather coordinates `{lat, lon}` |

## Project Structure

```
internet_radio/
├── src/
│   ├── main.cpp        # Main application logic
│   ├── gui.cpp         # Graphics and touch handling
│   ├── gui.h           # GUI function declarations
│   ├── web_server.h    # Web server and HTML/CSS/JS
│   └── config.h        # Pin definitions and constants
├── platformio.ini      # PlatformIO configuration
├── LICENSE             # MIT License
└── README.md           # This file
```

## Libraries Used

- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) - TFT display driver
- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) - Audio streaming
- [WiFiManager](https://github.com/tzapu/WiFiManager) - WiFi configuration portal
- [ArduinoJson](https://github.com/bblanchon/ArduinoJson) - JSON parsing
- [XPT2046_Touchscreen](https://github.com/PaulStoffregen/XPT2046_Touchscreen) - Touch input

## External Services

- **[Radio Browser](https://www.radio-browser.info/)** - Free community database of internet radio stations
- **[Open-Meteo](https://open-meteo.com/)** - Free weather API
- **[ip-api.com](http://ip-api.com/)** - Free IP geolocation (city, country, coordinates, timezone)

## Troubleshooting

### WiFi not connecting
- The device stores WiFi credentials in NVS. If connection fails, it will start the configuration portal.
- To force reset WiFi settings, erase the flash: `pio run --target erase`

### No sound
- Check volume level (not muted)
- Verify the station URL is valid and streaming
- Some stations may be geo-restricted

### Display issues
- Try different rotation settings via web interface
- Check TFT_eSPI configuration in `platformio.ini`

## Contributing

Contributions are welcome! Please feel free to submit issues and pull requests.

## License

This project is free and open-source software released under the **MIT License**.

See the [LICENSE](LICENSE) file for full license text.

You are free to:
- Use this software for any purpose
- Modify and distribute the code
- Use it in commercial projects

## Author

Created by [Ryzhankou](https://github.com/Ryzhankou)

---

⭐ If you find this project useful, please consider giving it a star on GitHub!
