#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "config_store.h"
#include "pitboss_proto.h"
#include "st7789_fb.h"
#include "cook_tracker.h"

// Hardware pins for TTGO T-Display V1.1 buttons & battery ADC
static const int PIN_BTN_TOP_RAW = 35; // Top button when USB-C is on right (input-only, external pull-up)
static const int PIN_BTN_BOT_RAW = 0;  // Bottom button when USB-C is on right
static const int PIN_ADC_EN      = 14; // Enables battery divider MOSFET
static const int PIN_BAT_ADC     = 34; // Battery voltage divider (2:1)

struct PowerAndButtons {
  float batteryVolts = 4.85f;
  bool isOnBattery = false;
  uint8_t batteryPct = 100;
  bool screenSleeping = false;
  uint32_t lastActivityMs = 0;

  // Button events per frame
  bool topShort = false;
  bool botShort = false;
  bool topHoldFired = false;
  bool botHoldFired = false;
  float topHoldPct = 0.0f;
  float botHoldPct = 0.0f;

  void begin() {
    pinMode(PIN_BTN_TOP_RAW, INPUT);
    pinMode(PIN_BTN_BOT_RAW, INPUT_PULLUP);
    pinMode(PIN_ADC_EN, OUTPUT);
    digitalWrite(PIN_ADC_EN, HIGH);
    analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
    lastActivityMs = millis();
    sampleBattery(true);
  }

  void update(const AppConfig& cfg, ST7789Canvas& tft, bool hasActiveAlarm, uint32_t topHoldMsReq = 900, uint32_t botHoldMsReq = 750) {
    topShort = botShort = topHoldFired = botHoldFired = false;
    uint32_t now = millis();

    if (now - lastBatSampleMs >= 2500) {
      sampleBattery(false);
      lastBatSampleMs = now;
    }

    // Swap logical top/bottom buttons when screen is flipped 180°
    bool rawTopDown = (digitalRead(cfg.flipScreen ? PIN_BTN_BOT_RAW : PIN_BTN_TOP_RAW) == LOW);
    bool rawBotDown = (digitalRead(cfg.flipScreen ? PIN_BTN_TOP_RAW : PIN_BTN_BOT_RAW) == LOW);

    if (hasActiveAlarm && screenSleeping) {
      wakeScreen(cfg, tft);
    }

    handleOneBtn(rawTopDown, now, topHoldMsReq, topState, topShort, topHoldFired, topHoldPct, cfg, tft);
    handleOneBtn(rawBotDown, now, botHoldMsReq, botState, botShort, botHoldFired, botHoldPct, cfg, tft);

    // Auto-sleep backlight when running on LiPo battery
    if (!screenSleeping && isOnBattery && !hasActiveAlarm && cfg.battSleepSec > 0) {
      if ((now - lastActivityMs) >= (uint32_t)cfg.battSleepSec * 1000UL) {
        screenSleeping = true;
        tft.setBacklight(0);
      }
    }
  }

  void wakeScreen(const AppConfig& cfg, ST7789Canvas& tft) {
    lastActivityMs = millis();
    if (screenSleeping) {
      screenSleeping = false;
      tft.setBacklight(cfg.brightness);
    }
  }

private:
  struct BtnTrack {
    bool pressed = false;
    bool holdConsumed = false;
    uint32_t pressStartMs = 0;
    uint32_t lastChangeMs = 0;
  };
  BtnTrack topState, botState;
  uint32_t lastBatSampleMs = 0;

  void handleOneBtn(bool isDown, uint32_t now, uint32_t holdMs, BtnTrack& st,
                    bool& outShort, bool& outHold, float& outPct,
                    const AppConfig& cfg, ST7789Canvas& tft) {
    if (isDown != st.pressed && (now - st.lastChangeMs) > 30) {
      st.lastChangeMs = now;
      st.pressed = isDown;
      if (isDown) {
        st.pressStartMs = now;
        st.holdConsumed = false;
        if (screenSleeping) {
          wakeScreen(cfg, tft);
          st.holdConsumed = true; // swallow wake tap
        } else {
          lastActivityMs = now;
        }
      } else {
        if (!st.holdConsumed && (now - st.pressStartMs) >= 35) {
          outShort = true;
        }
        outPct = 0.0f;
      }
    }

    if (st.pressed && !st.holdConsumed) {
      uint32_t held = now - st.pressStartMs;
      uint32_t denom = (holdMs > 320) ? (holdMs - 120) : 200;
      outPct = (held <= 120) ? 0.0f : min(1.0f, (float)(held - 120) / (float)denom);
      if (held >= holdMs) {
        st.holdConsumed = true;
        outHold = true;
        outPct = 0.0f;
        lastActivityMs = now;
      }
    } else {
      outPct = 0.0f;
    }
  }

  void sampleBattery(bool immediate) {
    uint32_t sumMv = 0;
    for (int i = 0; i < 6; ++i) {
      sumMv += analogReadMilliVolts(PIN_BAT_ADC);
    }
    float v = ((sumMv / 6.0f) * 2.0f) / 1000.0f;
    if (immediate) batteryVolts = v;
    else batteryVolts = batteryVolts * 0.75f + v * 0.25f;

    // On TTGO T-Display V1.1, USB power without load reads ~4.6V-4.95V; 1S LiPo reads 3.1V-4.25V
    isOnBattery = (batteryVolts >= 2.80f && batteryVolts < 4.33f);
    if (!isOnBattery) {
      batteryPct = 100;
    } else {
      float pct = (batteryVolts - 3.30f) / (4.18f - 3.30f) * 100.0f;
      if (pct < 0.0f) pct = 0.0f;
      if (pct > 100.0f) pct = 100.0f;
      batteryPct = (uint8_t)roundf(pct);
    }
  }
};

