// ESP32-2432S028R (CYD) に複数のスタックチャンの顔を並べて表示するファーム
//   顔にタッチ   : その顔がびっくりし、ほかの顔はタッチした場所を向く (指を追いかける)
//   ダブルタップ : その顔だけ全画面表示 / もう一度ダブルタップで戻る
//   BOOTボタン   : 4人(前半) → 4人(後半) → 9人 と画面を切り替える
#include <Arduino.h>
#include "CydDisplay.hpp"
#include "Stage.hpp"

static cyd::Display display;
static faces::Stage stage;

static void pollTouch(uint32_t now) {
  constexpr uint32_t kReleaseMs = 50, kDoubleTapMs = 350;
  constexpr int kDoubleTapDistance = 50;
  static bool down = false, ignore = false, canDouble = false;
  static uint32_t lastSeen = 0;
  static int startX = 0, startY = 0;

  int x, y;
  if (display.getTouch(&x, &y)) {
    if (!down) {
      down = true;
      // 1回目を離してすぐ同じ場所に触れたらダブルタップ
      ignore = canDouble && now - lastSeen <= kDoubleTapMs &&
               abs(x - startX) + abs(y - startY) <= kDoubleTapDistance;
      canDouble = !ignore;
      startX = x;
      startY = y;
      if (ignore) stage.toggleSolo(x, y);
      Serial.printf("touch (%d, %d)\n", x, y);
    }
    lastSeen = now;
    if (!ignore) stage.touch(x, y, now);
  } else if (down && now - lastSeen >= kReleaseMs) {  // 一瞬の接触切れは無視
    down = false;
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
    const cyd::TouchSample& t = display.lastTouchSample();
    Serial.printf("%.1f fps  touch raw x=%d y=%d z1=%d z2=%d\n",
                  frames * 1000.0f / (now - last), t.x, t.y, t.z1, t.z2);
    frames = 0;
    last = now;
  }
  delay(1);
}
