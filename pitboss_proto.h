#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <lwip/sockets.h>
#include <fcntl.h>
#include <math.h>

struct SmokerState {
  bool isConnected = false;
  bool authError = false;
  bool isFahrenheit = true;

  // -1 indicates unplugged / unavailable
  int16_t grillTemp = -1;
  int16_t grillSetTemp = -1;
  int16_t smokerActTemp = -1;
  int16_t p1Temp = -1;
  int16_t p1Target = -1;
  int16_t p2Temp = -1;
  int16_t p3Temp = -1;
  int16_t p4Temp = -1;

  // Relays
  bool moduleIsOn = false;
  bool fanState = false;
  bool hotState = false;
  bool motorState = false;
  bool lightState = false;
  bool primeState = false;

  // Errors
  bool err1 = false;
  bool err2 = false;
  bool err3 = false;
  bool highTempErr = false;
  bool fanErr = false;
  bool hotErr = false;
  bool motorErr = false;
  bool noPellets = false;
  bool erL = false;

  // Recipe
  uint8_t recipeStep = 0;
  uint32_t recipeTimeSec = 0;

  // Telemetry source metadata
  uint32_t updatedAtMs = 0;
  bool fromPeer = false;
  uint32_t sourceChipId = 0;

  bool hasAnyError() const {
    return noPellets || erL || highTempErr || err1 || err2 || err3 || fanErr || hotErr || motorErr;
  }

  const char* primaryErrorText() const {
    if (noPellets)   return "NO PELLETS DETECTED";
    if (erL)         return "ERL - LOW TEMP ALARM";
    if (highTempErr) return "HIGH TEMP OVERHEAT";
    if (err1)        return "ERR 1 - PROBE/SENSOR OPEN";
    if (err2)        return "ERR 2 - IGNITION TIMEOUT";
    if (err3)        return "ERR 3 - TEMP DRIFT";
    if (fanErr)      return "FAN MOTOR FAULT";
    if (hotErr)      return "IGNITER HOT ROD FAULT";
    if (motorErr)    return "AUGER MOTOR FAULT";
    return nullptr;
  }
};

namespace PitBossCodec {
  static const uint8_t BASE_KEY[8] = {0x8F, 0x80, 0x19, 0xCF, 0x77, 0x6C, 0xFE, 0xB7};

  inline void timedKey(double uptime, uint8_t outKey[8]) {
    uint8_t keyList[8];
    memcpy(keyList, BASE_KEY, 8);
    int listLen = 8;

    double adj = uptime - 5.0;
    if (adj < 0.0) adj = 0.0;
    int64_t n = (int64_t)floor(adj / 10.0);

    int outIdx = 0;
    while (listLen > 1) {
      int p = (int)(n % listLen);
      if (p < 0) p += listLen;
      int v = keyList[p] & 0xFF;
      // Remove element at p
      for (int i = p; i < listLen - 1; ++i) {
        keyList[i] = keyList[i + 1];
      }
      listLen--;

      outKey[outIdx++] = (uint8_t)((v ^ (int)(n & 0xFF)) & 0xFF);
      n = ((n * v + v) & 0xFF);
    }
    outKey[outIdx] = keyList[0];
  }

  inline String encodePasswordHex(const char* password, const uint8_t key[8]) {
    size_t pwLen = strlen(password);
    if (pwLen > 64) pwLen = 64;
    size_t paddedLen = 17 + pwLen;
    uint8_t padded[82];

    for (int i = 0; i < 16; ++i) {
      uint8_t r = (uint8_t)(esp_random() & 0xFF);
      if (r == 0xFF) r = 0xFE;
      padded[i] = r;
    }
    padded[16] = 0xFF;
    memcpy(padded + 17, password, pwLen);

    uint8_t localKey[8];
    memcpy(localKey, key, 8);

    char hexOut[168];
    for (size_t i = 0; i < paddedLen; ++i) {
      uint8_t k = localKey[i % 8];
      uint8_t m = (uint8_t)((padded[i] ^ k) & 0xFF);
      snprintf(hexOut + (i * 2), 3, "%02x", m);
      size_t k2 = (i + 1) % 8;
      localKey[k2] = (uint8_t)(((localKey[k2] ^ m) + i) & 0xFF);
    }
    hexOut[paddedLen * 2] = '\0';
    return String(hexOut);
  }
}

