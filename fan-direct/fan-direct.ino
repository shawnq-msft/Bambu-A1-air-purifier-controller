#include <Arduino.h>
#include "EncoderLogic.h"
#include "FanDuty.h"
#include "Follow.h"
#include "Gesture.h"
#include "PrinterNet.h"
#include <Preferences.h>
Follow follow;
Gesture gesture;
Preferences fanPrefs;
uint32_t lastSpeedEdit=0,lastReportAt=0;
bool speedDirty=false,detailPage=false,haveReport=false;
bool recentReport(){return haveReport && netOnline() && uint32_t(millis()-lastReportAt)<90000;}
#include <driver/ledc.h>
#include <driver/gpio.h>
#if !CONFIG_IDF_TARGET_ESP32C3
#error This direct-drive build targets ESP32-C3 only
#endif
constexpr gpio_num_t fanPin = GPIO_NUM_0;
constexpr auto speedMode = LEDC_LOW_SPEED_MODE;
constexpr auto fanChannel = LEDC_CHANNEL_0;
int fanPercent = 0;
void setupFan() {
  ledc_timer_config_t t = {};
  t.speed_mode = speedMode; t.timer_num = LEDC_TIMER_0;
  t.duty_resolution = LEDC_TIMER_8_BIT; t.freq_hz = 25000; t.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t c = {};
  c.speed_mode = speedMode; c.channel = fanChannel; c.timer_sel = LEDC_TIMER_0;
  c.gpio_num = fanPin; c.duty = 0; // attach initially LOW, never request push-pull HIGH
  ESP_ERROR_CHECK(ledc_channel_config(&c));
  ESP_ERROR_CHECK(gpio_set_direction(fanPin, GPIO_MODE_OUTPUT_OD));
  ESP_ERROR_CHECK(gpio_set_pull_mode(fanPin, GPIO_FLOATING));
}
void setFan(int p) {
  const int ticks = fanTicks(p);
  if (ticks == 0 || ticks == 256) {
    ESP_ERROR_CHECK(ledc_stop(speedMode, fanChannel, ticks == 256 ? 1 : 0));
  } else {
    ESP_ERROR_CHECK(ledc_set_duty(speedMode, fanChannel, ticks));
    ESP_ERROR_CHECK(ledc_update_duty(speedMode, fanChannel));
  }
  fanPercent = fanBound(p);
}

// 0 = serial only; 1 = live OLED; 2 = OLED calibration frame; 3 = I2C scan only.
#ifndef ENCODER_OLED_MODE
#define ENCODER_OLED_MODE 1
#endif
#if ENCODER_OLED_MODE < 0 || ENCODER_OLED_MODE > 3
#error "Set ENCODER_OLED_MODE to 0, 1, 2 or 3."
#endif
#if ENCODER_OLED_MODE != 0
#include <Wire.h>
#endif

constexpr int kPinA = 4, kPinB = 7, kPinSwitch = 3;
constexpr uint8_t kEdgesPerClick = 4;  // Set to 2 if two mechanical clicks give one event.
constexpr bool kReverse = false;      // Set true if physical CW currently prints CCW.
constexpr uint32_t kDebounceMs = 25;
static_assert(kEdgesPerClick == 2 || kEdgesPerClick == 4, "Choose 2 or 4 edges.");

Quadrature quadrature(kEdgesPerClick, kReverse);
DebouncedPress button(kDebounceMs);
long long net = 0;
unsigned long long cw = 0, ccw = 0, presses = 0;
const char *oledStatus = "OFF";

uint8_t readAB() {
  return (uint8_t(digitalRead(kPinA) == HIGH) << 1) | (digitalRead(kPinB) == HIGH);
}

void printState(const char *event) {
  Serial.printf("PWM=%d%% ",fanPercent);
  Serial.printf("%s count=%lld CW=%llu CCW=%llu press=%llu OLED=%s\n",
                event, net, cw, ccw, presses, oledStatus);
}

#if ENCODER_OLED_MODE != 0
// Enable only after verifying these pins belong to the existing board display.
constexpr int kSda = 5, kScl = 6;
constexpr uint32_t kBusHz = 400000;
static_assert(kSda != kScl && kSda != kPinA && kSda != kPinB && kSda != kPinSwitch &&
              kScl != kPinA && kScl != kPinB && kScl != kPinSwitch, "GPIO conflict");
bool ack[0x78] = {};
bool scanned = false;

