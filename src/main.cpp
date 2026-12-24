// ESP32-2432S028R (CYD) に複数のスタックチャンの顔を並べて表示するファーム
//   顔をタップ   : 表情を切り替えてひとこと話す
//   顔を長押し   : その顔だけ全画面表示 / もう一度長押しで戻る
//   BOOTボタン   : 4人(前半) → 4人(後半) → 9人 と画面を切り替える
#include <Arduino.h>
#include "CydDisplay.hpp"
#include "Stage.hpp"

static cyd::Display display;
static faces::Stage stage;

static void pollTouch(uint32_t now) {
  constexpr uint32_t kLongMs = 600, kReleaseMs = 50;
  static bool down = false, handled = false;
  static uint32_t since = 0, lastSeen = 0;
  static int x = 0, y = 0;

  int tx, ty;
  if (display.getTouch(&tx, &ty)) {
    lastSeen = now;
    if (!down) {
      down = true;
      handled = false;
      since = now;
      x = tx;
      y = ty;
    } else if (!handled && now - since >= kLongMs) {
      handled = true;
      stage.longPress(x, y);
    }
  } else if (down && now - lastSeen >= kReleaseMs) {  // 一瞬の接触切れは無視
    down = false;
    if (!handled) stage.tap(x, y, now);
  }
}

static void pollButton(uint32_t now) {
  static bool stable = false, last = false;
  static uint32_t changed = 0;
  const bool pressed = digitalRead(cyd::PIN_BOOT) == LOW;
  if (pressed != last) {
    last = pressed;
    changed = now;
  }
  if (stable != last && now - changed >= 30) {
    stable = last;
    if (stable) stage.nextView();
  }
}

void setup() {
  Serial.begin(115200);
  for (int pin : {cyd::PIN_LED_R, cyd::PIN_LED_G, cyd::PIN_LED_B}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);  // 背面のRGB LEDを消灯
  }
  pinMode(cyd::PIN_BOOT, INPUT_PULLUP);

  if (!display.init()) Serial.println("display init failed");
  display.setRotation(1);
  display.setColorDepth(16);
  display.fillScreen(TFT_BLACK);
  display.setBrightness(200);

  if (!stage.begin(millis(), esp_random())) {
    display.drawString("Out of memory", 10, 10);
    Serial.println("canvas allocation failed");
    while (true) delay(1000);
  }
  Serial.printf("ready. free heap: %u\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  const uint32_t now = millis();
  pollButton(now);
  pollTouch(now);
  stage.update(now);

  display.startWrite();
  for (int i = 0, n = stage.tileCount(); i < n; ++i) {
    stage.render(i, [](int x, int y, int w, int h, const uint16_t* px) {
      // 2枚のバッファを交互に使い、転送中に次の帯を計算する
      display.pushImageDMA(x, y, w, h, reinterpret_cast<const lgfx::swap565_t*>(px));
    });
  }
  display.endWrite();

  static uint32_t frames = 0, last = 0;
  ++frames;
  if (now - last >= 5000) {
    Serial.printf("%.1f fps\n", frames * 1000.0f / (now - last));
    frames = 0;
    last = now;
  }
  delay(1);
}