enum UiPage : uint8_t {
  PAGE_COOK  = 0,
  PAGE_WEB   = 1,
  PAGE_GRAPH = 2,
  PAGE_CTRL  = 3
};

enum CtrlItem : uint8_t {
  CTRL_NEXT_PAGE = 0,
  CTRL_P1_TARGET,
  CTRL_P2_TARGET,
  CTRL_LOW_PIT,
  CTRL_GRILL_LIGHT,
  CTRL_GRILL_SET,
  CTRL_GRILL_POWER,
  CTRL_FIND_GRILL,
  CTRL_BRIGHTNESS,
  CTRL_COUNT
};

class DisplayUI {
public:
  UiPage page = PAGE_COOK;
  uint8_t graphRangeIdx = 1; // 0 = 30m, 1 = 2h, 2 = 6h
  uint8_t ctrlCursor = 0;
  bool ctrlEditing = false;
  int16_t editVal = 0;

  // Callback state when user confirms a grill command or saves config
  bool pendingConfigSave = false;
  bool pendingMcuCmd = false;
  bool pendingLanScan = false;
  char pendingMcuCmdHex[20] = {0};
  char toastMsg[32] = {0};
  uint32_t toastUntilMs = 0;

  void showToast(const char* msg, uint32_t durMs = 2200) {
    strlcpy(toastMsg, msg, sizeof(toastMsg));
    toastUntilMs = millis() + durMs;
  }

  uint32_t requiredTopHoldMs() const {
    if (page == PAGE_CTRL && ctrlEditing && (ctrlCursor == CTRL_GRILL_SET)) return 1400; // safe confirm
    if (page == PAGE_CTRL && !ctrlEditing && ctrlCursor == CTRL_GRILL_POWER) return 1500;
    if (page == PAGE_CTRL && !ctrlEditing && ctrlCursor == CTRL_GRILL_LIGHT) return 1200;
    return 850;
  }

  void handleInput(PowerAndButtons& pb, AppConfig& cfg, const SmokerState& st,
                   CookTracker& tracker, ST7789Canvas& tft) {
    // 1. Any button press dismisses active flashing alarm first
    if (tracker.alarmActive) {
      if (pb.topShort || pb.botShort || pb.topHoldFired || pb.botHoldFired) {
        tracker.acknowledgeAlarm();
        showToast("ALARM DISMISSED", 1400);
      }
      return;
    }

    // 2. Page-specific button actions
    if (page == PAGE_COOK) {
      if (pb.topShort) {
        page = PAGE_WEB;
      } else if (pb.botShort) {
        // Quick dimmer cycle: High -> Med -> Night
        if (cfg.brightness > 160) cfg.brightness = 100;
        else if (cfg.brightness > 55) cfg.brightness = 28;
        else cfg.brightness = 235;
        tft.setBacklight(cfg.brightness);
        pendingConfigSave = true;
        char msg[24];
        snprintf(msg, sizeof(msg), "BRIGHTNESS %d%%", (cfg.brightness * 100) / 255);
        showToast(msg, 1200);
      } else if (pb.topHoldFired) {
        // Flip screen orientation shortcut if mounted upside down
        cfg.flipScreen = !cfg.flipScreen;
        tft.applyOrientation(cfg.flipScreen, cfg.bgrColor);
        pendingConfigSave = true;
        showToast("SCREEN FLIPPED", 1300);
      }
    } else if (page == PAGE_WEB) {
      if (pb.topShort) {
        page = PAGE_GRAPH;
      } else if (pb.botShort) {
        // Jump straight to on-device target/temp controls
        page = PAGE_CTRL;
        ctrlCursor = 1;
        ctrlEditing = false;
      }
    } else if (page == PAGE_GRAPH) {
      if (pb.topShort) {
        page = PAGE_CTRL;
        ctrlCursor = 0;
        ctrlEditing = false;
      } else if (pb.botShort) {
        graphRangeIdx = (graphRangeIdx + 1) % 3;
      }
    } else if (page == PAGE_CTRL) {
      handleCtrlPageInput(pb, cfg, st, tft);
    }
  }

