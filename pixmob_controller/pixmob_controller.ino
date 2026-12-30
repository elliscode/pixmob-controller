/*
 * Standalone PixMob controller: Uno R4 WiFi + Seeed Grove Infrared Emitter
 * Wiring: red -> 5V, black -> GND, yellow -> D3
 *
 * Control it from a phone browser. The address repeats on the LED matrix
 * until the page is opened, and in Serial Monitor (115200 baud). On the Arduino's own network it is http://192.168.4.1
 * Wi-Fi settings: copy arduino_secrets.example.h to arduino_secrets.h.
 *
 * The page's buttons and Serial Monitor use the same keys:
 *   r g b w y p  pick a color      n  rainbow (works like a color)
 *   o  off (keeps the wristband dark)
 *   s solid   f flash   d slow fade   c color cycle
 *   a demo    x stop sending (wristband returns to its own effect)
 *   1 2 3  save a slow, medium or fast dim rainbow as the wristband's own effect
 *   i  show the address on the LED matrix again
 */
#define DISABLE_CODE_FOR_RECEIVER
#include <IRremote.hpp>
#include <WiFiS3.h>
#include <EEPROM.h>
#include "arduino_secrets.h"
#include "display.h"
#include "pixmob.h"
#include "web.h"

using namespace pixmob;

const uint8_t IR_PIN = 3;
const uint32_t DEMO_MS = 8000;

void transmitFrame(const uint8_t *frame, uint8_t len) {
  uint16_t runs[MAX_RUNS];
  uint8_t count = frameToRuns(frame, len, runs);
  digitalWrite(LED_BUILTIN, HIGH);
  IrSender.sendRaw(runs, count, 38);
  digitalWrite(LED_BUILTIN, LOW);
}

void transmit(Color c, Kind kind) {
  uint8_t frame[MAX_FRAME];
  uint8_t len = buildFrame(c, kind, FLAGS, frame);
  transmitFrame(frame, len);
}

struct DemoStep { const char *name; Mode mode; Color color; };
const DemoStep DEMO[] = {
  { "solid purple", SOLID, PURPLE },
  { "flash red", FLASH, RED },
  { "slow fade green", FADE, GREEN },
  { "color cycle", COLOR_CYCLE, WHITE },
  { "off", SOLID, BLACK },
};
const uint8_t DEMO_COUNT = sizeof(DEMO) / sizeof(DEMO[0]);

Controller controller(transmit);
bool demo = false;
bool savePending = false;
bool ownEffectPending = false;
uint8_t savedIndex = 1;  // which entry of SAVED the wristband has, kept in EEPROM
uint8_t demoStep = 0;
uint32_t demoStarted = 0;
Mode mode = SOLID;
Color color = RED;

// Keys whose buttons the page highlights, e.g. "fr" for flashing red.
char activeState[3] = "x";
char modeKey = 's';
char colorKey = 'r';

const uint16_t REQUEST_TIMEOUT_MS = 500;
const uint32_t WIFI_CHECK_MS = 15000;
WiFiServer server(80);
bool ownNetwork = false;
uint32_t lastWifiCheck = 0;

void startDemoStep(uint8_t step) {
  demoStep = step;
  demoStarted = millis();
  controller.set(DEMO[step].mode, DEMO[step].color, demoStarted);
  Serial.print("Demo: ");
  Serial.println(DEMO[step].name);
}