namespace PitBossParser {
  inline int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }

  inline size_t parseHex(const char* hexStr, uint8_t* outBuf, size_t maxBytes) {
    while (*hexStr == ' ' || *hexStr == '\t') hexStr++;
    size_t len = strlen(hexStr);
    size_t count = 0;
    for (size_t i = 0; i + 1 < len && count < maxBytes; i += 2) {
      int hi = hexNibble(hexStr[i]);
      int lo = hexNibble(hexStr[i + 1]);
      if (hi < 0 || lo < 0) break;
      outBuf[count++] = (uint8_t)((hi << 4) | lo);
    }
    return count;
  }

  inline int16_t convertTemp(const uint8_t* parts, size_t len, size_t idx) {
    if (idx + 2 >= len) return -1;
    int temp = (int)parts[idx] * 100 + (int)parts[idx + 1] * 10 + (int)parts[idx + 2];
    if (temp == 960 || temp < 0 || temp > 950) return -1;
    return (int16_t)temp;
  }

  inline int16_t ftoc(int16_t t) {
    if (t < 0) return -1;
    return (int16_t)floor((t - 32.0) / 1.8);
  }

  inline bool parseState(const char* sc11Hex, const char* sc12Hex, SmokerState& out) {
    SmokerState st;
    st.isConnected = true;
    bool gotAny = false;

    uint8_t buf[80];
    if (strncasecmp(sc11Hex, "FE0B", 4) == 0) {
      size_t n = parseHex(sc11Hex, buf, sizeof(buf));
      if (n >= 44) {
        gotAny = true;
        st.moduleIsOn    = (buf[24] == 1);
        st.err1          = (buf[25] == 1);
        st.err2          = (buf[26] == 1);
        st.err3          = (buf[27] == 1);
        st.highTempErr   = (buf[28] == 1);
        st.fanErr        = (buf[29] == 1);
        st.hotErr        = (buf[30] == 1);
        st.motorErr      = (buf[31] == 1);
        st.noPellets     = (buf[32] == 1);
        st.erL           = (buf[33] == 1);
        st.fanState      = (buf[34] == 1);
        st.hotState      = (buf[35] == 1);
        st.motorState    = (buf[36] == 1);
        st.lightState    = (buf[37] == 1);
        st.primeState    = (buf[38] == 1);
        st.recipeStep    = buf[40];
        st.recipeTimeSec = (uint32_t)buf[41] * 3600UL + (uint32_t)buf[42] * 60UL + (uint32_t)buf[43];
      }
    }

    if (strncasecmp(sc12Hex, "FE0C", 4) == 0) {
      size_t n = parseHex(sc12Hex, buf, sizeof(buf));
      if (n >= 27) {
        gotAny = true;
        bool isF = (buf[26] == 1);
        int16_t p1T  = convertTemp(buf, n, 2);
        int16_t p1V  = convertTemp(buf, n, 5);
        int16_t p2V  = convertTemp(buf, n, 8);
        int16_t p3V  = convertTemp(buf, n, 11);
        int16_t p4V  = convertTemp(buf, n, 14);
        int16_t smkV = convertTemp(buf, n, 17);
        int16_t setV = convertTemp(buf, n, 20);
        int16_t grlV = convertTemp(buf, n, 23);

        if (!isF) {
          p1T  = ftoc(p1T);
          p1V  = ftoc(p1V);
          p2V  = ftoc(p2V);
          p3V  = ftoc(p3V);
          p4V  = ftoc(p4V);
          smkV = ftoc(smkV);
          setV = ftoc(setV);
          grlV = ftoc(grlV);
        }

        st.isFahrenheit  = isF;
        st.p1Target      = p1T;
        st.p1Temp        = p1V;
        st.p2Temp        = p2V;
        st.p3Temp        = p3V;
        st.p4Temp        = p4V;
        st.smokerActTemp = smkV;
        st.grillSetTemp  = setV;
        st.grillTemp     = grlV;
      }
    }

    if (gotAny) {
      st.updatedAtMs = millis();
      out = st;
    }
    return gotAny;
  }
}

namespace PitBossCommands {
  inline void makeSetGrillTemp(int temp, char outHex[20]) {
    if (temp < 150) temp = 150;
    if (temp > 500) temp = 500;
    int h = temp / 100;
    int t = (temp % 100) / 10;
    int o = temp % 10;
    snprintf(outHex, 20, "FE0501%02x%02x%02xFF", h, t, o);
  }

  inline void makeSetProbe1Target(int temp, char outHex[20]) {
    if (temp < 50) temp = 50;
    if (temp > 300) temp = 300;
    int h = temp / 100;
    int t = (temp % 100) / 10;
    int o = temp % 10;
    snprintf(outHex, 20, "FE0502%02x%02x%02xFF", h, t, o);
  }

  inline const char* makeLightCmd(bool turnOn) {
    return turnOn ? "FE0201FF" : "FE0202FF";
  }