  void render(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st,
              const CookTracker& tracker, const PowerAndButtons& pb, bool apSetupMode,
              bool scanningLan = false, uint8_t scanPct = 0) {
    tft.clear(Theme::BG);

    if (apSetupMode && WiFi.status() != WL_CONNECTED) {
      renderSetupPortalScreen(tft, cfg, pb);
      tft.flush();
      return;
    }

    renderHeader(tft, cfg, st, tracker, pb, scanningLan, scanPct);

    if (page == PAGE_COOK) {
      renderCookPage(tft, cfg, st, tracker);
    } else if (page == PAGE_WEB) {
      renderWebInfoPage(tft, cfg, st, scanningLan);
    } else if (page == PAGE_GRAPH) {
      renderGraphPage(tft, cfg, st, tracker);
    } else {
      renderCtrlPage(tft, cfg, st, pb, scanningLan);
    }

    // Hold progress bar overlay when holding a button
    float holdPct = max(pb.topHoldPct, pb.botHoldPct);
    if (holdPct > 0.02f) {
      tft.fillRect(0, TFT_H - 4, TFT_W, 4, Theme::CARD_ALT);
      tft.fillRect(0, TFT_H - 4, (int)(TFT_W * holdPct), 4, Theme::ORANGE);
    }

    // Toast notification pill
    if (toastUntilMs > millis() && toastMsg[0]) {
      int tw = tft.textWidth(toastMsg, 1) + 16;
      int tx = (TFT_W - tw) / 2;
      tft.fillRoundRect(tx, 108, tw, 18, 5, Theme::CARD_ALT);
      tft.drawRoundRect(tx, 108, tw, 18, 5, Theme::AMBER);
      tft.drawTextCenter(TFT_W / 2, 113, toastMsg, Theme::WHITE, 1);
    }

    // Full-screen flashing alert banner
    if (tracker.alarmActive) {
      renderAlarmOverlay(tft, tracker);
    }

    tft.flush();
  }

private:
  void handleCtrlPageInput(PowerAndButtons& pb, AppConfig& cfg, const SmokerState& st, ST7789Canvas& tft) {
    if (!ctrlEditing) {
      if (pb.topShort) {
        page = PAGE_COOK;
        return;
      }
      if (pb.botShort) {
        ctrlCursor = (ctrlCursor + 1) % CTRL_COUNT;
        return;
      }

      if (ctrlCursor == CTRL_NEXT_PAGE && pb.botHoldFired) {
        page = PAGE_COOK;
        return;
      }

      // Direct hold-to-toggle for Grill Light
      if (ctrlCursor == CTRL_GRILL_LIGHT && (pb.topHoldFired || pb.botHoldFired)) {
        if (!cfg.allowControls) { showToast("CONTROLS LOCKED"); return; }
        if (!st.isConnected) { showToast("SMOKER OFFLINE"); return; }
        strlcpy(pendingMcuCmdHex, PitBossCommands::makeLightCmd(!st.lightState), sizeof(pendingMcuCmdHex));
        pendingMcuCmd = true;
        showToast(!st.lightState ? "LIGHT ON SENT" : "LIGHT OFF SENT");
        return;
      }

      // Direct hold-to-toggle Power On / Power Off (requires TOP button 1.5s hold)
      if (ctrlCursor == CTRL_GRILL_POWER && pb.topHoldFired) {
        if (!cfg.allowControls) { showToast("CONTROLS LOCKED"); return; }
        if (!st.isConnected) { showToast("SMOKER OFFLINE"); return; }
        const char* cmd = st.moduleIsOn ? PitBossCommands::makePowerOffCmd() : PitBossCommands::makePowerOnCmd();
        strlcpy(pendingMcuCmdHex, cmd, sizeof(pendingMcuCmdHex));
        pendingMcuCmd = true;
        showToast(st.moduleIsOn ? "POWER OFF SENT" : "IGNITE / ON SENT");
        return;
      }

      // Direct hold-to-scan for Pit Boss LAN discovery
      if (ctrlCursor == CTRL_FIND_GRILL && (pb.topHoldFired || pb.botHoldFired)) {
        if (WiFi.status() != WL_CONNECTED) { showToast("CONNECT WIFI FIRST"); return; }
        pendingLanScan = true;
        showToast("SCANNING LAN...", 2500);
        return;
      }

      // Enter edit mode on hold
      if (pb.botHoldFired || pb.topHoldFired) {
        if (ctrlCursor == CTRL_GRILL_SET && (!cfg.allowControls || !st.isConnected)) {
          showToast(!cfg.allowControls ? "CONTROLS LOCKED" : "SMOKER OFFLINE");
          return;
        }
        ctrlEditing = true;
        switch (ctrlCursor) {
          case CTRL_P1_TARGET:  editVal = cfg.targetP1 > 0 ? cfg.targetP1 : 200; break;
          case CTRL_P2_TARGET:  editVal = cfg.targetP2 > 0 ? cfg.targetP2 : 165; break;
          case CTRL_LOW_PIT:    editVal = cfg.lowGrillAlarm > 0 ? cfg.lowGrillAlarm : 160; break;
          case CTRL_GRILL_SET:  editVal = st.grillSetTemp > 0 ? st.grillSetTemp : 225; break;
          case CTRL_BRIGHTNESS: editVal = cfg.brightness; break;
          default: ctrlEditing = false; break;
        }
      }
    } else {
      // Editing selected value: TOP = +, BOT = -
      int step = (ctrlCursor == CTRL_BRIGHTNESS) ? 25 : 5;
      if (pb.topShort) editVal += step;
      if (pb.botShort) editVal -= step;

      // Clamp ranges (0 = OFF for alert targets)
      if (ctrlCursor == CTRL_P1_TARGET || ctrlCursor == CTRL_P2_TARGET || ctrlCursor == CTRL_LOW_PIT) {
        if (editVal < 85 && editVal > 0) editVal = (pb.botShort) ? 0 : 90;
        if (editVal < 0) editVal = 350;
        if (editVal > 350) editVal = 0;
      } else if (ctrlCursor == CTRL_GRILL_SET) {
        int minT = st.isFahrenheit ? 180 : 82;
        int maxT = st.isFahrenheit ? 500 : 260;
        if (editVal < minT) editVal = minT;
        if (editVal > maxT) editVal = maxT;
      } else if (ctrlCursor == CTRL_BRIGHTNESS) {
        if (editVal < 20) editVal = 20;
        if (editVal > 255) editVal = 255;
        tft.setBacklight((uint8_t)editVal);
      }

      // Hold TOP to commit, Hold BOT to cancel (or save local settings on either hold)
      if (ctrlCursor == CTRL_GRILL_SET) {
        if (pb.topHoldFired) {
          PitBossCommands::makeSetGrillTemp(editVal, pendingMcuCmdHex);
          pendingMcuCmd = true;
          ctrlEditing = false;
          showToast("SET TEMP SENT!");
        } else if (pb.botHoldFired) {
          ctrlEditing = false;
          showToast("CANCELLED", 1200);
        }
      } else if (pb.topHoldFired || pb.botHoldFired) {
        if (ctrlCursor == CTRL_P1_TARGET) cfg.targetP1 = editVal;
        else if (ctrlCursor == CTRL_P2_TARGET) cfg.targetP2 = editVal;
        else if (ctrlCursor == CTRL_LOW_PIT) cfg.lowGrillAlarm = editVal;
        else if (ctrlCursor == CTRL_BRIGHTNESS) cfg.brightness = (uint8_t)editVal;
        pendingConfigSave = true;
        ctrlEditing = false;
        showToast("SAVED", 1200);
      }
    }
  }

