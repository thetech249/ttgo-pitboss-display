/*
 * TTGO T-Display (Original ESP32 16MB) — Pit Boss Remote Monitor & Controller
 *
 * Features:
 * - Automatic Pit Boss LAN Discovery: sweeps mDNS + local /24 subnet in ~5s on Core 0, fingerprints
 *   the Pit Boss Mongoose JSON-RPC endpoint (Sys.GetInfo + PB.GetState), and saves the discovered IP to NVS.
 * - Direct local LAN Pit Boss Mongoose JSON-RPC client (Sys.GetInfo + TimedKey XOR + PB.GetState / PB.SendMCUCommand)
 *   running on a non-blocking FreeRTOS background task (Core 0) so UI and buttons stay instant even when grill is off.
 * - Full-frame tear-free 240x135 RGB565 ST7789 IPS UI:
 *     Page 1: Live Cook Dashboard (Grill Temp, Set Temp, Elapsed Cook Timer, Relays, Probes 1-4, Stall badge)
 *     Page 2: Web IP & Active Alerts (2x bold browser URL + active Pit Set & Alert threshold summary)
 *     Page 3: Multi-hour temperature trend & stall graph (30m / 2h / 6h)
 *     Page 4: Safe hold-to-confirm quick controls, alert targets & manual LAN scan trigger
 * - First-boot Wi-Fi Captive Portal ("PitBoss-Setup-XXXX" -> http://192.168.4.1), live dark-mode web dashboard,
 *   and wireless browser OTA firmware updates utilizing the 16MB flash dual-OTA layout.
 * - Automatic GPIO34 LiPo battery / USB detection with configurable battery backlight auto-sleep.
 */

#include <Arduino.h>
#include <WiFi.h>
#include "config_store.h"
#include "pitboss_proto.h"
#include "st7789_fb.h"
#include "cook_tracker.h"
#include "ui_views.h"
#include "web_portal.h"

static ConfigStore      g_config;
static ST7789Canvas     g_tft;
static CookTracker      g_tracker;
static PowerAndButtons  g_powerBtns;
static DisplayUI        g_ui;
static WebPortalManager g_web;
static PitBossRpcClient g_rpc;

// Shared state between UI loop (Core 1) and non-blocking RPC worker task (Core 0)
static SemaphoreHandle_t g_mutex = nullptr;
static SmokerState       g_displayState;
static SmokerState       g_workerPolledState;
static volatile bool     g_workerHasNewPoll = false;

static char              g_queuedMcuCmd[20] = {0};
static volatile bool     g_hasQueuedMcuCmd = false;

static char              g_workerIp[32] = {0};
static char              g_workerPass[48] = {0};
static volatile uint16_t g_workerPollMs = 3000;
static volatile bool     g_workerAutoDisc = true;

// LAN Auto-Discovery handoff flags
static volatile bool     g_requestLanScan = false;
static volatile bool     g_isScanningLan = false;
static volatile uint8_t  g_scanProgressPct = 0;
static volatile bool     g_workerFoundNewIp = false;
static volatile bool     g_manualScanFinishedEmpty = false;
static char              g_discoveredIp[32] = {0};

static uint32_t          g_wifiAttemptStartMs = 0;
static uint32_t          g_lastWifiRetryMs = 0;
static bool              g_wifiConnecting = false;

static void syncWorkerCredentials() {
  if (!g_mutex) return;
  xSemaphoreTake(g_mutex, portMAX_DELAY);
  strlcpy(g_workerIp, g_config.cfg.smokerIp, sizeof(g_workerIp));
  strlcpy(g_workerPass, g_config.cfg.smokerPass, sizeof(g_workerPass));
  g_workerPollMs = g_config.cfg.pollIntervalMs;
  g_workerAutoDisc = g_config.cfg.autoDiscover;
  xSemaphoreGive(g_mutex);
}

static void queueGrillCommand(const char* cmdHex) {
  if (!cmdHex || !cmdHex[0]) return;
  xSemaphoreTake(g_mutex, portMAX_DELAY);
  strlcpy(g_queuedMcuCmd, cmdHex, sizeof(g_queuedMcuCmd));
  g_hasQueuedMcuCmd = true;
  xSemaphoreGive(g_mutex);
}

