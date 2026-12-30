// PixMob IR frames and effects. Protocol: https://github.com/jamesw343/PixMob_IR
//
// Effects only use "Display Single Color" commands (type 0). The two builders at
// "Saved effect" write to the wristband permanently and are only used on request.
// Commands that change groups or repeat settings are left out.
#pragma once
#include <stdint.h>

namespace pixmob {

const uint16_t BIT_US = 694;
const uint8_t MAX_FRAME = 9;
const uint8_t MAX_RUNS = MAX_FRAME * 8;

// onstrt=1, gsten=1: leaves this wristband's own power-on effect enabled.
// On a wristband without one, use 0x00, because 0x11 would enable it.
const uint8_t FLAGS = 0x11;

// Fade-in/hold/fade-out keys. Hold uses 480 ms because gsten may replace it
// with the wristband's global sustain time, which defaults to 480 ms.
const uint8_t T_32_MS = 1;
const uint8_t T_192_MS = 3;
const uint8_t T_480_MS = 4;
const uint8_t T_960_MS = 5;
const uint8_t T_2400_MS = 6;
const uint16_t FADE_TOTAL_MS = 960 + 480 + 960;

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

struct Color { uint8_t r, g, b; };

const Color RED = { 255, 0, 0 }, GREEN = { 0, 255, 0 }, BLUE = { 0, 0, 255 };
const Color WHITE = { 255, 255, 255 }, YELLOW = { 255, 180, 0 }, PURPLE = { 160, 0, 255 };
const Color BLACK = { 0, 0, 0 };

const Color CYCLE[] = { RED, YELLOW, GREEN, BLUE, PURPLE, WHITE };
const uint8_t CYCLE_COUNT = sizeof(CYCLE) / sizeof(CYCLE[0]);

// Position on the color wheel, starting at red: 6 parts of 256.
const uint16_t RAINBOW_SIZE = 1536;

inline Color rainbowColor(uint16_t pos) {
  uint8_t up = pos % 256, down = 255 - up;
  switch (pos / 256) {
    case 0: return { 255, up, 0 };
    case 1: return { down, 255, 0 };
    case 2: return { 0, 255, up };
    case 3: return { 0, down, 255 };
    case 4: return { up, 0, 255 };
    default: return { 255, 0, down };
  }
}

// The protocol has no brightness setting, so colors are scaled instead.
inline Color dim(Color c, uint8_t percent) {
  return { (uint8_t)(c.r * percent / 100), (uint8_t)(c.g * percent / 100), (uint8_t)(c.b * percent / 100) };
}

// PLAIN shows a color briefly. HOLD has no fade-out, which makes the wristband
// keep the color as its background (in RAM only, cleared by a power cycle).
// BLEND is HOLD, but glides over from the previous color. BLEND_FAST glides quicker.
enum Kind : uint8_t { PLAIN, HOLD, BLEND, BLEND_FAST, FADE_IN_OUT };

inline void addChecksum(uint8_t *frame, uint8_t len) {
  uint16_t sum = 0;
  for (uint8_t i = 2; i < len; i++) sum += frame[i];
  frame[1] = ENCODE[(sum >> 2) & 0x3F];
}

// Returns the frame length.
inline uint8_t buildFrame(Color c, Kind kind, uint8_t flags, uint8_t frame[MAX_FRAME]) {
  uint8_t len = kind == PLAIN ? 6 : 9;
  frame[0] = 0x80;
  frame[2] = ENCODE[flags];
  frame[3] = ENCODE[c.g >> 2];
  frame[4] = ENCODE[c.r >> 2];
  frame[5] = ENCODE[c.b >> 2];
  if (kind == HOLD || kind == BLEND || kind == BLEND_FAST) {
    uint8_t glide = kind == BLEND ? T_480_MS : kind == BLEND_FAST ? T_192_MS : 0;
    frame[6] = ENCODE[glide << 3];  // fade in, 100% chance
    frame[7] = ENCODE[T_2400_MS];  // no fade out, hold
    frame[8] = ENCODE[0];          // all groups, no repeat
  } else if (kind == FADE_IN_OUT) {
    frame[6] = ENCODE[T_960_MS << 3];               // fade in, 100% chance
    frame[7] = ENCODE[(T_960_MS << 3) | T_480_MS];  // fade out, hold
    frame[8] = ENCODE[0];                           // all groups, no repeat
  }
  addChecksum(frame, len);
  return len;
}

// Saved effect: the wristband plays this by itself at power-on and whenever it
// has no IR command to show. Saving replaces its previous power-on effect.
const uint8_t SAVED_BRIGHTNESS = 20;

struct SavedRainbow { uint8_t colors, glide, hold; };  // up to 16 colors, time keys

const SavedRainbow SAVED[] = {
  { 6, T_480_MS, T_480_MS },  // slow
  { 6, T_192_MS, T_192_MS },  // medium
  { 10, T_192_MS, T_32_MS },  // fast
};
const uint8_t SAVED_COUNT = sizeof(SAVED) / sizeof(SAVED[0]);

// Stores one of the colors, without showing it.
inline uint8_t buildSaveColor(const SavedRainbow &s, uint8_t slot, uint8_t frame[MAX_FRAME]) {
  Color c = dim(rainbowColor((uint32_t)slot * RAINBOW_SIZE / s.colors), SAVED_BRIGHTNESS);
  frame[0] = 0x80;
  frame[2] = ENCODE[0x0F];  // "Set Color"
  frame[3] = ENCODE[c.g >> 2];
  frame[4] = ENCODE[c.r >> 2];
  frame[5] = ENCODE[c.b >> 2];
  frame[6] = ENCODE[0x20 | slot];
  frame[7] = ENCODE[0];
  frame[8] = ENCODE[0];     // all groups
  addChecksum(frame, 9);
  return 9;
}

// Plays the stored colors in order at power-on, gliding from one to the next.
inline uint8_t buildSaveConfig(const SavedRainbow &s, uint8_t frame[MAX_FRAME]) {
  const uint8_t last = s.colors - 1;
  frame[0] = 0x80;
  frame[2] = ENCODE[0x13];                           // "Set Config", saved
  frame[3] = ENCODE[(last & 3) << 4];                // from slot 0
  frame[4] = ENCODE[(s.glide << 3) | (last >> 2)];  // glide time, in order
  frame[5] = ENCODE[s.hold];                         // no fade-out, so colors blend
  addChecksum(frame, 6);
  return 6;
}

// Alternating on/off durations, starting with "on", least significant bit first.
inline uint8_t frameToRuns(const uint8_t *frame, uint8_t len, uint16_t runs[MAX_RUNS]) {
  uint8_t count = 0;
  bool level = false;
  for (uint8_t i = 0; i < len * 8; i++) {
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

enum Mode : uint8_t { IDLE, SOLID, FLASH, FADE, COLOR_CYCLE };

// Non-blocking: call update() often. It calls the send function when a frame is due.
class Controller {
public:
  typedef void (*SendFn)(Color c, Kind kind);
  explicit Controller(SendFn fn) : send(fn) {}

  // With useRainbow, solid, flash and fade ignore c and move through the rainbow.
  void set(Mode m, Color c, uint32_t now, bool useRainbow = false) {
    mode = m;
    color = c;
    rainbow = useRainbow;
    rainbowStart = 0;
    rainbowSince = now;
    started = now;
    first = true;
  }

  // Seconds for one trip through the rainbow. Carries on from the current color.
  void setRainbowSeconds(uint8_t seconds, uint32_t now) {
    rainbowStart = rainbowPosition(now);
    rainbowSince = now;
    rainbowSeconds = seconds;
  }

  uint8_t getRainbowSeconds() const { return rainbowSeconds; }

  // Applies to every effect from the next command sent.
  void setBrightness(uint8_t percent) { brightness = percent; }
  uint8_t getBrightness() const { return brightness; }

  void update(uint32_t now) {
    if (mode == IDLE) return;
    uint32_t t = now - started;
    // HOLD leaves its color behind as the background, so fading
    // starts by holding black.
    bool clearing = mode == FADE && t < CLEAR_MS;

    Color c = color;
    Kind kind = HOLD;
    uint32_t step = 0;
    if (clearing) {
      c = BLACK;
    } else if (mode == FLASH) {
      step = t / FLASH_MS;
      if (step & 1) c = BLACK;
    } else if (mode == COLOR_CYCLE) {
      step = t / CYCLE_MS;
      c = CYCLE[step % CYCLE_COUNT];
    } else if (mode == FADE) {
      kind = FADE_IN_OUT;
      step = 1 + (t - CLEAR_MS) / FADE_TOTAL_MS;
    } else if (rainbow) {
      bool fast = rainbowSeconds < FAST_BELOW_S;
      kind = fast ? BLEND_FAST : BLEND;
      step = t / (fast ? BLEND_FAST_MS : BLEND_MS);
    }

    if (first || step != lastStep) {
      sentInStep = 0;
      rainbowStep = rainbowColor(rainbowPosition(now));
    } else if (kind == BLEND || kind == BLEND_FAST) {
      return;  // sent once per step, because a second copy would restart the glide
    } else if (sentInStep < 2) {
      if (now - lastSent < REPEAT_MS) return;  // second copy, in case one is missed
    } else if (kind == FADE_IN_OUT || now - lastSent < RESEND_MS) {
      return;
    }
    first = false;
    lastStep = step;
    lastSent = now;
    sentInStep++;
    bool lit = !clearing && !(mode == FLASH && (step & 1));
    if (rainbow && lit && mode != COLOR_CYCLE) c = rainbowStep;
    send(dim(c, brightness), kind);
  }

  static const uint16_t RESEND_MS = 400;
  static const uint16_t REPEAT_MS = 100;
  static const uint16_t CLEAR_MS = 200;
  static const uint16_t BLEND_MS = 500;  // just over the 480 ms glide
  static const uint16_t BLEND_FAST_MS = 200;  // just over the 192 ms glide
  static const uint8_t FAST_BELOW_S = 6;
  static const uint16_t FLASH_MS = 500;
  static const uint16_t CYCLE_MS = 1000;

private:
  uint16_t rainbowPosition(uint32_t now) const {
    // Flash and fade show too few colors per second for the fast speeds: a
    // 1 second loop would flash the same color every time.
    uint32_t seconds = rainbowSeconds;
    if (mode != SOLID && seconds < FAST_BELOW_S) seconds = FAST_BELOW_S;
    uint64_t moved = (uint64_t)(now - rainbowSince) * RAINBOW_SIZE / (seconds * 1000);
    return (rainbowStart + moved) % RAINBOW_SIZE;
  }

  SendFn send;
  Mode mode = IDLE;
  Color color = { 0, 0, 0 };
  uint32_t started = 0, lastSent = 0, lastStep = 0;
  uint8_t sentInStep = 0;
  bool first = false;
  bool rainbow = false;
  uint8_t brightness = 100;
  uint8_t rainbowSeconds = 24;
  uint16_t rainbowStart = 0;
  uint32_t rainbowSince = 0;
  Color rainbowStep = { 0, 0, 0 };  // one color per step, so repeats match
};

}  // namespace pixmob