  void renderHeader(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st,
                    const CookTracker& tracker, const PowerAndButtons& pb,
                    bool scanningLan, uint8_t scanPct) {
    // Status dot + title
    uint16_t dotCol = !st.isConnected ? (scanningLan ? Theme::CYAN : Theme::RED)
                                      : (st.moduleIsOn ? Theme::GREEN : Theme::AMBER);
    tft.fillCircle(7, 8, 3, dotCol);

    char scanBuf[16];
    const char* statusLbl = "OFFLINE";
    if (st.authError) statusLbl = "AUTH ERR";
    else if (st.isConnected) statusLbl = st.moduleIsOn ? "PIT BOSS" : "STANDBY";
    else if (scanningLan) {
      snprintf(scanBuf, sizeof(scanBuf), "SCAN %u%%", (unsigned)scanPct);
      statusLbl = scanBuf;
    }
    tft.drawText(14, 5, statusLbl, scanningLan && !st.isConnected ? Theme::CYAN : Theme::WHITE, 1);

    // Elapsed Cook Timer pill (or Pit Boss recipe timer)
    uint32_t cookSec = (st.isConnected && st.recipeTimeSec > 0) ? st.recipeTimeSec : tracker.elapsedCookSeconds();
    if (cookSec > 0) {
      char tBuf[14];
      uint32_t hrs = cookSec / 3600UL;
      uint32_t mins = (cookSec % 3600UL) / 60UL;
      snprintf(tBuf, sizeof(tBuf), "%02uh%02um", (unsigned)hrs, (unsigned)mins);
      tft.fillRoundRect(70, 2, 42, 13, 3, Theme::CARD);
      tft.drawText(74, 5, tBuf, Theme::AMBER, 1);
    }

    // Page dots (4 pages)
    for (int i = 0; i < 4; ++i) {
      tft.fillCircle(120 + i * 8, 8, (page == i) ? 3 : 1, (page == i) ? Theme::ORANGE : Theme::DIM);
    }

    // Wi-Fi RSSI bars
    int rssiX = 166;
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    int bars = 0;
    if (wifiOk) {
      int rssi = WiFi.RSSI();
      bars = (rssi > -60) ? 4 : (rssi > -70) ? 3 : (rssi > -80) ? 2 : 1;
    }
    for (int b = 0; b < 4; ++b) {
      int bh = 3 + b * 2;
      tft.fillRect(rssiX + b * 4, 13 - bh, 3, bh, (b < bars) ? Theme::WHITE : Theme::DIM);
    }

    // Battery or USB badge
    if (pb.isOnBattery) {
      int bx = 190;
      uint16_t bCol = (pb.batteryPct > 35) ? Theme::GREEN : (pb.batteryPct > 15 ? Theme::AMBER : Theme::RED);
      tft.drawRect(bx, 4, 20, 9, Theme::MUTED);
      tft.fillRect(bx + 20, 6, 2, 5, Theme::MUTED);
      int fillW = (pb.batteryPct * 16) / 100;
      if (fillW > 0) tft.fillRect(bx + 2, 6, fillW, 5, bCol);
      char pctStr[8];
      snprintf(pctStr, sizeof(pctStr), "%d%%", pb.batteryPct);
      tft.drawTextRight(237, 5, pctStr, Theme::MUTED, 1);
    } else {
      tft.fillRoundRect(208, 2, 28, 13, 3, Theme::CARD);
      tft.drawText(213, 5, "USB", Theme::MUTED, 1);
    }

    tft.drawHLine(0, 17, TFT_W, Theme::CARD_ALT);
  }