void handleKey(char key) {
  switch (key) {
    case 'r': color = RED; break;
    case 'g': color = GREEN; break;
    case 'b': color = BLUE; break;
    case 'w': color = WHITE; break;
    case 'y': color = YELLOW; break;
    case 'p': color = PURPLE; break;
    case 'n': break;
    case 's': mode = SOLID; break;
    case 'f': mode = FLASH; break;
    case 'd': mode = FADE; break;
    case 'c': mode = COLOR_CYCLE; break;
    case '1':
    case '2':
    case '3':
    case 'o':
    case 'x':
      demo = false;
      mode = SOLID;
      modeKey = 's';
      activeState[0] = key;
      activeState[1] = 0;
      controller.set(key == 'o' ? SOLID : IDLE, BLACK, millis());
      savePending = key >= '1' && key <= '3';
      if (savePending) {
        savedIndex = key - '1';
        EEPROM.update(0, savedIndex);
      }
      ownEffectPending = key == 'x' || savePending;
      Serial.println(key == 'o' ? "Off" : savePending ? "Saving rainbow..." : "Wristband's own effect");
      return;
    case 'a': savePending = ownEffectPending = false; demo = true; strcpy(activeState, "a"); startDemoStep(0); return;
    default: return;
  }
  // Picking a color during the color cycle switches back to solid.
  if (mode == COLOR_CYCLE && key != 'c') mode = SOLID;
  if (strchr("rgbwypn", key)) colorKey = key;
  modeKey = mode == FLASH ? 'f' : mode == FADE ? 'd' : mode == COLOR_CYCLE ? 'c' : 's';
  activeState[0] = modeKey;
  activeState[1] = mode == COLOR_CYCLE ? 0 : colorKey;
  activeState[2] = 0;
  demo = false;
  savePending = ownEffectPending = false;
  controller.set(mode, color, millis(), colorKey == 'n');
  Serial.print("Key: ");
  Serial.println(key);
}

// Starts the wristband's own effect, first storing its colors if asked to (about
// 7 seconds, blocking). Color commands stop the own effect, and only the config
// command starts it again, so nothing may be sent after that. Everything is
// repeated, because the wristband cannot confirm what it received.
void playOwnEffect(const SavedRainbow &saved, bool storeColors) {
  const uint16_t GAP_MS = 150;
  uint8_t frame[MAX_FRAME];
  for (uint8_t i = 0; i < 4; i++) {  // wake it up and clear the held color
    transmit(BLACK, i < 2 ? HOLD : PLAIN);
    delay(GAP_MS);
  }
  for (uint8_t pass = 0; storeColors && pass < 3; pass++) {
    for (uint8_t slot = 0; slot < saved.colors; slot++) {
      uint8_t len = buildSaveColor(saved, slot, frame);
      transmitFrame(frame, len);
      delay(GAP_MS);
    }
  }
  for (uint8_t i = 0; i < 3; i++) {
    uint8_t len = buildSaveConfig(saved, frame);
    transmitFrame(frame, len);
    delay(GAP_MS);
  }
  strcpy(activeState, "x");
  Serial.println("Own effect started");
}

// Keeps effects and the display running while the web code waits.
void runEffects() {
  display::tick();
  if (demo && millis() - demoStarted >= DEMO_MS) startDemoStep((demoStep + 1) % DEMO_COUNT);
  controller.update(millis());
}

bool joinHomeWifi() {
  return WiFi.begin(HOME_WIFI_NAME, HOME_WIFI_PASSWORD) == WL_CONNECTED;
}

void printAddress() {
  Serial.print(ownNetwork ? "Own network ready: " : "Home Wi-Fi connected: ");
  Serial.print(ownNetwork ? OWN_WIFI_NAME : HOME_WIFI_NAME);
  Serial.print(", open http://");
  Serial.println(WiFi.localIP());
  display::showText(WiFi.localIP().toString().c_str());
}

void startNetwork() {
  display::showBusy();
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println("Wi-Fi module not responding; serial keys still work");
    display::clear();
    return;
  }
  Serial.print("Wi-Fi firmware ");
  Serial.println(WiFi.firmwareVersion());

  bool joined = false;
  if (strlen(HOME_WIFI_NAME) > 0) {
    WiFi.setHostname("pixmob");
    for (uint8_t i = 0; i < 3 && !joined; i++) {
      Serial.println("Joining home Wi-Fi...");
      joined = joinHomeWifi();
    }
    // The address can arrive slightly after the connection.
    uint32_t start = millis();
    while (joined && WiFi.localIP() == IPAddress(0, 0, 0, 0) && millis() - start < 10000) delay(200);
  }
  if (!joined) {
    ownNetwork = true;
    if (WiFi.beginAP(OWN_WIFI_NAME, OWN_WIFI_PASSWORD) != WL_AP_LISTENING) {
      Serial.println("Could not start the Wi-Fi network; serial keys still work");
      display::clear();
      return;
    }
    delay(2000);
  }
  server.begin();
  printAddress();
}

