#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct AppConfig {
  char wifiSsid[33];
  char wifiPass[65];
  char smokerIp[32];
  char smokerPass[48];
  char deviceName[24];

  int16_t targetP1;         // 0 = disabled
  int16_t targetP2;         // 0 = disabled
  int16_t targetP3;         // 0 = disabled
  int16_t targetP4;         // 0 = disabled
  int16_t lowGrillAlarm;    // 0 = disabled (flameout / low pit temp alert once warmed up)
  int16_t highGrillAlarm;   // 0 = disabled

  uint8_t brightness;       // 15..255
  uint16_t pollIntervalMs;  // default 3000 ms
  uint16_t battSleepSec;    // 0 = never sleep on battery, else auto-sleep backlight after N sec
  bool flipScreen;          // false = USB-C on right (buttons on right), true = USB-C on left
  bool bgrColor;            // ST7789 color order toggle (true = BGR default on TTGO T-Display)
  bool alertsEnabled;
  bool allowControls;       // allow hold-to-confirm MCU commands from buttons/web
  bool autoDiscover;        // automatically scan LAN for Pit Boss if IP is blank or unreachable
};

class ConfigStore {
public:
  AppConfig cfg;

  void load() {
    prefs.begin("pb_disp", true);
    strlcpy(cfg.wifiSsid, prefs.getString("ssid", "").c_str(), sizeof(cfg.wifiSsid));
    strlcpy(cfg.wifiPass, prefs.getString("wpass", "").c_str(), sizeof(cfg.wifiPass));
    strlcpy(cfg.smokerIp, prefs.getString("smk_ip", "").c_str(), sizeof(cfg.smokerIp));
    strlcpy(cfg.smokerPass, prefs.getString("smk_pw", "").c_str(), sizeof(cfg.smokerPass));
    strlcpy(cfg.deviceName, prefs.getString("dev_name", "pitboss-display").c_str(), sizeof(cfg.deviceName));

    cfg.targetP1       = prefs.getShort("tgt_p1", 0);
    cfg.targetP2       = prefs.getShort("tgt_p2", 0);
    cfg.targetP3       = prefs.getShort("tgt_p3", 0);
    cfg.targetP4       = prefs.getShort("tgt_p4", 0);
    cfg.lowGrillAlarm  = prefs.getShort("low_grl", 160);
    cfg.highGrillAlarm = prefs.getShort("hi_grl", 525);

    cfg.brightness     = prefs.getUChar("bright", 230);
    cfg.pollIntervalMs = prefs.getUShort("poll_ms", 3000);
    cfg.battSleepSec   = prefs.getUShort("bsleep", 120);
    cfg.flipScreen     = prefs.getBool("flip", false);
    cfg.bgrColor       = prefs.getBool("bgr", true);
    cfg.alertsEnabled  = prefs.getBool("alerts", true);
    cfg.allowControls  = prefs.getBool("ctrls", true);
    cfg.autoDiscover   = prefs.getBool("autodisc", true);
    prefs.end();

    if (cfg.pollIntervalMs < 1500) cfg.pollIntervalMs = 1500;
    if (cfg.pollIntervalMs > 30000) cfg.pollIntervalMs = 30000;
    if (cfg.brightness < 15) cfg.brightness = 15;
  }

  void save() {
    prefs.begin("pb_disp", false);
    prefs.putString("ssid", cfg.wifiSsid);
    prefs.putString("wpass", cfg.wifiPass);
    prefs.putString("smk_ip", cfg.smokerIp);
    prefs.putString("smk_pw", cfg.smokerPass);
    prefs.putString("dev_name", cfg.deviceName);

    prefs.putShort("tgt_p1", cfg.targetP1);
    prefs.putShort("tgt_p2", cfg.targetP2);
    prefs.putShort("tgt_p3", cfg.targetP3);
    prefs.putShort("tgt_p4", cfg.targetP4);
    prefs.putShort("low_grl", cfg.lowGrillAlarm);
    prefs.putShort("hi_grl", cfg.highGrillAlarm);

    prefs.putUChar("bright", cfg.brightness);
    prefs.putUShort("poll_ms", cfg.pollIntervalMs);
    prefs.putUShort("bsleep", cfg.battSleepSec);
    prefs.putBool("flip", cfg.flipScreen);
    prefs.putBool("bgr", cfg.bgrColor);
    prefs.putBool("alerts", cfg.alertsEnabled);
    prefs.putBool("ctrls", cfg.allowControls);
    prefs.putBool("autodisc", cfg.autoDiscover);
    prefs.end();
  }

  bool hasWifiCredentials() const {
    return strlen(cfg.wifiSsid) > 0;
  }

private:
  Preferences prefs;
};