  void renderCookPage(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st,
                      const CookTracker& tracker) {
    char unit = st.isFahrenheit ? 'F' : 'C';

    // Left Card: PIT / GRILL (118 x 112)
    int gx = 3, gy = 21, gw = 116, gh = 111;
    tft.fillRoundRect(gx, gy, gw, gh, 7, Theme::CARD);
    tft.drawRoundRect(gx, gy, gw, gh, 7, st.isConnected && st.moduleIsOn ? Theme::ORANGE : Theme::BORDER);

    tft.drawText(gx + 7, gy + 6, "GRILL", Theme::MUTED, 1);
    char setStr[16];
    if (st.isConnected && st.grillSetTemp > 0) {
      snprintf(setStr, sizeof(setStr), "SET %d\x7F", st.grillSetTemp);
    } else {
      strlcpy(setStr, "SET ---", sizeof(setStr));
    }
    tft.drawTextRight(gx + gw - 6, gy + 6, setStr, Theme::AMBER, 1);

    // Big geometric Grill temperature digits
    char grlStr[10];
    if (st.isConnected && st.grillTemp > 0) {
      snprintf(grlStr, sizeof(grlStr), "%d", st.grillTemp);
      uint16_t gCol = Theme::WHITE;
      if (st.grillSetTemp > 0 && abs(st.grillTemp - st.grillSetTemp) <= 10) gCol = Theme::ORANGE;
      int numDigits = strlen(grlStr);
      int dw = 23, dh = 42, dt = 5, sp = 5;
      int totalW = numDigits * (dw + sp) - sp + 12;
      int startX = gx + (gw - totalW) / 2;
      tft.drawSegNumber(startX, gy + 22, dw, dh, dt, sp, grlStr, gCol, unit);
    } else {
      tft.drawSegNumber(gx + 20, gy + 22, 21, 40, 5, 6, "---", Theme::DIM, 0);
    }

    // Heat progress bar toward Set Temp
    int barX = gx + 7, barY = gy + 72, barW = gw - 14;
    tft.fillRoundRect(barX, barY, barW, 5, 2, Theme::BG);
    if (st.isConnected && st.grillTemp > 0 && st.grillSetTemp > 0) {
      float ratio = min(1.0f, max(0.0f, (float)st.grillTemp / (float)st.grillSetTemp));
      int fw = (int)(barW * ratio);
      if (fw > 0) tft.fillRoundRect(barX, barY, fw, 5, 2, Theme::ORANGE);
    }

    // 4 Relay Pill Badges: FAN | AUG | IGN | LGT
    const char* rNames[4] = {"FAN", "AUG", "IGN", "LGT"};
    bool rActive[4] = {st.fanState, st.motorState, st.hotState, st.lightState};
    uint16_t rCols[4] = {Theme::CYAN, Theme::ORANGE, Theme::RED, Theme::AMBER};
    for (int i = 0; i < 4; ++i) {
      int rx = gx + 5 + i * 27;
      int ry = gy + 85;
      bool on = st.isConnected && rActive[i];
      tft.fillRoundRect(rx, ry, 25, 19, 4, on ? Theme::CARD_ALT : Theme::BG);
      if (on) tft.drawRoundRect(rx, ry, 25, 19, 4, rCols[i]);
      tft.drawText(rx + 4, ry + 6, rNames[i], on ? rCols[i] : Theme::DIM, 1);
    }

    // Right Column: Meat Probes
    // If P3 or P4 are plugged in, render compact 4-probe stack; otherwise big Probe 1 & Probe 2 cards
    bool hasP3P4 = st.isConnected && (st.p3Temp > 0 || st.p4Temp > 0);
    if (!hasP3P4) {
      renderProbeCard(tft, 123, 21, 114, 53, "PROBE 1", st.isConnected ? st.p1Temp : -1,
                      cfg.targetP1 > 0 ? cfg.targetP1 : st.p1Target, unit, Theme::CYAN,
                      tracker.isInStall, tracker.hasP1Slope ? tracker.p1SlopePerHr : 9999);
      renderProbeCard(tft, 123, 79, 114, 53, "PROBE 2", st.isConnected ? st.p2Temp : -1,
                      cfg.targetP2, unit, Theme::GREEN, false, 9999);
    } else {
      int16_t temps[4] = {st.p1Temp, st.p2Temp, st.p3Temp, st.p4Temp};
      int16_t tgts[4]  = {cfg.targetP1, cfg.targetP2, cfg.targetP3, cfg.targetP4};
      uint16_t cols[4] = {Theme::CYAN, Theme::GREEN, Theme::AMBER, Theme::ORANGE};
      for (int i = 0; i < 4; ++i) {
        int py = 21 + i * 28;
        tft.fillRoundRect(123, py, 114, 26, 5, Theme::CARD);
        char lbl[6];
        snprintf(lbl, sizeof(lbl), "P%d", i + 1);
        tft.drawText(129, py + 9, lbl, cols[i], 1);
        char val[14];
        if (temps[i] > 0) snprintf(val, sizeof(val), "%d\x7F%c", temps[i], unit);
        else strlcpy(val, "---", sizeof(val));
        tft.drawText(149, py + 5, val, temps[i] > 0 ? Theme::WHITE : Theme::DIM, 2);
        if (tgts[i] > 0) {
          char tStr[10];
          snprintf(tStr, sizeof(tStr), "/%d", tgts[i]);
          tft.drawTextRight(233, py + 9, tStr, Theme::MUTED, 1);
        }
      }
    }
  }

  void renderProbeCard(ST7789Canvas& tft, int x, int y, int w, int h,
                       const char* label, int16_t temp, int16_t target, char unit,
                       uint16_t accent, bool stall, int16_t slopePerHr) {
    bool reached = (temp > 0 && target > 0 && temp >= target);
    tft.fillRoundRect(x, y, w, h, 7, reached ? Theme::DARK_GRN : Theme::CARD);
    tft.drawRoundRect(x, y, w, h, 7, reached ? Theme::GREEN : Theme::BORDER);

    tft.drawText(x + 7, y + 5, label, accent, 1);

    // Right badge: STALL, Target, or slope
    if (stall) {
      tft.fillRoundRect(x + w - 40, y + 3, 35, 11, 3, rgb565(70, 45, 0));
      tft.drawText(x + w - 37, y + 5, "STALL", Theme::AMBER, 1);
    } else if (target > 0) {
      char tStr[14];
      snprintf(tStr, sizeof(tStr), "TGT %d\x7F", target);
      tft.drawTextRight(x + w - 6, y + 5, tStr, reached ? Theme::GREEN : Theme::MUTED, 1);
    } else if (slopePerHr != 9999 && temp > 0) {
      char sStr[12];
      snprintf(sStr, sizeof(sStr), "%+d/h", slopePerHr);
      tft.drawTextRight(x + w - 6, y + 5, sStr, Theme::MUTED, 1);
    }

    // Probe temperature digits
    if (temp > 0) {
      char pStr[10];
      snprintf(pStr, sizeof(pStr), "%d", temp);
      tft.drawSegNumber(x + 8, y + 17, 15, 25, 3, 4, pStr, Theme::WHITE, unit);
    } else {
      tft.drawText(x + 8, y + 23, "UNPLUGGED", Theme::DIM, 1);
    }

    // Progress bar at bottom of probe card
    int bx = x + 7, by = y + h - 7, bw = w - 14;
    tft.fillRoundRect(bx, by, bw, 3, 1, Theme::BG);
    if (temp > 0 && target > 0) {
      float startT = (unit == 'F') ? 40.0f : 4.0f;
      float pct = (target > startT) ? ((temp - startT) / (target - startT)) : 1.0f;
      pct = min(1.0f, max(0.04f, pct));
      tft.fillRoundRect(bx, by, (int)(bw * pct), 3, 1, reached ? Theme::GREEN : accent);
    }
  }