  inline const char* makePrimeCmd(bool turnOn) {
    return turnOn ? "FE0801FF" : "FE0800FF";
  }

  inline const char* makePowerOnCmd() {
    return "FE0101FF";
  }

  inline const char* makePowerOffCmd() {
    return "FE0102FF";
  }
}

class PitBossRpcClient {
public:
  bool fetchUptime(const char* ip, double& outUptime, uint16_t timeoutMs = 2500) {
    if (!ip || !ip[0]) return false;
    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + ip + "/rpc";
    http.setConnectTimeout(timeoutMs);
    http.setTimeout(timeoutMs);
    http.setReuse(false);

    if (!http.begin(client, url)) return false;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Connection", "close");

    int code = http.POST("{\"id\":1,\"method\":\"Sys.GetInfo\"}");
    if (code != 200) {
      http.end();
      return false;
    }
    String body = http.getString();
    http.end();

    const char* p = strstr(body.c_str(), "\"uptime\"");
    if (!p) return false;
    p = strchr(p, ':');
    if (!p) return false;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    char* endPtr = nullptr;
    double val = strtod(p, &endPtr);
    if (endPtr == p) return false;
    outUptime = val;
    return true;
  }

  bool pollSmoker(const char* ip, const char* password, SmokerState& outState) {
    double uptime = 0.0;
    if (!fetchUptime(ip, uptime)) {
      outState.isConnected = false;
      outState.authError = false;
      return false;
    }

    uint8_t key[8];
    PitBossCodec::timedKey(uptime, key);
    String encPw = PitBossCodec::encodePasswordHex(password, key);

    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + ip + "/rpc";
    http.setConnectTimeout(2500);
    http.setTimeout(2500);
    http.setReuse(false);

    if (!http.begin(client, url)) {
      outState.isConnected = false;
      return false;
    }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Connection", "close");

    String payload = String("{\"id\":2,\"method\":\"PB.GetState\",\"params\":{\"psw\":\"") + encPw + "\"}}";
    int code = http.POST(payload);
    if (code != 200) {
      http.end();
      outState.isConnected = false;
      return false;
    }
    String body = http.getString();
    http.end();

    char sc11[160] = {0};
    char sc12[120] = {0};
    bool ok11 = extractJsonStr(body.c_str(), "\"sc_11\"", sc11, sizeof(sc11));
    bool ok12 = extractJsonStr(body.c_str(), "\"sc_12\"", sc12, sizeof(sc12));

    if (!ok11 && !ok12) {
      outState.isConnected = false;
      outState.authError = (strstr(body.c_str(), "\"error\"") != nullptr);
      return false;
    }

    SmokerState parsed;
    if (PitBossParser::parseState(sc11, sc12, parsed)) {
      parsed.authError = false;
      parsed.fromPeer = false;
      outState = parsed;
      return true;
    }
    outState.isConnected = false;
    return false;
  }

  bool sendMcuCommand(const char* ip, const char* password, const char* cmdHex) {
    double uptime = 0.0;
    if (!fetchUptime(ip, uptime)) return false;

    uint8_t key[8];
    PitBossCodec::timedKey(uptime, key);
    String encPw = PitBossCodec::encodePasswordHex(password, key);

    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + ip + "/rpc";
    http.setConnectTimeout(2500);
    http.setTimeout(2500);
    http.setReuse(false);

    if (!http.begin(client, url)) return false;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Connection", "close");

    String payload = String("{\"id\":3,\"method\":\"PB.SendMCUCommand\",\"params\":{\"psw\":\"")
                   + encPw + "\",\"command\":\"" + cmdHex + "\"}}";
    int code = http.POST(payload);
    http.end();
    return (code == 200);
  }

  // Verify whether a candidate LAN IP is an actual Pit Boss Mongoose RPC controller
  // (distinguishing it from routers, NAS boxes, or Shelly Mongoose devices).
  bool isPitBossController(const char* ip, const char* password) {
    double uptime = 0.0;
    if (!fetchUptime(ip, uptime, 850)) return false;

    uint8_t key[8];
    PitBossCodec::timedKey(uptime, key);
    String encPw = PitBossCodec::encodePasswordHex(password ? password : "", key);

    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + ip + "/rpc";
    http.setConnectTimeout(900);
    http.setTimeout(900);
    http.setReuse(false);

    if (!http.begin(client, url)) return false;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Connection", "close");

    String payload = String("{\"id\":2,\"method\":\"PB.GetState\",\"params\":{\"psw\":\"") + encPw + "\"}}";
    int code = http.POST(payload);
    if (code <= 0) {
      http.end();
      return false;
    }
    String body = http.getString();
    http.end();

    // Direct match on Pit Boss state payload
    if (body.indexOf("\"sc_11\"") >= 0 || body.indexOf("\"sc_12\"") >= 0) {
      return true;
    }
    // If password differs, Pit Boss still recognizes PB.GetState (whereas non-Pit-Boss Mongoose devices return 404 / No such method)
    if (code == 200 && body.indexOf("\"error\"") >= 0 &&
        body.indexOf("No such method") < 0 && body.indexOf("404") < 0) {
      return true;
    }
    return false;
  }

