#pragma once
#include <Arduino.h>
#include <SPI.h>

// Original LilyGO TTGO T-Display V1.1 (16MB) pinout
static const int PIN_TFT_MOSI = 19;
static const int PIN_TFT_SCLK = 18;
static const int PIN_TFT_CS   = 5;
static const int PIN_TFT_DC   = 16;
static const int PIN_TFT_RST  = 23;
static const int PIN_TFT_BL   = 4;

static const int TFT_W = 240;
static const int TFT_H = 135;

static inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
}

namespace Theme {
  static constexpr uint16_t BG        = rgb565(16, 16, 19);
  static constexpr uint16_t CARD      = rgb565(28, 29, 35);
  static constexpr uint16_t CARD_ALT  = rgb565(38, 40, 48);
  static constexpr uint16_t BORDER    = rgb565(58, 60, 74);
  static constexpr uint16_t ORANGE    = rgb565(255, 87, 34);
  static constexpr uint16_t AMBER     = rgb565(255, 185, 0);
  static constexpr uint16_t GREEN     = rgb565(52, 205, 92);
  static constexpr uint16_t RED       = rgb565(255, 58, 48);
  static constexpr uint16_t CYAN      = rgb565(56, 189, 248);
  static constexpr uint16_t WHITE     = rgb565(250, 250, 252);
  static constexpr uint16_t MUTED     = rgb565(138, 140, 158);
  static constexpr uint16_t DIM       = rgb565(75, 78, 92);
  static constexpr uint16_t DARK_RED  = rgb565(90, 16, 16);
  static constexpr uint16_t DARK_GRN  = rgb565(14, 75, 32);
}

