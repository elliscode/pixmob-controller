// Shows the IP address on the 12x8 LED matrix. From kaios-apple-tv-remote.
//
// Two characters at a time, with a progress bar on the bottom row that shows
// which part of the address you are looking at.
#pragma once
#include "Arduino_LED_Matrix.h"

namespace display {

const uint8_t ROWS = 8, COLS = 12;
const uint16_t PAGE_MS = 1200;

// 5x7 glyphs, one byte per row, bit 4 = leftmost column. 0-9, then '.'.
const uint8_t GLYPHS[11][7] = {
  {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110},  // 0
  {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},  // 1
  {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111},  // 2
  {0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110},  // 3
  {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},  // 4
  {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110},  // 5
  {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110},  // 6
  {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},  // 7
  {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110},  // 8
  {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100},  // 9
  {0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b01100, 0b01100},  // .
};

ArduinoLEDMatrix matrix;
uint8_t frame[ROWS][COLS];
char text[24];  // empty = nothing showing
uint8_t page = 0;
uint32_t pageAt = 0;
uint8_t passesLeft = 0;  // 0 = repeat until told to finish

void render() { matrix.renderBitmap(frame, ROWS, COLS); }

void drawGlyph(char c, uint8_t col) {
  int g = c == '.' ? 10 : (c >= '0' && c <= '9' ? c - '0' : -1);
  if (g < 0) return;
  for (uint8_t r = 0; r < 7; r++)
    for (uint8_t x = 0; x < 5; x++)
      frame[r][col + x] = (GLYPHS[g][r] >> (4 - x)) & 1;
}

uint8_t pageCount() { return (strlen(text) + 1) / 2; }

void drawPage() {
  memset(frame, 0, sizeof frame);
  size_t i = page * 2;
  drawGlyph(text[i], 0);
  if (text[i + 1]) drawGlyph(text[i + 1], 7);
  uint8_t n = pageCount();
  uint8_t from = page * COLS / n, to = (page + 1) * COLS / n;  // [from, to)
  if (to - from > 1) to--;  // leave a gap between segments
  for (uint8_t x = from; x < to; x++) frame[7][x] = 1;
  render();
}

void clear() {
  text[0] = 0;
  memset(frame, 0, sizeof frame);
  render();
}

// A dot in the middle, shown while joining Wi-Fi.
void showBusy() {
  clear();
  for (uint8_t r = 3; r < 5; r++)
    for (uint8_t c = 5; c < 7; c++) frame[r][c] = 1;
  render();
}

void begin() { matrix.begin(); }

// Repeats s (digits and dots) until finish() or clear().
void showText(const char *s) {
  strncpy(text, s, sizeof text - 1);
  text[sizeof text - 1] = 0;
  page = 0;
  passesLeft = 0;
  pageAt = millis();
  drawPage();
}

// Completes the current pass, shows the whole text once more, then goes blank.
void finish() {
  if (passesLeft == 0) passesLeft = 2;
}

// Call often.
void tick() {
  if (!text[0] || millis() - pageAt < PAGE_MS) return;
  pageAt = millis();
  page = (page + 1) % pageCount();
  if (page == 0 && passesLeft > 0 && --passesLeft == 0) {
    clear();
    return;
  }
  drawPage();
}

}  // namespace display