  // Fast non-blocking LAN auto-discovery (~5s across the local /24 subnet)
  bool discoverSmokerOnLan(const char* password, char* outIp, size_t outLen, volatile uint8_t* progressPct = nullptr) {
    if (WiFi.status() != WL_CONNECTED) return false;
    IPAddress myIp = WiFi.localIP();
    if (myIp[0] == 0) return false;

    if (progressPct) *progressPct = 2;

    // 1. Quick mDNS _http._tcp service check first
    int mdnsCount = MDNS.queryService("http", "tcp");
    for (int i = 0; i < mdnsCount; ++i) {
      IPAddress cand = MDNS.IP(i);
      if (cand[0] == 0 || cand == myIp) continue;
      String candStr = cand.toString();
      if (isPitBossController(candStr.c_str(), password)) {
        strlcpy(outIp, candStr.c_str(), outLen);
        if (progressPct) *progressPct = 100;
        return true;
      }
    }

    // 2. 4-socket parallel non-blocking TCP port-80 sweep across local /24
    uint8_t myHost = myIp[3];
    int host = 1;
    while (host <= 254) {
      if (WiFi.status() != WL_CONNECTED) return false;
      if (progressPct) *progressPct = (uint8_t)((host * 100) / 255);

      int fds[4] = {-1, -1, -1, -1};
      uint8_t hosts[4] = {0, 0, 0, 0};
      int maxFd = -1;

      for (int b = 0; b < 4 && host <= 254; ++host) {
        if (host == myHost) continue;
        int s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s < 0) break;

        int flags = ::fcntl(s, F_GETFL, 0);
        ::fcntl(s, F_SETFL, flags | O_NONBLOCK);

        IPAddress target(myIp[0], myIp[1], myIp[2], (uint8_t)host);
        struct sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(80);
        addr.sin_addr.s_addr = (uint32_t)target;

        ::connect(s, (struct sockaddr*)&addr, sizeof(addr));
        fds[b] = s;
        hosts[b] = (uint8_t)host;
        if (s > maxFd) maxFd = s;
        ++b;
      }

      uint8_t openHosts[4];
      int openCount = 0;
      if (maxFd < 0) {
        vTaskDelay(pdMS_TO_TICKS(50));
        host++;
        continue;
      }
      if (maxFd >= 0) {
        fd_set wfds;
        FD_ZERO(&wfds);
        for (int b = 0; b < 4; ++b) {
          if (fds[b] >= 0) FD_SET(fds[b], &wfds);
        }
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 85000; // 85 ms per batch of 4 IPs
        int ready = ::select(maxFd + 1, nullptr, &wfds, nullptr, &tv);
        if (ready > 0) {
          for (int b = 0; b < 4; ++b) {
            if (fds[b] >= 0 && FD_ISSET(fds[b], &wfds)) {
              int soErr = -1;
              socklen_t errLen = sizeof(soErr);
              if (::getsockopt(fds[b], SOL_SOCKET, SO_ERROR, &soErr, &errLen) == 0 && soErr == 0) {
                openHosts[openCount++] = hosts[b];
              }
            }
          }
        }
      }

      for (int b = 0; b < 4; ++b) {
        if (fds[b] >= 0) ::closesocket(fds[b]);
      }

      // Check any open port-80 host in this batch for Pit Boss RPC
      for (int k = 0; k < openCount; ++k) {
        char candIp[20];
        snprintf(candIp, sizeof(candIp), "%u.%u.%u.%u", myIp[0], myIp[1], myIp[2], openHosts[k]);
        if (isPitBossController(candIp, password)) {
          strlcpy(outIp, candIp, outLen);
          if (progressPct) *progressPct = 100;
          return true;
        }
      }

      vTaskDelay(pdMS_TO_TICKS(5));
    }

    if (progressPct) *progressPct = 100;
    return false;
  }

private:
  static bool extractJsonStr(const char* json, const char* quotedKey, char* out, size_t maxLen) {
    const char* p = strstr(json, quotedKey);
    if (!p) return false;
    p = strchr(p + strlen(quotedKey), ':');
    if (!p) return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < maxLen) {
      out[i++] = *p++;
    }
    out[i] = '\0';
    return i > 0;
  }
};