  void renderWebInfoPage(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st, bool scanningLan) {
    char unit = st.isFahrenheit ? 'F' : 'C';
    bool wifiOk = (WiFi.status() == WL_CONNECTED);

    // Top Card: Big Web IP Address to open on Phone / PC
    tft.fillRoundRect(4, 21, 232, 58, 7, Theme::CARD);
    tft.drawRoundRect(4, 21, 232, 58, 7, wifiOk ? Theme::CYAN : Theme::AMBER);

    tft.drawTextCenter(TFT_W / 2, 26, "OPEN BROWSER FOR TEMPS & ALERTS", Theme::MUTED, 1);

    if (wifiOk) {
      String ip = WiFi.localIP().toString();
      tft.drawTextCenter(TFT_W / 2, 39, ip.c_str(), Theme::WHITE, 2);

      char subLine[40];
      const char* gIp = cfg.smokerIp[0] ? cfg.smokerIp : (scanningLan ? "SCANNING..." : "AUTO-SCAN");
      snprintf(subLine, sizeof(subLine), "GRILL: %s", gIp);
      tft.drawTextCenter(TFT_W / 2, 63, subLine, st.isConnected ? Theme::GREEN : Theme::CYAN, 1);
    } else {
      tft.drawTextCenter(TFT_W / 2, 39, "192.168.4.1", Theme::AMBER, 2);
      tft.drawTextCenter(TFT_W / 2, 63, "CONNECT WIFI TO SETUP AP FIRST", Theme::MUTED, 1);
    }

    // Bottom 2x2 Grid: Current Set Temp & Active Alert Thresholds
    auto drawMiniStat = [&](int x, int y, const char* lbl, int16_t val, uint16_t col, bool isSet) {
      tft.fillRoundRect(x, y, 114, 22, 5, Theme::CARD);
      tft.drawRoundRect(x, y, 114, 22, 5, Theme::BORDER);
      tft.drawText(x + 6, y + 7, lbl, Theme::MUTED, 1);
      char vStr[14];
      if (val > 0) snprintf(vStr, sizeof(vStr), "%d\x7F%c", val, unit);
      else strlcpy(vStr, isSet ? "---" : "OFF", sizeof(vStr));
      tft.drawTextRight(x + 108, y + 7, vStr, (val > 0) ? col : Theme::DIM, 1);
    };

    drawMiniStat(4,   83,  "PIT SET", st.isConnected ? st.grillSetTemp : -1, Theme::ORANGE, true);
    drawMiniStat(122, 83,  "LOW PIT", cfg.lowGrillAlarm, Theme::RED, false);
    drawMiniStat(4,   108, "P1 ALRT", cfg.targetP1, Theme::CYAN, false);
    drawMiniStat(122, 108, "P2 ALRT", cfg.targetP2, Theme::GREEN, false);
  }