// Compact 5x7 ASCII font (0x20..0x7F, where 0x7F = degree symbol)
static const uint8_t FONT5X7[96][5] PROGMEM = {
  {0x00,0x00,0x00,0x00,0x00}, // ' '
  {0x00,0x00,0x5F,0x00,0x00}, // '!'
  {0x00,0x07,0x00,0x07,0x00}, // '"'
  {0x14,0x7F,0x14,0x7F,0x14}, // '#'
  {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
  {0x23,0x13,0x08,0x64,0x62}, // '%'
  {0x36,0x49,0x55,0x22,0x50}, // '&'
  {0x00,0x05,0x03,0x00,0x00}, // '''
  {0x00,0x1C,0x22,0x41,0x00}, // '('
  {0x00,0x41,0x22,0x1C,0x00}, // ')'
  {0x14,0x08,0x3E,0x08,0x14}, // '*'
  {0x08,0x08,0x3E,0x08,0x08}, // '+'
  {0x00,0x50,0x30,0x00,0x00}, // ','
  {0x08,0x08,0x08,0x08,0x08}, // '-'
  {0x00,0x60,0x60,0x00,0x00}, // '.'
  {0x20,0x10,0x08,0x04,0x02}, // '/'
  {0x3E,0x51,0x49,0x45,0x3E}, // '0'
  {0x00,0x42,0x7F,0x40,0x00}, // '1'
  {0x42,0x61,0x51,0x49,0x46}, // '2'
  {0x21,0x41,0x45,0x4B,0x31}, // '3'
  {0x18,0x14,0x12,0x7F,0x10}, // '4'
  {0x27,0x45,0x45,0x45,0x39}, // '5'
  {0x3C,0x4A,0x49,0x49,0x30}, // '6'
  {0x01,0x71,0x09,0x05,0x03}, // '7'
  {0x36,0x49,0x49,0x49,0x36}, // '8'
  {0x06,0x49,0x49,0x29,0x1E}, // '9'
  {0x00,0x36,0x36,0x00,0x00}, // ':'
  {0x00,0x56,0x36,0x00,0x00}, // ';'
  {0x08,0x14,0x22,0x41,0x00}, // '<'
  {0x14,0x14,0x14,0x14,0x14}, // '='
  {0x00,0x41,0x22,0x14,0x08}, // '>'
  {0x02,0x01,0x51,0x09,0x06}, // '?'
  {0x32,0x49,0x79,0x41,0x3E}, // '@'
  {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
  {0x7F,0x49,0x49,0x49,0x36}, // 'B'
  {0x3E,0x41,0x41,0x41,0x22}, // 'C'
  {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
  {0x7F,0x49,0x49,0x49,0x41}, // 'E'
  {0x7F,0x09,0x09,0x09,0x01}, // 'F'
  {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
  {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
  {0x00,0x41,0x7F,0x41,0x00}, // 'I'
  {0x20,0x40,0x41,0x3F,0x01}, // 'J'
  {0x7F,0x08,0x14,0x22,0x41}, // 'K'
  {0x7F,0x40,0x40,0x40,0x40}, // 'L'
  {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
  {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
  {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
  {0x7F,0x09,0x09,0x09,0x06}, // 'P'
  {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
  {0x7F,0x09,0x19,0x29,0x46}, // 'R'
  {0x46,0x49,0x49,0x49,0x31}, // 'S'
  {0x01,0x01,0x7F,0x01,0x01}, // 'T'
  {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
  {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
  {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
  {0x63,0x14,0x08,0x14,0x63}, // 'X'
  {0x07,0x08,0x70,0x08,0x07}, // 'Y'
  {0x61,0x51,0x49,0x45,0x43}, // 'Z'
  {0x00,0x7F,0x41,0x41,0x00}, // '['
  {0x02,0x04,0x08,0x10,0x20}, // '\'
  {0x00,0x41,0x41,0x7F,0x00}, // ']'
  {0x04,0x02,0x01,0x02,0x04}, // '^'
  {0x40,0x40,0x40,0x40,0x40}, // '_'
  {0x00,0x01,0x02,0x04,0x00}, // '`'
  {0x20,0x54,0x54,0x54,0x78}, // 'a'
  {0x7F,0x48,0x44,0x44,0x38}, // 'b'
  {0x38,0x44,0x44,0x44,0x20}, // 'c'
  {0x38,0x44,0x44,0x48,0x7F}, // 'd'
  {0x38,0x54,0x54,0x54,0x18}, // 'e'
  {0x08,0x7E,0x09,0x01,0x02}, // 'f'
  {0x0C,0x52,0x52,0x52,0x3E}, // 'g'
  {0x7F,0x08,0x04,0x04,0x78}, // 'h'
  {0x00,0x44,0x7D,0x40,0x00}, // 'i'
  {0x20,0x40,0x44,0x3D,0x00}, // 'j'
  {0x7F,0x10,0x28,0x44,0x00}, // 'k'
  {0x00,0x41,0x7F,0x40,0x00}, // 'l'
  {0x7C,0x04,0x18,0x04,0x78}, // 'm'
  {0x7C,0x08,0x04,0x04,0x78}, // 'n'
  {0x38,0x44,0x44,0x44,0x38}, // 'o'
  {0x7C,0x14,0x14,0x14,0x08}, // 'p'
  {0x08,0x14,0x14,0x18,0x7C}, // 'q'
  {0x7C,0x08,0x04,0x04,0x08}, // 'r'
  {0x48,0x54,0x54,0x54,0x20}, // 's'
  {0x04,0x3F,0x44,0x40,0x20}, // 't'
  {0x3C,0x40,0x40,0x20,0x7C}, // 'u'
  {0x1C,0x20,0x40,0x20,0x1C}, // 'v'
  {0x3C,0x40,0x30,0x40,0x3C}, // 'w'
  {0x44,0x28,0x10,0x28,0x44}, // 'x'
  {0x0C,0x50,0x50,0x50,0x3C}, // 'y'
  {0x44,0x64,0x54,0x4C,0x44}, // 'z'
  {0x00,0x08,0x36,0x41,0x00}, // '{'
  {0x00,0x00,0x7F,0x00,0x00}, // '|'
  {0x00,0x41,0x36,0x08,0x00}, // '}'
  {0x08,0x04,0x08,0x10,0x08}, // '~'
  {0x06,0x09,0x09,0x06,0x00}  // 0x7F = degree symbol
};

class ST7789Canvas {
public:
  ST7789Canvas() : spi(VSPI) {}

  void begin(bool flipScreen, bool bgrOrder, uint8_t brightness) {
    if (!fb) {
      fb = (uint16_t*)malloc(TFT_W * TFT_H * sizeof(uint16_t));
    }

    pinMode(PIN_TFT_CS, OUTPUT);
    pinMode(PIN_TFT_DC, OUTPUT);
    pinMode(PIN_TFT_RST, OUTPUT);
    digitalWrite(PIN_TFT_CS, HIGH);
    digitalWrite(PIN_TFT_DC, HIGH);

    // Backlight PWM
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(PIN_TFT_BL, 5000, 8);
#else
    ledcSetup(0, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, 0);
#endif
    setBacklight(0);

    spi.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);

    // Hardware reset
    digitalWrite(PIN_TFT_RST, HIGH);
    delay(10);
    digitalWrite(PIN_TFT_RST, LOW);
    delay(20);
    digitalWrite(PIN_TFT_RST, HIGH);
    delay(130);

    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);

    writeCmd(0x01); // SWRESET
    digitalWrite(PIN_TFT_CS, HIGH);
    spi.endTransaction();
    delay(130);

    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);

    writeCmd(0x11); // SLPOUT
    digitalWrite(PIN_TFT_CS, HIGH);
    spi.endTransaction();
    delay(120);

    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);

    writeCmd(0x3A); writeData8(0x55); // 16-bit RGB565
    writeCmd(0xB2); writeData8(0x0C); writeData8(0x0C); writeData8(0x00); writeData8(0x33); writeData8(0x33);
    writeCmd(0xB7); writeData8(0x35);
    writeCmd(0xBB); writeData8(0x28);
    writeCmd(0xC0); writeData8(0x0C);
    writeCmd(0xC2); writeData8(0x01); writeData8(0xFF);
    writeCmd(0xC3); writeData8(0x10);
    writeCmd(0xC4); writeData8(0x20);
    writeCmd(0xC6); writeData8(0x0F);
    writeCmd(0xD0); writeData8(0xA4); writeData8(0xA1);
    writeCmd(0x21); // INVON (required for 1.14" IPS panel)
    writeCmd(0x13); // NORON
    writeCmd(0x29); // DISPON

    digitalWrite(PIN_TFT_CS, HIGH);
    spi.endTransaction();
    delay(40);

    applyOrientation(flipScreen, bgrOrder);
    clear(Theme::BG);
    flush();
    setBacklight(brightness);
  }

  void applyOrientation(bool flipScreen, bool bgrOrder) {
    curFlip = flipScreen;
    curBgr = bgrOrder;
    uint8_t mad = flipScreen ? 0xA0 : 0x60; // rotation 3 vs rotation 1
    if (bgrOrder) mad |= 0x08;              // TFT_MAD_BGR
    colOffset = 40;
    rowOffset = flipScreen ? 52 : 53;

    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);
    writeCmd(0x36);
    writeData8(mad);
    digitalWrite(PIN_TFT_CS, HIGH);
    spi.endTransaction();
  }

  void setBacklight(uint8_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(PIN_TFT_BL, duty);
#else
    ledcWrite(0, duty);
#endif
  }

  void flush() {
    if (!fb) return;
    uint16_t x0 = colOffset;
    uint16_t x1 = colOffset + TFT_W - 1;
    uint16_t y0 = rowOffset;
    uint16_t y1 = rowOffset + TFT_H - 1;

    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);

    writeCmd(0x2A);
    writeData16(x0);
    writeData16(x1);

    writeCmd(0x2B);
    writeData16(y0);
    writeData16(y1);

    writeCmd(0x2C);
    digitalWrite(PIN_TFT_DC, HIGH);
    spi.writeBytes((const uint8_t*)fb, TFT_W * TFT_H * 2);

    digitalWrite(PIN_TFT_CS, HIGH);
    spi.endTransaction();
  }

  // --- Framebuffer Drawing Primitives ---

  inline void clear(uint16_t color) {
    if (!fb) return;
    uint16_t sw = swap16(color);
    uint32_t pair = ((uint32_t)sw << 16) | sw;
    uint32_t* p32 = (uint32_t*)fb;
    size_t n32 = (TFT_W * TFT_H) / 2;
    for (size_t i = 0; i < n32; ++i) p32[i] = pair;
  }

  inline void drawPixel(int x, int y, uint16_t color) {
    if (!fb || (unsigned)x >= TFT_W || (unsigned)y >= TFT_H) return;
    fb[y * TFT_W + x] = swap16(color);
  }

  void fillRect(int x, int y, int w, int h, uint16_t color) {
    if (!fb || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TFT_W) w = TFT_W - x;
    if (y + h > TFT_H) h = TFT_H - y;
    if (w <= 0 || h <= 0) return;

    uint16_t sw = swap16(color);
    for (int j = y; j < y + h; ++j) {
      uint16_t* row = &fb[j * TFT_W + x];
      for (int i = 0; i < w; ++i) row[i] = sw;
    }
  }

  void drawHLine(int x, int y, int w, uint16_t color) {
    fillRect(x, y, w, 1, color);
  }

  void drawVLine(int x, int y, int h, uint16_t color) {
    fillRect(x, y, 1, h, color);
  }

  void drawRect(int x, int y, int w, int h, uint16_t color) {
    drawHLine(x, y, w, color);
    drawHLine(x, y + h - 1, w, color);
    drawVLine(x, y, h, color);
    drawVLine(x + w - 1, y, h, color);
  }

  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
    if (r <= 0) { fillRect(x, y, w, h, color); return; }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    fillRect(x + r, y, w - 2 * r, h, color);
    for (int dy = 0; dy < r; ++dy) {
      int ry = r - dy;
      int dx = 0;
      while ((dx + 1) * (dx + 1) + ry * ry <= r * r) dx++;
      int span = r - dx;
      fillRect(x + span, y + dy, r - span, 1, color);
      fillRect(x + w - r, y + dy, dx, 1, color);
      fillRect(x + span, y + h - 1 - dy, r - span, 1, color);
      fillRect(x + w - r, y + h - 1 - dy, dx, 1, color);
    }
    fillRect(x, y + r, r, h - 2 * r, color);
    fillRect(x + w - r, y + r, r, h - 2 * r, color);
  }

  void drawRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
    if (r <= 1) { drawRect(x, y, w, h, color); return; }
    drawHLine(x + r, y, w - 2 * r, color);
    drawHLine(x + r, y + h - 1, w - 2 * r, color);
    drawVLine(x, y + r, h - 2 * r, color);
    drawVLine(x + w - 1, y + r, h - 2 * r, color);
    int f = 1 - r, ddF_x = 1, ddF_y = -2 * r, cx = 0, cy = r;
    while (cx < cy) {
      if (f >= 0) { cy--; ddF_y += 2; f += ddF_y; }
      cx++; ddF_x += 2; f += ddF_x;
      drawPixel(x + r - cx, y + r - cy, color);
      drawPixel(x + r - cy, y + r - cx, color);
      drawPixel(x + w - 1 - r + cx, y + r - cy, color);
      drawPixel(x + w - 1 - r + cy, y + r - cx, color);
      drawPixel(x + r - cx, y + h - 1 - r + cy, color);
      drawPixel(x + r - cy, y + h - 1 - r + cx, color);
      drawPixel(x + w - 1 - r + cx, y + h - 1 - r + cy, color);
      drawPixel(x + w - 1 - r + cy, y + h - 1 - r + cx, color);
    }
  }

  void fillCircle(int x0, int y0, int r, uint16_t color) {
    for (int y = -r; y <= r; ++y) {
      for (int x = -r; x <= r; ++x) {
        if (x * x + y * y <= r * r) drawPixel(x0 + x, y0 + y, color);
      }
    }
  }

  void drawLine(int x0, int y0, int x1, int y1, uint16_t color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
      drawPixel(x0, y0, color);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }

  void drawThickLine(int x0, int y0, int x1, int y1, uint16_t color) {
    drawLine(x0, y0, x1, y1, color);
    drawLine(x0, y0 + 1, x1, y1 + 1, color);
  }

  // --- Text Rendering ---
  void drawChar(int x, int y, char c, uint16_t color, int scale = 1) {
    uint8_t idx = ((uint8_t)c >= 0x20 && (uint8_t)c <= 0x7F) ? ((uint8_t)c - 0x20) : 0;
    for (int col = 0; col < 5; ++col) {
      uint8_t bits = pgm_read_byte(&FONT5X7[idx][col]);
      for (int row = 0; row < 7; ++row) {
        if (bits & (1 << row)) {
          if (scale == 1) drawPixel(x + col, y + row, color);
          else fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
      }
    }
  }

  void drawText(int x, int y, const char* str, uint16_t color, int scale = 1) {
    if (!str) return;
    int adv = 6 * scale;
    while (*str) {
      drawChar(x, y, *str++, color, scale);
      x += adv;
    }
  }

  int textWidth(const char* str, int scale = 1) const {
    if (!str || !*str) return 0;
    return (int)strlen(str) * 6 * scale - scale;
  }

  void drawTextRight(int rightX, int y, const char* str, uint16_t color, int scale = 1) {
    drawText(rightX - textWidth(str, scale), y, str, color, scale);
  }

  void drawTextCenter(int centerX, int y, const char* str, uint16_t color, int scale = 1) {
    drawText(centerX - textWidth(str, scale) / 2, y, str, color, scale);
  }

  // --- Crisp Smooth Geometric 7-Segment Digits for Large Temperatures ---
  // Segments: 0=top, 1=top-right, 2=bot-right, 3=bot, 4=bot-left, 5=top-left, 6=mid
  void drawSegDigit(int x, int y, int w, int h, int t, char ch, uint16_t color) {
    static const uint8_t SEG_MAP[11] = {
      0x3F, // 0
      0x06, // 1
      0x5B, // 2
      0x4F, // 3
      0x66, // 4
      0x6D, // 5
      0x7D, // 6
      0x07, // 7
      0x7F, // 8
      0x6F, // 9
      0x40  // '-'
    };
    int idx = -1;
    if (ch >= '0' && ch <= '9') idx = ch - '0';
    else if (ch == '-') idx = 10;
    if (idx < 0) return;

    uint8_t mask = SEG_MAP[idx];
    int halfH = h / 2;
    int r = t / 2;

    if (mask & 0x01) fillRoundRect(x + 1, y, w - 2, t, r, color);                         // top
    if (mask & 0x40) fillRoundRect(x + 1, y + halfH - t / 2, w - 2, t, r, color);         // mid
    if (mask & 0x08) fillRoundRect(x + 1, y + h - t, w - 2, t, r, color);                 // bot
    if (mask & 0x20) fillRoundRect(x, y + 1, t, halfH - 1, r, color);                     // top-left
    if (mask & 0x02) fillRoundRect(x + w - t, y + 1, t, halfH - 1, r, color);             // top-right
    if (mask & 0x10) fillRoundRect(x, y + halfH, t, h - halfH - 1, r, color);             // bot-left
    if (mask & 0x04) fillRoundRect(x + w - t, y + halfH, t, h - halfH - 1, r, color);     // bot-right
  }

  // Returns total drawn width
  int drawSegNumber(int x, int y, int digitW, int digitH, int thick, int spacing,
                    const char* numStr, uint16_t color, char unitChar = 0) {
    int curX = x;
    while (*numStr) {
      char c = *numStr++;
      if (c == ' ') {
        curX += digitW / 2 + spacing;
      } else {
        drawSegDigit(curX, y, digitW, digitH, thick, c, color);
        curX += digitW + spacing;
      }
    }
    if (unitChar) {
      // Degree ring + unit letter ('F' or 'C')
      fillRoundRect(curX, y + 1, 5, 5, 2, color);
      fillRect(curX + 1, y + 2, 3, 3, Theme::CARD);
      drawChar(curX + 7, y + 1, unitChar, color, 1);
      curX += 13;
    }
    return curX - x;
  }

  bool isFlipped() const { return curFlip; }
  bool isBgr() const { return curBgr; }

private:
  SPIClass spi;
  uint16_t* fb = nullptr;
  uint16_t colOffset = 40;
  uint16_t rowOffset = 53;
  bool curFlip = false;
  bool curBgr = true;

  static inline uint16_t swap16(uint16_t c) {
    return (uint16_t)((c >> 8) | (c << 8));
  }

  inline void writeCmd(uint8_t cmd) {
    digitalWrite(PIN_TFT_DC, LOW);
    spi.write(cmd);
  }

  inline void writeData8(uint8_t d) {
    digitalWrite(PIN_TFT_DC, HIGH);
    spi.write(d);
  }

  inline void writeData16(uint16_t d) {
    digitalWrite(PIN_TFT_DC, HIGH);
    spi.write16(d);
  }
};