void printI2c() {
  if (!scanned) return;
  Serial.print("I2C ACK:");
  bool any = false;
  for (uint8_t a = 0x08; a <= 0x77; ++a) {
    if (ack[a]) { Serial.printf(" 0x%02X", unsigned(a)); any = true; }
  }
  if (!any) Serial.print(" none");
  Serial.println();
}

bool startI2c() {
  if (!Wire.begin(kSda, kScl, kBusHz)) {
    oledStatus = "I2C_START_FAIL";
    return false;
  }
  Wire.setTimeOut(10);
  for (uint8_t a = 0x08; a <= 0x77; ++a) {
    Wire.beginTransmission(a);
    ack[a] = Wire.endTransmission() == 0;
  }
  scanned = true;
  printI2c();
  return true;
}
#endif

#if ENCODER_OLED_MODE == 1 || ENCODER_OLED_MODE == 2
// Vendor demo uses a 128x64 SSD1306 canvas with visible frame (30,12,72,40).
// These are starting values, not measurements of this board.
constexpr uint8_t kOledAddress = 0x3C;  // 7-bit address, not 0x78/0x7A.
constexpr int kX = 30, kY = 12;
constexpr int kW = 72, kH = 40, kRamWidth = 128, kRamHeight = 64;
constexpr uint8_t kChunk = 24;
static_assert(kOledAddress == 0x3C || kOledAddress == 0x3D, "SSD1306 address");
static_assert(kX >= 0 && kX + kW <= kRamWidth && kY >= 0 && kY + kH <= kRamHeight,
              "72x40 viewport must fit inside 128x64 RAM");
uint8_t frame[kRamHeight / 8][kRamWidth] = {};
bool oledActive = false, oledDirty = true;
uint8_t nextPage = 0, nextCol = 0;
const char *lastEvent = "READY";

bool oledSend(uint8_t control, const uint8_t *bytes, size_t length) {
  Wire.beginTransmission(kOledAddress);
  Wire.write(control);
  Wire.write(bytes, length);
  return Wire.endTransmission() == 0;
}

void setPixel(int x, int y) {
  if (x < 0 || x >= kW || y < 0 || y >= kH) return;
  y += kY;
  frame[y / 8][x + kX] |= uint8_t(1U << (y % 8));
}

void putText(int x, int y, const char *text) {
  static constexpr char keys[] = "0123456789-:ABCDELNOPRSTVWXYFIMUK%";
  static constexpr uint8_t glyphs[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0,0x42,0x7F,0x40,0},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E},
    {0x08,0x08,0x08,0x08,0x08}, {0,0x36,0x36,0,0},
    {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7F,0x01,0x01},
    {0x0F,0x30,0x40,0x30,0x0F}, {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63}, {0x07,0x08,0x70,0x08,0x07},
    {0x7f,9,9,9,1},{0,0x41,0x7f,0x41,0},{0x7f,2,4,2,0x7f},
    {0x3f,0x40,0x40,0x40,0x3f},{0x7f,8,0x14,0x22,0x41},{0x63,0x13,8,0x64,0x63}
  };
  static_assert(sizeof(keys) - 1 == sizeof(glyphs) / sizeof(glyphs[0]), "Font map");
  for (; *text; ++text, x += 6) {
    const char *key = strchr(keys, *text);
    if (!key) continue;
    const auto &glyph = glyphs[key - keys];
    for (int dx = 0; dx < 5; ++dx)
      for (int dy = 0; dy < 7; ++dy)
        if (glyph[dx] & (1U << dy)) setPixel(x + dx, y + dy);
  }
}

void renderFrame() {
  memset(frame, 0, sizeof(frame));
  for (int x = 0; x < kW; ++x) { setPixel(x, 0); setPixel(x, kH - 1); }
  for (int y = 0; y < kH; ++y) { setPixel(0, y); setPixel(kW - 1, y); }
#if ENCODER_OLED_MODE == 2
  putText(3, 3, "TL");
  putText(20, 16, "72X40");
  putText(57, 30, "BR");
#else
  char buf[32];
  const bool cfg=netConfigured(), fresh=recentReport();
  const char *state=follow.post?"POST":cfg&&!fresh?"NO DATA":follow.paused?"PAUSE":follow.active?"PRINT":cfg?"READY":"LOCAL";
  putText(4,4,state);
  if(detailPage) snprintf(buf,sizeof(buf),"SET:%d%%",follow.speed);
  else if(follow.post){unsigned sec=follow.remaining(millis());snprintf(buf,sizeof(buf),"%02u:%02u",sec/60,sec%60);}
  else if(follow.active && fresh && follow.progress>=0)snprintf(buf,sizeof(buf),"%d%%",follow.progress);
  else snprintf(buf,sizeof(buf),"PWM:%d%%",fanPercent);
  putText(4,16,buf);
  snprintf(buf,sizeof(buf),"%s:%d%%",(follow.manual>=0||!cfg)?"MAN":"AUTO",fanPercent);
  putText(4,28,buf);
#endif
}