void keepWifiConnected() {
  if (ownNetwork || strlen(HOME_WIFI_NAME) == 0) return;
  if (millis() - lastWifiCheck < WIFI_CHECK_MS) return;
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Home Wi-Fi lost, reconnecting...");
    if (joinHomeWifi()) {
      server.begin();
      printAddress();
    }
  }
  lastWifiCheck = millis();
}

void reply(WiFiClient &client, const char *status, const char *type, const char *body) {
  size_t length = strlen(body);
  char head[160];
  int headLength = snprintf(head, sizeof(head),
    "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\n"
    "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
    status, type, (unsigned)length);
  client.write((const uint8_t *)head, headLength);
  for (size_t sent = 0; sent < length;) {
    size_t chunk = min(length - sent, (size_t)512);
    if (client.write((const uint8_t *)body + sent, chunk) == 0) return;
    sent += chunk;
    runEffects();
  }
}

void handleWeb() {
  WiFiClient client = server.available();
  if (!client) return;

  // Only the first line matters; the rest is read until the blank line.
  char line[32] = "";
  uint8_t lineLength = 0;
  bool firstLine = true, complete = false;
  uint8_t newlines = 0;
  uint32_t start = millis();
  while (!complete && millis() - start < REQUEST_TIMEOUT_MS) {
    runEffects();
    while (!complete && client.available() && millis() - start < REQUEST_TIMEOUT_MS) {
      int c = client.read();
      if (c < 0) break;
      if (c == '\n') {
        firstLine = false;
        complete = ++newlines == 2;
      } else if (c != '\r') {
        newlines = 0;
        if (firstLine && lineLength < sizeof(line) - 1) {
          line[lineLength++] = c;
          line[lineLength] = 0;
        }
      }
    }
  }
  if (complete) {
    display::finish();
    char key = 0;
    uint8_t value = 0;
    Route route = parseRequest(line, key, value);
    if (route == ROUTE_KEY) handleKey(key);
    if (route == ROUTE_SPEED) controller.setRainbowSeconds(value, millis());
    if (route == ROUTE_BRIGHTNESS) controller.setBrightness(value);
    runEffects();

    // Active keys, rainbow speed and brightness, e.g. "sn 24 100" for a solid rainbow.
    char state[16];
    snprintf(state, sizeof(state), "%s %u %u", activeState, controller.getRainbowSeconds(),
             controller.getBrightness());
    switch (route) {
      case ROUTE_PAGE: reply(client, "200 OK", "text/html; charset=utf-8", PAGE); break;
      case ROUTE_NONE: reply(client, "404 Not Found", "text/plain", "Not found"); break;
      default: reply(client, "200 OK", "text/plain", state);
    }
  }
  client.stop();
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  delay(1500);
  IrSender.begin(IR_PIN);
  display::begin();
  uint8_t stored = EEPROM.read(0);
  if (stored < SAVED_COUNT) savedIndex = stored;  // 255 when never set
  startNetwork();
}

void loop() {
  while (Serial.available()) {
    char key = Serial.read();
    if (key == 'i') printAddress();
    else handleKey(key);
  }
  runEffects();
  handleWeb();
  if (ownEffectPending) {  // after the web reply has gone out
    bool store = savePending;
    savePending = ownEffectPending = false;
    playOwnEffect(SAVED[savedIndex], store);
  }
  keepWifiConnected();
}
