# ESP32 Internet Radio

Интернет-радио на ESP32 с тачскрин дисплеем (CYD - Cheap Yellow Display) и поддержкой Bluetooth колонок.

![ESP32 Radio](https://img.shields.io/badge/ESP32-Radio-blue)
![PlatformIO](https://img.shields.io/badge/PlatformIO-Build-orange)

## Возможности

- 🎵 Воспроизведение интернет-радио станций
- 📺 Тачскрин интерфейс с визуализатором
- 🔊 Поддержка Bluetooth колонок (A2DP Source)
- 🌐 Веб-интерфейс для управления
- 🌡️ Отображение погоды
- ⏰ Отображение времени
- 💾 Сохранение станций в памяти

## Оборудование

- **ESP32-2432S028R** (Cheap Yellow Display / CYD)
  - ESP32-WROOM-32
  - 2.8" TFT дисплей 320x240 (ST7789)
  - Резистивный тачскрин (XPT2046)
  - Встроенный DAC (GPIO25/26)

## Подключение

Проект использует встроенный DAC ESP32 для вывода звука. Для лучшего качества рекомендуется внешний I2S DAC (PCM5102, MAX98357A).

## Сборка

### Требования
- [PlatformIO](https://platformio.org/)
- ESP32 board

### Компиляция
```bash
pio run
```

### Загрузка
```bash
pio run --target upload
```

## Веб-интерфейс

После подключения к WiFi, откройте IP-адрес устройства в браузере для доступа к веб-интерфейсу:

- Управление станциями (добавить/удалить/воспроизвести)
- Подключение Bluetooth колонок
- Настройки погоды (координаты)

## API Endpoints

| Endpoint | Method | Описание |
|----------|--------|----------|
| `/api/status` | GET | Статус устройства |
| `/api/stations` | GET | Список станций |
| `/api/add-station` | POST | Добавить станцию |
| `/api/play?index=N` | POST | Воспроизвести станцию |
| `/api/delete-station?index=N` | POST | Удалить станцию |
| `/api/bt/status` | GET | Статус Bluetooth |
| `/api/bt/devices` | GET | Найденные BT устройства |
| `/api/bt/scan` | POST | Сканировать BT устройства |
| `/api/bt/connect?index=N` | POST | Подключиться к BT |
| `/api/bt/disconnect` | POST | Отключить BT |

## Структура проекта

```
internet_radio/
├── src/
│   ├── main.cpp      # Основной код
│   ├── gui.cpp       # Графический интерфейс
│   ├── gui.h
│   ├── web_server.h  # Веб-сервер и HTML
│   └── config.h      # Конфигурация
├── platformio.ini    # Настройки PlatformIO
└── README.md
```

## Библиотеки

- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) - драйвер дисплея
- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) - аудио
- [ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP) - Bluetooth A2DP
- [WiFiManager](https://github.com/tzapu/WiFiManager) - настройка WiFi
- [ArduinoJson](https://github.com/bblanchon/ArduinoJson) - JSON

## Лицензия

MIT License



