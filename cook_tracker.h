#pragma once
#include <Arduino.h>
#include "config_store.h"
#include "pitboss_proto.h"

// Multi-resolution temperature history for 30m, 2h, and 6h cook graphs
static const int HIST_LEN = 180;

struct TempSample {
  int16_t grill;
  int16_t p1;
  int16_t p2;
};

struct HistoryRing {
  TempSample pts[HIST_LEN];
  int head = 0;
  int count = 0;
  uint32_t intervalMs = 15000;
  uint32_t lastPushMs = 0;

  void init(uint32_t ivMs) {
    intervalMs = ivMs;
    head = 0;
    count = 0;
    lastPushMs = 0;
  }

  void push(int16_t grill, int16_t p1, int16_t p2, uint32_t nowMs) {
    if (lastPushMs != 0 && (nowMs - lastPushMs) < intervalMs) return;
    lastPushMs = nowMs;
    pts[head] = {grill, p1, p2};
    head = (head + 1) % HIST_LEN;
    if (count < HIST_LEN) count++;
  }

  const TempSample& getOldestToNewest(int idx) const {
    int start = (count < HIST_LEN) ? 0 : head;
    return pts[(start + idx) % HIST_LEN];
  }
};

class CookTracker {
public:
  HistoryRing ring30m;  // 180 * 10s  = 30 mins
  HistoryRing ring2h;   // 180 * 40s  = 2 hours
  HistoryRing ring6h;   // 180 * 120s = 6 hours

  // Alert state
  bool alarmActive = false;
  bool alarmIsCritical = false; // true = red error/flameout, false = green target reached
  char alarmTitle[28] = {0};
  char alarmDetail[36] = {0};

  // Stall / slope calculation (°/hr on Probe 1) & active cook timer
  bool hasP1Slope = false;
  int16_t p1SlopePerHr = 0;
  bool isInStall = false;
  uint32_t cookStartedMs = 0;
  bool cookTimerActive = false;

  void begin() {
    ring30m.init(10000UL);
    ring2h.init(40000UL);
    ring6h.init(120000UL);
  }

  // Pick the richest ring for a requested span (0=30m, 1=2h, 2=6h) so 2h/6h never look empty early in a cook
  const HistoryRing& activeRingForSpan(int span, uint32_t* outStepSec = nullptr) const {
    if (span == 2 && ring6h.count >= 6) {
      if (outStepSec) *outStepSec = ring6h.intervalMs / 1000UL;
      return ring6h;
    }
    if (span >= 1 && ring2h.count >= 6) {
      if (outStepSec) *outStepSec = ring2h.intervalMs / 1000UL;
      return ring2h;
    }
    if (outStepSec) *outStepSec = ring30m.intervalMs / 1000UL;
    return ring30m;
  }

  uint32_t elapsedCookSeconds() const {
    if (!cookTimerActive) return 0;
    return (millis() - cookStartedMs) / 1000UL;
  }

  void update(const SmokerState& st, const AppConfig& cfg) {
    if (!st.isConnected) return;

    uint32_t now = millis();
    if (st.moduleIsOn) {
      if (!cookTimerActive) {
        cookTimerActive = true;
        cookStartedMs = now;
      }
    } else if (cookTimerActive && st.grillTemp > 0 && st.grillTemp < (st.isFahrenheit ? 115 : 46)) {
      cookTimerActive = false;
    }

    if (st.moduleIsOn || st.grillTemp > 0 || st.p1Temp > 0 || st.p2Temp > 0) {
      ring30m.push(st.grillTemp, st.p1Temp, st.p2Temp, now);
      ring2h.push(st.grillTemp, st.p1Temp, st.p2Temp, now);
      ring6h.push(st.grillTemp, st.p1Temp, st.p2Temp, now);
      computeSlopeAndStall(st);
    }

    evaluateAlerts(st, cfg);
  }

  void acknowledgeAlarm() {
    alarmActive = false;
  }

  void resetLowPitArm() {
    lowGrillArmed = false;
  }

private:
  bool lowGrillArmed = false;
  bool latchedHwErr = false;
  bool latchedLowGrill = false;
  bool latchedHighGrill = false;
  bool latchedP1 = false;
  bool latchedP2 = false;
  bool latchedP3 = false;
  bool latchedP4 = false;

  void computeSlopeAndStall(const SmokerState& st) {
    // Look back ~15 minutes (60 samples in ring30m, or at least 20 samples = 5 min)
    if (st.p1Temp <= 0 || ring30m.count < 20) {
      hasP1Slope = false;
      isInStall = false;
      return;
    }
    int lookback = (ring30m.count >= 60) ? 60 : ring30m.count;
    const TempSample& oldPt = ring30m.getOldestToNewest(ring30m.count - lookback);
    if (oldPt.p1 <= 0) {
      hasP1Slope = false;
      isInStall = false;
      return;
    }
    float hours = (lookback * (ring30m.intervalMs / 1000.0f)) / 3600.0f;
    if (hours < 0.05f) return;
    p1SlopePerHr = (int16_t)roundf((st.p1Temp - oldPt.p1) / hours);
    hasP1Slope = true;

    int stallMin = st.isFahrenheit ? 145 : 63;
    int stallMax = st.isFahrenheit ? 182 : 83;
    isInStall = (ring30m.count >= 40) &&
                (st.p1Temp >= stallMin && st.p1Temp <= stallMax) &&
                (p1SlopePerHr >= -2 && p1SlopePerHr <= 4) &&
                (st.grillTemp > st.p1Temp + (st.isFahrenheit ? 25 : 14));
  }