  void renderGraphPage(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st,
                       const CookTracker& tracker) {
    uint32_t stepSec = 10;
    const HistoryRing& ringRef = tracker.activeRingForSpan(graphRangeIdx, &stepSec);
    const HistoryRing* ring = &ringRef;
    const char* spanLbl = (graphRangeIdx == 0) ? "SPAN 30M"
                        : (graphRangeIdx == 1) ? "SPAN 2H"
                                               : "SPAN 6H";

    // Legend & span bar
    tft.drawText(5, 21, spanLbl, Theme::AMBER, 1);
    tft.fillRect(64, 23, 6, 3, Theme::ORANGE); tft.drawText(72, 21, "PIT", Theme::ORANGE, 1);
    tft.fillRect(96, 23, 6, 3, Theme::CYAN);   tft.drawText(104, 21, "P1", Theme::CYAN, 1);
    tft.fillRect(122, 23, 6, 3, Theme::GREEN); tft.drawText(130, 21, "P2", Theme::GREEN, 1);

    if (tracker.isInStall) {
      tft.drawTextRight(236, 21, "STALL!", Theme::AMBER, 1);
    } else if (tracker.hasP1Slope) {
      char slp[16];
      snprintf(slp, sizeof(slp), "P1 %+d\x7F/H", tracker.p1SlopePerHr);
      tft.drawTextRight(236, 21, slp, Theme::MUTED, 1);
    } else {
      tft.drawTextRight(236, 21, "[BOT:SPAN]", Theme::DIM, 1);
    }

    int gx = 28, gy = 33, gw = 207, gh = 96;
    tft.fillRoundRect(gx, gy, gw, gh, 4, Theme::CARD);
    tft.drawRoundRect(gx, gy, gw, gh, 4, Theme::BORDER);

    bool hasLive = st.isConnected && (st.grillTemp > 0 || st.p1Temp > 0 || st.p2Temp > 0);
    if (ring->count == 0 && !hasLive) {
      tft.drawTextCenter(gx + gw / 2, gy + 36, st.isConnected ? "WAITING FOR TEMPS..." : "SMOKER OFFLINE", Theme::MUTED, 1);
      tft.drawTextCenter(gx + gw / 2, gy + 52, "GRAPH STARTS WHEN CONNECTED", Theme::DIM, 1);
      return;
    }

    // Build effective sample count (ring history + live reading if only 0-1 samples exist)
    int n = ring->count;
    auto getPt = [&](int idx) -> TempSample {
      if (idx < ring->count) return ring->getOldestToNewest(idx);
      return TempSample{st.grillTemp, st.p1Temp, st.p2Temp};
    };
    int totalPts = n + (hasLive ? 1 : 0);

    // Auto-scale Y range
    int16_t minV = 999, maxV = 0;
    for (int i = 0; i < totalPts; ++i) {
      TempSample s = getPt(i);
      if (s.grill > 0) { minV = min(minV, s.grill); maxV = max(maxV, s.grill); }
      if (s.p1 > 0)    { minV = min(minV, s.p1);    maxV = max(maxV, s.p1); }
      if (s.p2 > 0)    { minV = min(minV, s.p2);    maxV = max(maxV, s.p2); }
    }
    if (cfg.targetP1 > 0) maxV = max(maxV, cfg.targetP1);
    if (minV > maxV) { minV = 70; maxV = 275; }
    minV = max<int16_t>(0, (minV / 25) * 25 - 10);
    maxV = ((maxV + 24) / 25) * 25 + 15;
    if (maxV - minV < 50) maxV = minV + 50;

    // Horizontal grid lines + Y labels
    for (int g = 0; g <= 2; ++g) {
      int val = minV + ((maxV - minV) * (2 - g)) / 2;
      int ly = gy + 5 + (g * (gh - 10)) / 2;
      for (int dx = gx + 3; dx < gx + gw - 3; dx += 5) tft.drawPixel(dx, ly, Theme::BORDER);
      char yStr[8];
      snprintf(yStr, sizeof(yStr), "%d", val);
      tft.drawTextRight(gx - 3, ly - 3, yStr, Theme::MUTED, 1);
    }

    auto mapY = [&](int16_t v) -> int {
      float norm = (float)(v - minV) / (float)(maxV - minV);
      norm = min(1.0f, max(0.0f, norm));
      return gy + gh - 5 - (int)(norm * (gh - 10));
    };

    // P1 Target dashed line
    if (cfg.targetP1 >= minV && cfg.targetP1 <= maxV) {
      int ty = mapY(cfg.targetP1);
      for (int dx = gx + 4; dx < gx + gw - 4; dx += 4) {
        tft.drawPixel(dx, ty, Theme::CYAN);
      }
    }

    // Plot Grill, P1, P2 curves stretched cleanly across available history
    if (totalPts == 1) {
      TempSample s = getPt(0);
      if (s.grill > 0) tft.drawThickLine(gx + 4, mapY(s.grill), gx + gw - 5, mapY(s.grill), Theme::ORANGE);
      if (s.p2 > 0)    tft.drawThickLine(gx + 4, mapY(s.p2),    gx + gw - 5, mapY(s.p2),    Theme::GREEN);
      if (s.p1 > 0)    tft.drawThickLine(gx + 4, mapY(s.p1),    gx + gw - 5, mapY(s.p1),    Theme::CYAN);
    } else {
      int denom = max(1, totalPts - 1);
      for (int i = 1; i < totalPts; ++i) {
        TempSample a = getPt(i - 1);
        TempSample b = getPt(i);
        int x0 = gx + 4 + ((i - 1) * (gw - 8)) / denom;
        int x1 = gx + 4 + (i * (gw - 8)) / denom;

        if (a.grill > 0 && b.grill > 0) tft.drawThickLine(x0, mapY(a.grill), x1, mapY(b.grill), Theme::ORANGE);
        if (a.p2 > 0 && b.p2 > 0)       tft.drawThickLine(x0, mapY(a.p2),    x1, mapY(b.p2),    Theme::GREEN);
        if (a.p1 > 0 && b.p1 > 0)       tft.drawThickLine(x0, mapY(a.p1),    x1, mapY(b.p1),    Theme::CYAN);
      }
    }
  }