static void rpcWorkerTask(void* param) {
  uint32_t nextPollAt = 0;
  uint32_t lastAutoScanMs = 0;
  uint8_t  consecutiveMisses = 0;

  for (;;) {
    bool wifiUp = (WiFi.status() == WL_CONNECTED);

    char cmdToSend[20] = {0};
    char ip[32] = {0};
    char pw[48] = {0};
    uint16_t pollIv = 3000;
    bool autoDisc = true;
    bool manualScan = false;

    xSemaphoreTake(g_mutex, portMAX_DELAY);
    if (g_hasQueuedMcuCmd) {
      strlcpy(cmdToSend, g_queuedMcuCmd, sizeof(cmdToSend));
      g_hasQueuedMcuCmd = false;
    }
    if (g_requestLanScan) {
      manualScan = true;
      g_requestLanScan = false;
    }
    strlcpy(ip, g_workerIp, sizeof(ip));
    strlcpy(pw, g_workerPass, sizeof(pw));
    pollIv = g_workerPollMs;
    autoDisc = g_workerAutoDisc;
    xSemaphoreGive(g_mutex);

    if (wifiUp && cmdToSend[0] != '\0' && ip[0] != '\0') {
      g_rpc.sendMcuCommand(ip, pw, cmdToSend);
      nextPollAt = 0;
    }

    uint32_t now = millis();

    // Decide whether to run LAN Auto-Discovery right now:
    // 1. User manually clicked "Find Grill" / held "FIND PIT BOSS IP"
    // 2. No Smoker IP saved yet (first boot after joining Wi-Fi)
    // 3. Saved Smoker IP missed >= 2 polls AND autoDiscover is enabled (throttled to once every 45s)
    bool shouldAutoScan = false;
    if (wifiUp && !manualScan && autoDisc) {
      if (ip[0] == '\0' && (lastAutoScanMs == 0 || (now - lastAutoScanMs) >= 20000UL)) {
        shouldAutoScan = true;
      } else if (consecutiveMisses >= 2 && (lastAutoScanMs == 0 || (now - lastAutoScanMs) >= 45000UL)) {
        shouldAutoScan = true;
      }
    }

    if (wifiUp && (manualScan || shouldAutoScan)) {
      g_isScanningLan = true;
      g_scanProgressPct = 0;
      char foundIp[32] = {0};
      bool found = g_rpc.discoverSmokerOnLan(pw, foundIp, sizeof(foundIp), &g_scanProgressPct);
      g_isScanningLan = false;
      lastAutoScanMs = millis();

      if (found && foundIp[0] != '\0') {
        xSemaphoreTake(g_mutex, portMAX_DELAY);
        strlcpy(g_workerIp, foundIp, sizeof(g_workerIp));
        strlcpy(ip, foundIp, sizeof(ip));
        if (strcmp(g_discoveredIp, foundIp) != 0 || manualScan) {
          strlcpy(g_discoveredIp, foundIp, sizeof(g_discoveredIp));
          g_workerFoundNewIp = true;
        }
        xSemaphoreGive(g_mutex);
        consecutiveMisses = 0;
        nextPollAt = 0; // immediately poll the discovered Pit Boss!
      } else if (manualScan) {
        g_manualScanFinishedEmpty = true;
      }
    }

    // Standard periodic Pit Boss RPC state poll
    now = millis();
    if (wifiUp && ip[0] != '\0' && (now >= nextPollAt)) {
      SmokerState polled;
      bool ok = g_rpc.pollSmoker(ip, pw, polled);
      if (ok) {
        consecutiveMisses = 0;
      } else if (consecutiveMisses < 250) {
        consecutiveMisses++;
      }

      xSemaphoreTake(g_mutex, portMAX_DELAY);
      g_workerPolledState = polled;
      g_workerHasNewPoll = true;
      xSemaphoreGive(g_mutex);

      nextPollAt = millis() + pollIv;
    }

    vTaskDelay(pdMS_TO_TICKS(80));
  }
}

static void startWifiConnection() {
  if (!g_config.hasWifiCredentials()) {
    g_web.startSetupAp();
    return;
  }
  WiFi.setHostname(g_config.cfg.deviceName);
  if (!g_web.apActive) {
    WiFi.mode(WIFI_STA);
  }
  WiFi.begin(g_config.cfg.wifiSsid, g_config.cfg.wifiPass);
  g_wifiConnecting = true;
  g_wifiAttemptStartMs = millis();
  g_lastWifiRetryMs = millis();
}

void setup() {
  Serial.begin(115200);
  g_mutex = xSemaphoreCreateMutex();

  g_config.load();
  g_tracker.begin();
  g_powerBtns.begin();
  g_tft.begin(g_config.cfg.flipScreen, g_config.cfg.bgrColor, g_config.cfg.brightness);

  // Hold BOTH buttons at power-on to force Wi-Fi Setup AP Portal
  bool forceAp = (digitalRead(PIN_BTN_TOP_RAW) == LOW && digitalRead(PIN_BTN_BOT_RAW) == LOW);

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  if (forceAp || !g_config.hasWifiCredentials()) {
    g_web.startSetupAp();
  } else {
    startWifiConnection();
  }

  syncWorkerCredentials();
  g_web.begin(g_config, g_displayState, g_tracker, g_powerBtns, g_isScanningLan, g_scanProgressPct);

  // Launch non-blocking Pit Boss HTTP JSON-RPC & Auto-Discovery worker on Core 0
  xTaskCreatePinnedToCore(rpcWorkerTask, "pb_rpc", 8192, nullptr, 1, nullptr, 0);
}

