// ESP32 WiFi clock on a TM1637 4-digit display (HW-069)
//
// Wiring:
//   HW-069 CLK -> GPIO 18
//   HW-069 DIO -> GPIO 19
//   HW-069 VCC -> 3V3
//   HW-069 GND -> GND
//
// Time comes from NTP. The timezone offset is detected automatically from
// your public IP (ip-api.com) and refreshed every few hours, so DST is handled.

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <TM1637Display.h>
#include <time.h>
#include "secrets.h"  // WiFi credentials (not in git, see secrets.example.h)

// ---------- settings ----------
const char *WIFI_SSID = WIFI_SSID_VALUE;
const char *WIFI_PASS = WIFI_PASS_VALUE;

const int PIN_CLK = 18;
const int PIN_DIO = 19;

const bool USE_24H = true;

// Display orientation (for projecting through a lens):
//   FLIP_NONE      - normal
//   FLIP_ROTATE180 - straight through a lens (image comes out upside down)
//   FLIP_MIRROR_LR - mirrored left/right (e.g. lens + one mirror)
//   FLIP_MIRROR_UD - mirrored top/bottom
enum FlipMode { FLIP_NONE, FLIP_ROTATE180, FLIP_MIRROR_LR, FLIP_MIRROR_UD };
const FlipMode FLIP = FLIP_MIRROR_LR;
const uint8_t BRIGHTNESS = 7;                 // 0..7
long fallbackOffsetSec = 0;                   // used if auto-detect fails (e.g. 2*3600 for UTC+2)
const unsigned long TZ_REFRESH_MS = 6UL * 3600UL * 1000UL;
// ------------------------------

TM1637Display display(PIN_CLK, PIN_DIO);

const uint8_t SEG_CONN[] = {SEG_A | SEG_D | SEG_E | SEG_F,          // C
                            SEG_C | SEG_D | SEG_E | SEG_G,          // o
                            SEG_C | SEG_E | SEG_G,                  // n
                            SEG_C | SEG_E | SEG_G};                 // n
const uint8_t SEG_DASH[] = {SEG_G, SEG_G, SEG_G, SEG_G};

// Swap two segment bits in a digit pattern.
uint8_t swapBits(uint8_t s, uint8_t a, uint8_t b) {
  bool hasA = s & a, hasB = s & b;
  s &= ~(a | b);
  if (hasA) s |= b;
  if (hasB) s |= a;
  return s;
}

// Show 4 digit patterns with the configured flip. Colon is handled separately
// because it lives on digit 2's 0x80 bit and must stay there.
void showFlipped(uint8_t segs[4], bool colon) {
  uint8_t out[4];
  for (int i = 0; i < 4; i++) {
    uint8_t s = segs[i] & 0x7F;
    int pos = i;
    switch (FLIP) {
      case FLIP_ROTATE180:  // upside down: A<->D, B<->E, C<->F, reverse order
        s = swapBits(swapBits(swapBits(s, SEG_A, SEG_D), SEG_B, SEG_E), SEG_C, SEG_F);
        pos = 3 - i;
        break;
      case FLIP_MIRROR_LR:  // left/right: B<->F, C<->E, reverse order
        s = swapBits(swapBits(s, SEG_B, SEG_F), SEG_C, SEG_E);
        pos = 3 - i;
        break;
      case FLIP_MIRROR_UD:  // top/bottom: A<->D, B<->C, F<->E
        s = swapBits(swapBits(swapBits(s, SEG_A, SEG_D), SEG_B, SEG_C), SEG_F, SEG_E);
        break;
      default:
        break;
    }
    out[pos] = s;
  }
  if (colon) out[1] |= 0x80;
  display.setSegments(out);
}

unsigned long lastTzFetch = 0;
bool tzOk = false;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  uint8_t conn[4];
  memcpy(conn, SEG_CONN, 4);
  showFlipped(conn, false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nConnected, IP: %s\n", WiFi.localIP().toString().c_str());
}

// Returns true and sets offsetSec on success.
bool fetchUtcOffset(long &offsetSec) {
  HTTPClient http;
  http.begin("http://ip-api.com/json/?fields=status,timezone,offset");
  int code = http.GET();
  if (code != 200) {
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();
  Serial.println("Timezone info: " + body);

  if (body.indexOf("\"success\"") < 0) return false;
  int i = body.indexOf("\"offset\":");
  if (i < 0) return false;
  offsetSec = body.substring(i + 9).toInt();
  return true;
}

void applyTimezone() {
  long offset = fallbackOffsetSec;
  tzOk = fetchUtcOffset(offset);
  if (tzOk) fallbackOffsetSec = offset;  // remember last good value
  configTime(offset, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
  lastTzFetch = millis();
  Serial.printf("UTC offset: %ld s (%s)\n", offset, tzOk ? "auto" : "fallback");
}

void setup() {
  Serial.begin(115200);
  display.setBrightness(BRIGHTNESS);
  display.setSegments(SEG_DASH);

  connectWiFi();
  applyTimezone();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();

  unsigned long retry = tzOk ? TZ_REFRESH_MS : 60000UL;
  if (millis() - lastTzFetch > retry) applyTimezone();

  struct tm t;
  if (!getLocalTime(&t, 100)) {
    display.setSegments(SEG_DASH);
    delay(500);
    return;
  }

  int hour = t.tm_hour;
  if (!USE_24H) {
    hour %= 12;
    if (hour == 0) hour = 12;
  }

  bool colon = (t.tm_sec % 2) == 0;  // blink once per second
  uint8_t segs[4] = {
      (USE_24H || hour >= 10) ? display.encodeDigit(hour / 10) : (uint8_t)0,
      display.encodeDigit(hour % 10),
      display.encodeDigit(t.tm_min / 10),
      display.encodeDigit(t.tm_min % 10)};
  showFlipped(segs, colon);

  delay(200);
}
