#pragma once
#include <Arduino.h>

void gui_setup();
void gui_loop();
void gui_update_weather(float temp, int code);
void gui_update_meta(String title);
void gui_set_station(String name);
void gui_set_ip(String ip);

// Bluetooth GUI functions
void gui_set_bt_status(bool connected, String deviceName = "");
void gui_show_bt_scan();
void gui_update_bt_devices(String devices[], int count);
void gui_hide_bt_scan();