void loop() {
  uint32_t now = millis();

  // 1. Manage Wi-Fi connection & resilient fallback AP
  if (WiFi.status() == WL_CONNECTED) {
    if (g_wifiConnecting) {
      g_wifiConnecting = false;
      char ipToast[32];
      snprintf(ipToast, sizeof(ipToast), "WEB: %s", WiFi.localIP().toString().c_str());
      g_ui.showToast(ipToast, 4000);
    }
    if (g_web.apActive) {
      static uint32_t connectedSince = 0;
      if (connectedSince == 0) connectedSince = now;
      if (now - connectedSince > 15000) {
        g_web.stopSetupAp();
        connectedSince = 0;
      }
    }
  } else {
    if (g_config.hasWifiCredentials()) {
      if (g_wifiConnecting && !g_web.apActive && (now - g_wifiAttemptStartMs > 25000)) {
        g_web.startSetupAp();
      }
      if (now - g_lastWifiRetryMs > 25000) {
        g_lastWifiRetryMs = now;
        WiFi.begin(g_config.cfg.wifiSsid, g_config.cfg.wifiPass);
      }
    } else if (!g_web.apActive) {
      g_web.startSetupAp();
    }
  }

  // 2. Web Portal requests
  g_web.handle();

  if (g_web.displayChanged) {
    g_web.displayChanged = false;
    g_tft.applyOrientation(g_config.cfg.flipScreen, g_config.cfg.bgrColor);
    if (!g_powerBtns.screenSleeping) g_tft.setBacklight(g_config.cfg.brightness);
    syncWorkerCredentials();
  }
  if (g_web.wifiChanged) {
    g_web.wifiChanged = false;
    syncWorkerCredentials();
    startWifiConnection();
  }
  if (g_web.pendingMcuCmd) {
    g_web.pendingMcuCmd = false;
    queueGrillCommand(g_web.pendingMcuCmdHex);
  }
  if (g_web.pendingLanScan) {
    g_web.pendingLanScan = false;
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    g_requestLanScan = true;
    xSemaphoreGive(g_mutex);
  }

  // 3. Handle newly discovered Pit Boss IP from Core 0 auto-scanner
  if (g_workerFoundNewIp) {
    char newIp[32] = {0};
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    strlcpy(newIp, g_discoveredIp, sizeof(newIp));
    g_workerFoundNewIp = false;
    xSemaphoreGive(g_mutex);

    if (newIp[0] != '\0') {
      if (strcmp(g_config.cfg.smokerIp, newIp) != 0) {
        strlcpy(g_config.cfg.smokerIp, newIp, sizeof(g_config.cfg.smokerIp));
        g_config.save();
      }
      char msg[32];
      snprintf(msg, sizeof(msg), "GRILL: %s", newIp);
      g_ui.showToast(msg, 3500);
    }
  }
  if (g_manualScanFinishedEmpty) {
    g_manualScanFinishedEmpty = false;
    g_ui.showToast("NO PIT BOSS FOUND", 2500);
  }

  // 4. Consume fresh Pit Boss RPC poll from Core 0 worker
  if (g_workerHasNewPoll) {
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    g_displayState = g_workerPolledState;
    g_workerHasNewPoll = false;
    xSemaphoreGive(g_mutex);

    g_tracker.update(g_displayState, g_config.cfg);
  }

  // 5. Physical Buttons, Battery Monitor & Hold-to-Confirm Actions
  g_powerBtns.update(g_config.cfg, g_tft, g_tracker.alarmActive, g_ui.requiredTopHoldMs(), 750);
  g_ui.handleInput(g_powerBtns, g_config.cfg, g_displayState, g_tracker, g_tft);

  if (g_ui.pendingConfigSave) {
    g_ui.pendingConfigSave = false;
    g_config.save();
    syncWorkerCredentials();
  }
  if (g_ui.pendingMcuCmd) {
    g_ui.pendingMcuCmd = false;
    queueGrillCommand(g_ui.pendingMcuCmdHex);
  }
  if (g_ui.pendingLanScan) {
    g_ui.pendingLanScan = false;
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    g_requestLanScan = true;
    xSemaphoreGive(g_mutex);
  }

  // 6. Render Framebuffer at ~25 FPS (skip SPI flush while screen is battery-sleeping)
  static uint32_t lastFrameMs = 0;
  if (!g_powerBtns.screenSleeping && (now - lastFrameMs >= 40)) {
    lastFrameMs = now;
    g_ui.render(g_tft, g_config.cfg, g_displayState, g_tracker, g_powerBtns,
                g_web.apActive, g_isScanningLan, g_scanProgressPct);
  }

  delay(8);
}