  void renderCtrlPage(ST7789Canvas& tft, const AppConfig& cfg, const SmokerState& st,
                      const PowerAndButtons& pb, bool scanningLan) {
    char unit = st.isFahrenheit ? 'F' : 'C';

    // Show local IP / Web URL banner at top of Controls page
    char urlLine[40];
    if (WiFi.status() == WL_CONNECTED) {
      snprintf(urlLine, sizeof(urlLine), "WEB: http://%s", WiFi.localIP().toString().c_str());
    } else {
      snprintf(urlLine, sizeof(urlLine), "GRILL IP: %s", cfg.smokerIp[0] ? cfg.smokerIp : "AUTO");
    }
    tft.drawText(5, 21, urlLine, Theme::CYAN, 1);

    // Show 4 visible rows around ctrlCursor
    int startIdx = 0;
    if (ctrlCursor >= 4) startIdx = ctrlCursor - 3;

    for (int row = 0; row < 4 && (startIdx + row) < CTRL_COUNT; ++row) {
      int idx = startIdx + row;
      bool sel = (idx == ctrlCursor);
      int ry = 33 + row * 22;

      uint16_t bg = sel ? (ctrlEditing ? rgb565(65, 32, 12) : Theme::CARD_ALT) : Theme::CARD;
      tft.fillRoundRect(4, ry, TFT_W - 8, 20, 4, bg);
      if (sel) tft.drawRoundRect(4, ry, TFT_W - 8, 20, 4, ctrlEditing ? Theme::AMBER : Theme::ORANGE);

      const char* name = "";
      char val[22] = {0};

      switch (idx) {
        case CTRL_NEXT_PAGE:
          name = "BACK TO LIVE COOK";
          strlcpy(val, "[TOP TAP]", sizeof(val));
          break;
        case CTRL_P1_TARGET:
          name = "PROBE 1 ALERT";
          {
            int16_t v = (sel && ctrlEditing) ? editVal : cfg.targetP1;
            if (v > 0) snprintf(val, sizeof(val), "%d\x7F%c", v, unit);
            else strlcpy(val, "OFF", sizeof(val));
          }
          break;
        case CTRL_P2_TARGET:
          name = "PROBE 2 ALERT";
          {
            int16_t v = (sel && ctrlEditing) ? editVal : cfg.targetP2;
            if (v > 0) snprintf(val, sizeof(val), "%d\x7F%c", v, unit);
            else strlcpy(val, "OFF", sizeof(val));
          }
          break;
        case CTRL_LOW_PIT:
          name = "LOW PIT ALARM";
          {
            int16_t v = (sel && ctrlEditing) ? editVal : cfg.lowGrillAlarm;
            if (v > 0) snprintf(val, sizeof(val), "%d\x7F%c", v, unit);
            else strlcpy(val, "OFF", sizeof(val));
          }
          break;
        case CTRL_GRILL_LIGHT:
          name = "GRILL LIGHT";
          strlcpy(val, !st.isConnected ? "OFFLINE" : (st.lightState ? "ON [HOLD]" : "OFF [HOLD]"), sizeof(val));
          break;
        case CTRL_GRILL_SET:
          name = "GRILL SET TEMP";
          if (sel && ctrlEditing) snprintf(val, sizeof(val), "-> %d\x7F%c", editVal, unit);
          else if (st.isConnected && st.grillSetTemp > 0) snprintf(val, sizeof(val), "%d\x7F%c [HOLD]", st.grillSetTemp, unit);
          else strlcpy(val, "OFFLINE", sizeof(val));
          break;
        case CTRL_GRILL_POWER:
          name = st.moduleIsOn ? "SHUTDOWN GRILL" : "IGNITE (OPEN LID!)";
          strlcpy(val, !st.isConnected ? "OFFLINE" : "[HOLD TOP]", sizeof(val));
          break;
        case CTRL_FIND_GRILL:
          name = "FIND PIT BOSS IP";
          if (scanningLan) strlcpy(val, "SCANNING...", sizeof(val));
          else if (cfg.smokerIp[0]) snprintf(val, sizeof(val), "%s", cfg.smokerIp);
          else strlcpy(val, "AUTO [HOLD]", sizeof(val));
          break;
        case CTRL_BRIGHTNESS:
          name = "BRIGHTNESS";
          {
            int v = (sel && ctrlEditing) ? editVal : cfg.brightness;
            snprintf(val, sizeof(val), "%d%%", (v * 100) / 255);
          }
          break;
      }

      tft.drawText(11, ry + 6, name, sel ? Theme::WHITE : Theme::MUTED, 1);
      tft.drawTextRight(TFT_W - 11, ry + 6, val, sel ? Theme::AMBER : Theme::WHITE, 1);
    }

    // Footer hint
    const char* hint = !ctrlEditing
      ? "BOT:NEXT ITEM  HOLD:EDIT/TOGGLE"
      : (ctrlCursor == CTRL_GRILL_SET ? "TOP:+ BOT:-  HOLD TOP:SEND!" : "TOP:+ BOT:-  HOLD:SAVE");
    tft.drawTextCenter(TFT_W / 2, 123, hint, ctrlEditing ? Theme::AMBER : Theme::MUTED, 1);
  }

  void renderSetupPortalScreen(ST7789Canvas& tft, const AppConfig& cfg, const PowerAndButtons& pb) {
    tft.fillRoundRect(4, 4, TFT_W - 8, TFT_H - 8, 8, Theme::CARD);
    tft.drawRoundRect(4, 4, TFT_W - 8, TFT_H - 8, 8, Theme::ORANGE);

    tft.drawTextCenter(TFT_W / 2, 13, "PIT BOSS DISPLAY SETUP", Theme::ORANGE, 1);
    tft.drawHLine(16, 25, TFT_W - 32, Theme::BORDER);

    tft.drawText(14, 34, "1. CONNECT PHONE/PC WIFI TO:", Theme::MUTED, 1);
    char apName[34];
    snprintf(apName, sizeof(apName), "PitBoss-Setup-%04X", (unsigned)((ESP.getEfuseMac() >> 24) & 0xFFFF));
    tft.drawText(14, 47, apName, Theme::WHITE, 2);

    tft.drawText(14, 72, "2. OPEN BROWSER TO:", Theme::MUTED, 1);
    tft.drawText(14, 85, "http://192.168.4.1", Theme::CYAN, 2);

    char sub[44];
    snprintf(sub, sizeof(sub), "GRILL IP: %s", cfg.smokerIp[0] ? cfg.smokerIp : "AUTO-DISCOVER ON LAN");
    tft.drawText(14, 112, sub, Theme::AMBER, 1);
  }

  void renderAlarmOverlay(ST7789Canvas& tft, const CookTracker& tracker) {
    bool flashPhase = ((millis() / 380) % 2) == 0;
    uint16_t mainCol = tracker.alarmIsCritical ? Theme::RED : Theme::GREEN;
    uint16_t darkCol = tracker.alarmIsCritical ? Theme::DARK_RED : Theme::DARK_GRN;
    uint16_t bgCol   = flashPhase ? mainCol : darkCol;
    uint16_t fgCol   = Theme::WHITE;

    tft.fillRoundRect(6, 14, TFT_W - 12, TFT_H - 22, 10, bgCol);
    tft.drawRoundRect(6, 14, TFT_W - 12, TFT_H - 22, 10, Theme::WHITE);
    tft.drawRoundRect(7, 15, TFT_W - 14, TFT_H - 24, 9, Theme::WHITE);

    tft.drawTextCenter(TFT_W / 2, 30, tracker.alarmTitle, fgCol, 2);
    tft.drawTextCenter(TFT_W / 2, 66, tracker.alarmDetail, fgCol, 1);
    tft.drawTextCenter(TFT_W / 2, 96, "PRESS ANY BUTTON TO DISMISS", flashPhase ? Theme::BG : Theme::AMBER, 1);
  }
};