  void triggerAlarm(bool critical, const char* title, const char* detail) {
    alarmActive = true;
    alarmIsCritical = critical;
    strlcpy(alarmTitle, title, sizeof(alarmTitle));
    strlcpy(alarmDetail, detail, sizeof(alarmDetail));
  }

  void evaluateAlerts(const SmokerState& st, const AppConfig& cfg) {
    if (!cfg.alertsEnabled) return;
    const char unit = st.isFahrenheit ? 'F' : 'C';

    // 1. Hardware fault errors (always highest priority)
    if (st.hasAnyError()) {
      if (!latchedHwErr) {
        latchedHwErr = true;
        triggerAlarm(true, "SMOKER FAULT!", st.primaryErrorText());
      }
    } else {
      latchedHwErr = false;
    }

    // 2. Low pit / flameout guard (arms automatically once pit warms past threshold + 15)
    if (cfg.lowGrillAlarm > 0 && st.moduleIsOn && st.grillTemp > 0) {
      if (st.grillTemp >= cfg.lowGrillAlarm + 15) {
        lowGrillArmed = true;
      }
      if (lowGrillArmed && st.grillTemp <= cfg.lowGrillAlarm) {
        if (!latchedLowGrill) {
          latchedLowGrill = true;
          char msg[36];
          snprintf(msg, sizeof(msg), "PIT DROPPED TO %d\x7F%c (MIN %d)", st.grillTemp, unit, cfg.lowGrillAlarm);
          triggerAlarm(true, "LOW PIT TEMP!", msg);
        }
      } else if (st.grillTemp >= cfg.lowGrillAlarm + 5) {
        latchedLowGrill = false;
      }
    } else if (!st.moduleIsOn) {
      lowGrillArmed = false;
      latchedLowGrill = false;
    }

    // 3. High pit overtemp guard
    if (cfg.highGrillAlarm > 0 && st.grillTemp >= cfg.highGrillAlarm) {
      if (!latchedHighGrill) {
        latchedHighGrill = true;
        char msg[36];
        snprintf(msg, sizeof(msg), "PIT AT %d\x7F%c (MAX %d)", st.grillTemp, unit, cfg.highGrillAlarm);
        triggerAlarm(true, "HIGH PIT TEMP!", msg);
      }
    } else if (cfg.highGrillAlarm <= 0 || (st.grillTemp > 0 && st.grillTemp < cfg.highGrillAlarm - 10)) {
      latchedHighGrill = false;
    }

    // 4. Meat Probe Targets
    checkProbeAlert(1, st.p1Temp, cfg.targetP1, unit, latchedP1);
    checkProbeAlert(2, st.p2Temp, cfg.targetP2, unit, latchedP2);
    checkProbeAlert(3, st.p3Temp, cfg.targetP3, unit, latchedP3);
    checkProbeAlert(4, st.p4Temp, cfg.targetP4, unit, latchedP4);
  }

  // Debounced: needs 3 consecutive readings at/above target to fire, and a brief probe dropout
  // (reading goes invalid) no longer re-arms the alert, so it can't re-fire every few seconds.
  uint8_t probeHits[5] = {0, 0, 0, 0, 0};
  uint32_t probeInvalidSinceMs[5] = {0, 0, 0, 0, 0};

  void checkProbeAlert(int num, int16_t temp, int16_t target, char unit, bool& latch) {
    uint32_t now = millis();
    if (target > 0 && temp > 0) {
      probeInvalidSinceMs[num] = 0;
      if (temp >= target) {
        if (!latch && ++probeHits[num] >= 3) {
          latch = true;
          probeHits[num] = 0;
          char title[28];
          char msg[36];
          snprintf(title, sizeof(title), "PROBE %d READY!", num);
          snprintf(msg, sizeof(msg), "REACHED %d\x7F%c (TARGET %d\x7F%c)", temp, unit, target, unit);
          triggerAlarm(false, title, msg);
        }
      } else {
        probeHits[num] = 0;
        if (temp <= target - 3) latch = false;
      }
    } else {
      probeHits[num] = 0;
      if (target <= 0) {
        latch = false;
      } else {
        if (probeInvalidSinceMs[num] == 0) probeInvalidSinceMs[num] = now ? now : 1;
        if (now - probeInvalidSinceMs[num] > 120000UL) latch = false;  // probe unplugged for 2+ min
      }
    }
  }
};
