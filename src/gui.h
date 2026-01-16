#pragma once
#include <Arduino.h>

void gui_setup();
void gui_loop();
void gui_update_weather(float temp, int code);
void gui_update_meta(String title);
void gui_set_station(String name);
void gui_set_ip(String ip);
void gui_update_volume(int vol);
void gui_toggle_mute();
void gui_set_mute(bool mute);
bool gui_is_muted();
void lockTouch();
void unlockTouch();