void startOled() {
  if (!startI2c()) return;
  if (!ack[kOledAddress]) { oledStatus = "NO_ACK_AT_CONFIGURED_ADDRESS"; return; }
  // 128x64 scan/COM mapping, SSD1306 charge pump, page addressing mode.
  static constexpr uint8_t init[] = {
    0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
    0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x7F, 0xD9, 0xF1,
    0xDB, 0x40, 0xA4, 0xA6, 0x2E
  };
  oledActive = oledSend(0x00, init, sizeof(init));
  oledStatus = oledActive ? "ACTIVE" : "INIT_FAIL";
}

void serviceOled() {
  if (!oledActive) return;
  if (!nextPage && !nextCol) {
    if (!oledDirty) return;
    renderFrame();
    oledDirty = false;
  }
  const uint8_t pos[] = {uint8_t(0xB0 | nextPage), uint8_t(nextCol & 0x0F),
                         uint8_t(0x10 | (nextCol >> 4))};
  const uint8_t n = min(int(kChunk), kRamWidth - nextCol);
  if (oledSend(0x00, pos, sizeof(pos)) && oledSend(0x40, &frame[nextPage][nextCol], n)) {
    nextCol += n;
    if (nextCol < kRamWidth) return;
    nextCol = 0;
    if (++nextPage < kRamHeight / 8) return;
    nextPage = 0;
    static bool turnedOn = false;
    if (turnedOn) return;
    static constexpr uint8_t on = 0xAF;
    turnedOn = oledSend(0x00, &on, 1);
    if (turnedOn) return;
  }
  oledActive = false;
  oledStatus = "IO_FAIL";
  printState("OLED_DISABLED");
}
#endif

void setup() {
  setupFan(); setFan(0);
  pinMode(kPinA, INPUT_PULLUP);
  pinMode(kPinB, INPUT_PULLUP);
  pinMode(kPinSwitch, INPUT_PULLUP);
  Serial.begin(115200);  // Tools > USB CDC On Boot > Enabled.
#if ENCODER_OLED_MODE == 1 || ENCODER_OLED_MODE == 2
  startOled();
#elif ENCODER_OLED_MODE == 3
  if (startI2c()) oledStatus = "SCAN_ONLY";
#endif
  quadrature.begin(readAB());
  fanPrefs.begin("fan-ui",false);
  follow.speed=constrain((int)fanPrefs.getUChar("speed",60),5,100);
  netBegin();
  printState("READY");
}

void loop() {
  const int8_t direction = quadrature.update(readAB());
  netPoll();
  uint32_t now=millis(); char state[32]; int progress;
  for(int n=0;n<16 && netRead(state,sizeof(state),progress);++n){follow.report(state,progress,now);haveReport=true;lastReportAt=now;}
  follow.tick(now);
  const int pressEvent=gesture.update(digitalRead(kPinSwitch)==LOW,now);
  const char *event = nullptr;
  if (direction) {
    follow.turn(direction,netConfigured());speedDirty=true;lastSpeedEdit=now;
    net += direction;
    if (direction > 0) { ++cw; event = "CW"; }
    else { ++ccw; event = "CCW"; }
    printState(event);
  }
  if (pressEvent) {
    if(pressEvent==2)follow.toggle();else detailPage=!detailPage;
    ++presses;
    event = "PRESS";
    printState(event);
  }
  if(follow.duty()!=fanPercent)setFan(follow.duty());
  if(speedDirty && uint32_t(now-lastSpeedEdit)>=2000){fanPrefs.putUChar("speed",follow.speed);speedDirty=false;}
#if ENCODER_OLED_MODE == 1 || ENCODER_OLED_MODE == 2
  static uint32_t refreshed=0;
  if(event||uint32_t(now-refreshed)>=500){oledDirty=true;refreshed=now;}
  serviceOled();  // Only one bounded page chunk between encoder samples.
#endif
  delay(1);
}
