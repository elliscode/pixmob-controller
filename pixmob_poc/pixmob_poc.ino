/*
 * PixMob proof of concept: Arduino Uno R4 WiFi + Seeed Grove Infrared Emitter
 *
 * Cycles red, green, blue, white, off. Serial Monitor: 115200 baud.
 *
 * Wiring:  red -> 5V   black -> GND   yellow -> D3   white (if present) -> unused
 *
 * Only the plain 6-byte "Display Single Color" command is ever sent.
 *
 * Protocol:  https://github.com/jamesw343/PixMob_IR (docs/ir_protocol.md)
 * IR timing: https://github.com/danielweidman/pixmob-ir-reverse-engineering
 */

#define DISABLE_CODE_FOR_RECEIVER  // send only
#include <IRremote.hpp>

const uint8_t IR_PIN = 3;
const uint8_t CARRIER_KHZ = 38;
const uint16_t BIT_US = 694;           // length of one bit on air

// The wristband holds a color for roughly half a second, so resending faster than that
// keeps it lit. Repeats also help wake a sleeping wristband.
const uint16_t RESEND_MS = 250;
const uint16_t COLOR_MS = 3000;

const uint8_t FRAME_BYTES = 6;
const uint8_t MAX_RUNS = FRAME_BYTES * 8;

// 6-bit value -> 8-bit on-air byte (table from jamesw343/PixMob_IR)
const uint8_t ENCODE[64] = {
  0x21, 0x32, 0x54, 0x65, 0xa9, 0x9a, 0x6d, 0x29,
  0x56, 0x92, 0xa1, 0xb4, 0xb2, 0x84, 0x66, 0x2a,
  0x4c, 0x6a, 0xa6, 0x95, 0x62, 0x51, 0x42, 0x24,
  0x35, 0x46, 0x8a, 0xac, 0x8c, 0x6c, 0x2c, 0x4a,
  0x59, 0x86, 0xa4, 0xa2, 0x91, 0x64, 0x55, 0x44,
  0x22, 0x31, 0xb1, 0x52, 0x85, 0x96, 0xa5, 0x69,
  0x5a, 0x2d, 0x4d, 0x89, 0x45, 0x34, 0x61, 0x25,
  0x36, 0xad, 0x94, 0xaa, 0x8d, 0x49, 0x99, 0x26,
};

struct Color {
  const char *name;
  uint8_t r, g, b;
};

const Color COLORS[] = {
  { "RED",   255, 0,   0   },
  { "GREEN", 0,   255, 0   },
  { "BLUE",  0,   0,   255 },
  { "WHITE", 255, 255, 255 },
  { "OFF",   0,   0,   0   },
};
const uint8_t COLOR_COUNT = sizeof(COLORS) / sizeof(COLORS[0]);

// Flag values for the single color command.
// This wristband blinks blue by itself at power-on. PLAIN would disable that
// built-in effect; KEEP_POWER_ON_EFFECT (onstrt=1, gsten=1) leaves it enabled.
// Only use the latter on wristbands that already have a power-on effect,
// because it would enable the effect on others.
const uint8_t FLAGS_PLAIN = 0x00;
const uint8_t FLAGS_KEEP_POWER_ON_EFFECT = 0x11;

// Note the order on air: green, red, blue.
void buildFrame(uint8_t flags, uint8_t r, uint8_t g, uint8_t b, uint8_t frame[FRAME_BYTES]) {
  frame[0] = 0x80;             // fixed start byte, not encoded
  frame[2] = ENCODE[flags];
  frame[3] = ENCODE[g >> 2];
  frame[4] = ENCODE[r >> 2];
  frame[5] = ENCODE[b >> 2];
  uint16_t sum = frame[2] + frame[3] + frame[4] + frame[5];
  frame[1] = ENCODE[(sum >> 2) & 0x3F];
}

// Turns a frame into alternating on/off durations, starting with "on".
// Bits go least significant first; leading and trailing zeros are dropped.
uint8_t frameToRuns(const uint8_t frame[FRAME_BYTES], uint16_t runs[MAX_RUNS]) {
  uint8_t count = 0;
  bool level = false;
  for (uint8_t i = 0; i < FRAME_BYTES * 8; i++) {
    bool bit = (frame[i / 8] >> (i % 8)) & 1;
    if (count == 0 && !bit) continue;
    if (count == 0 || bit != level) {
      runs[count++] = 0;
      level = bit;
    }
    runs[count - 1] += BIT_US;
  }
  if (count > 0 && !level) count--;
  return count;
}

void sendColor(uint8_t r, uint8_t g, uint8_t b) {
  uint8_t frame[FRAME_BYTES];
  uint16_t runs[MAX_RUNS];
  buildFrame(FLAGS_KEEP_POWER_ON_EFFECT, r, g, b, frame);
  uint8_t count = frameToRuns(frame, runs);
  digitalWrite(LED_BUILTIN, HIGH);
  IrSender.sendRaw(runs, count, CARRIER_KHZ);
  digitalWrite(LED_BUILTIN, LOW);
}

void printFrame(const uint8_t frame[FRAME_BYTES]) {
  for (uint8_t i = 0; i < FRAME_BYTES; i++) {
    if (frame[i] < 0x10) Serial.print('0');
    Serial.print(frame[i], HEX);
    Serial.print(' ');
  }
  Serial.println();
}

// Checks the encoder against one published frame from each source repository.
bool selfTest() {
  const uint8_t docExample[FRAME_BYTES] = { 0x80, 0x5a, 0x21, 0x26, 0x21, 0x5a };
  const uint8_t communityRed[FRAME_BYTES] = { 0x80, 0x29, 0x21, 0x56, 0x86, 0x21 };
  uint8_t frame[FRAME_BYTES];
  buildFrame(FLAGS_PLAIN, 0, 252, 192, frame);
  bool ok = memcmp(frame, docExample, FRAME_BYTES) == 0;
  buildFrame(FLAGS_PLAIN, 0x84, 0x20, 0, frame);
  return ok && memcmp(frame, communityRed, FRAME_BYTES) == 0;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  delay(2000);  // time for USB serial; does not require a computer

  Serial.println("PixMob proof of concept");
  if (!selfTest()) {
    Serial.println("Encoder self-test FAILED, not transmitting");
    while (true) delay(1000);
  }
  Serial.println("Encoder self-test passed");
  IrSender.begin(IR_PIN);
}

void loop() {
  for (uint8_t i = 0; i < COLOR_COUNT; i++) {
    const Color &c = COLORS[i];
    uint8_t frame[FRAME_BYTES];
    buildFrame(FLAGS_KEEP_POWER_ON_EFFECT, c.r, c.g, c.b, frame);
    Serial.print(c.name);
    Serial.print(": ");
    printFrame(frame);

    uint32_t start = millis();
    while (millis() - start < COLOR_MS) {
      uint32_t sent = millis();
      sendColor(c.r, c.g, c.b);
      while (millis() - sent < RESEND_MS) delay(1);
    }
  }
}
