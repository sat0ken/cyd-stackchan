// 表示する顔の一覧。
//  - 「スタックチャン」は公式ライブラリ m5stack-avatar (MIT) の標準パーツをそのまま使う
//  - それ以外 (ポム / ビット / ウト / ホシ / ガブ) はこのファームのオリジナル
//
// 顔はすべて 320x240 の座標系で描く。色はパレット番号 (下の enum) で指定する。
#pragma once
#include <Avatar.h>

namespace faces {

using m5avatar::Expression;

enum : uint8_t {
  C_BG = 0, C_MAIN = 1, C_CHEEK = 2, C_TEXT = 3, C_BALLOON = 4, C_WHITE = 15,
};

struct Pose {
  Expression exp = Expression::Neutral;
  float breath = 0;            // -1..1
  float eyeOpen = 1;           // 0..1
  float mouth = 0;             // 0..1
  float gazeV = 0, gazeH = 0;  // -1..1
};

enum class Kind : uint8_t { StackChan, Pom, Bit, Uto, Hoshi, Gabu };

struct Character {
  const char* name;
  Kind kind;
  uint32_t bg, main, cheek;  // 0xRRGGBB
  const char* hello;         // タップした時のひとこと
};

// 先頭4つが起動時の2x2画面、5〜8番目が2ページ目、9つ全部が3x3画面に並ぶ
constexpr Character kCharacters[] = {
    {"スタックチャン", Kind::StackChan, 0x000000, 0xFFFFFF, 0xFFFFFF, "こんにちは"},
    {"スタックチャン・オレンジ", Kind::StackChan, 0xFF9A1F, 0x2A1400, 0x2A1400, "やっほー"},
    {"スタックチャン・ミント", Kind::StackChan, 0x8FE8C8, 0x0B3B30, 0x0B3B30, "げんき？"},
    {"スタックチャン・ピンク", Kind::StackChan, 0xFFB3CC, 0x5A1030, 0x5A1030, "あそぼう"},
    {"ポム", Kind::Pom, 0xFFF0CC, 0x5A3A22, 0xFF9E94, "ふわふわ"},
    {"ビット", Kind::Bit, 0x0A1A2C, 0x39E6A0, 0x39E6A0, "ピピッ"},
    {"ウト", Kind::Uto, 0xC4B2F0, 0x33235C, 0xE58FC4, "ねむい…"},
    {"ホシ", Kind::Hoshi, 0x16134A, 0xFFD84A, 0xFF8A5C, "きらーん"},
    {"ガブ", Kind::Gabu, 0xF2604A, 0x2B1018, 0xFFC05C, "がおー"},
};
constexpr int kCharacterCount = sizeof(kCharacters) / sizeof(kCharacters[0]);

class Artist {
 public:
  // ColorPalette::set() は M5 のログ機能を使うので、グローバル変数の初期化中ではなく
  // setup() 以降に呼ぶこと
  void begin() {
    // パレット番号を「色」として公式パーツへ渡す (キャンバスが4bitパレットのため)
    palette_.set(COLOR_PRIMARY, C_MAIN);
    palette_.set(COLOR_SECONDARY, C_CHEEK);
    palette_.set(COLOR_BACKGROUND, C_BG);
  }

  void draw(M5Canvas& c, Kind kind, const Pose& p, bool effect) {
    c.fillScreen(C_BG);
    m5avatar::Gaze gaze(p.gazeV, p.gazeH);
    m5avatar::DrawContext ctx(p.exp, p.breath, &palette_, gaze, p.eyeOpen, gaze,
                              p.eyeOpen, p.mouth, "", 0, 1, 4,
                              m5avatar::BatteryIconStatus::invisible, 0, nullptr);
    const int dy = p.breath * 3;
    switch (kind) {
      case Kind::StackChan: drawStackChan(c, ctx, dy); break;
      case Kind::Pom: drawPom(c, p, dy); break;
      case Kind::Bit: drawBit(c, p, dy); break;
      case Kind::Uto: drawUto(c, p, dy); break;
      case Kind::Hoshi: drawHoshi(c, p, dy); break;
      case Kind::Gabu: drawGabu(c, p, dy); break;
    }
    if (effect) effect_.draw(&c, m5avatar::BoundingRect(0, 0), &ctx);
  }

 private:
  // ---- 公式スタックチャン: 部品も配置も m5avatar::Face() の既定値と同じ ----
  void drawStackChan(M5Canvas& c, m5avatar::DrawContext& ctx, int dy) {
    using m5avatar::BoundingRect;  // 引数は (top, left)
    mouth_.draw(&c, BoundingRect(148 + dy, 163), &ctx);
    eyeR_.draw(&c, BoundingRect(93 + dy, 90), &ctx);
    eyeL_.draw(&c, BoundingRect(96 + dy, 230), &ctx);
    browR_.draw(&c, BoundingRect(67 + dy, 96), &ctx);
    browL_.draw(&c, BoundingRect(72 + dy, 230), &ctx);
  }

  // ---- ここから下はオリジナルの顔 ----

  // まぶた・表情を目の上から重ねる。side: 画面左の目=-1 / 右の目=+1
  static void lid(M5Canvas& c, int x, int y, int w, int h, int side, const Pose& p) {
    const int l = x - w / 2 - 1, r = x + w / 2 + 1, t = y - h / 2 - 1;
    const int in = side < 0 ? r : l, out = side < 0 ? l : r;
    const int cut = (1.0f - p.eyeOpen) * h;
    if (cut > 0) c.fillRect(l, t, r - l + 1, cut, C_BG);
    if (p.exp == Expression::Angry) c.fillTriangle(l, t, r, t, in, t + h * 45 / 100, C_BG);
    if (p.exp == Expression::Sad) c.fillTriangle(l, t, r, t, out, t + h * 45 / 100, C_BG);
    if (p.exp == Expression::Doubt) {
      const int k = side < 0 ? h * 45 / 100 : h * 15 / 100;
      c.fillRect(l, t, r - l + 1, k, C_BG);
      c.fillRect(l, t + k, r - l + 1, 5, C_MAIN);
    }
  }
  static bool closed(const Pose& p) {
    return p.eyeOpen < 0.15f || p.exp == Expression::Sleepy;
  }
  static void closedEye(M5Canvas& c, int x, int y, int w) {
    c.fillRoundRect(x - w / 2, y - 3, w, 6, 3, C_MAIN);
  }
  static void smileEye(M5Canvas& c, int x, int y, int r) {
    c.fillArc(x, y + r / 2, r, r - 7, 200, 340, C_MAIN);
  }

  // ポム: 大きな丸い目とほっぺ
  static void drawPom(M5Canvas& c, const Pose& p, int dy) {
    for (int s = -1; s <= 1; s += 2) {
      const int x = 160 + s * 74 + p.gazeH * 7, y = 104 + dy + p.gazeV * 5;
      if (p.exp == Expression::Happy) {
        smileEye(c, x, y, 32);
      } else if (closed(p)) {
        closedEye(c, x, y + 10, 52);
      } else {
        c.fillEllipse(x, y, 28, 35, C_MAIN);
        c.fillCircle(x - 9, y - 13, 9, C_WHITE);
        c.fillCircle(x + 9, y + 12, 5, C_WHITE);
        lid(c, x, y, 56, 70, s, p);
      }
      c.fillEllipse(160 + s * 118, 158 + dy, 22, 12, C_CHEEK);
    }
    if (p.mouth > 0.12f) {
      c.fillEllipse(160, 164 + dy, 17, 5 + p.mouth * 20, C_MAIN);
      if (p.mouth > 0.5f) c.fillEllipse(160, 168 + dy + p.mouth * 11, 9, 5, C_CHEEK);
    } else {
      c.fillArc(147, 156 + dy, 14, 9, 10, 170, C_MAIN);
      c.fillArc(173, 156 + dy, 14, 9, 10, 170, C_MAIN);
    }
  }

  // ビット: 四角い目と音量バーの口
  static void drawBit(M5Canvas& c, const Pose& p, int dy) {
    for (int s = -1; s <= 1; s += 2) {
      const int x = 160 + s * 72, y = 96 + dy;
      if (p.exp == Expression::Happy) {
        for (int i = -2; i <= 2; ++i)  // 階段状の ^
          c.fillRect(x + i * 12 - 6, y - 16 + abs(i) * 12, 12, 12, C_MAIN);
      } else if (closed(p)) {
        c.fillRect(x - 28, y + 4, 56, 8, C_MAIN);
      } else {
        c.fillRect(x - 28, y - 28, 56, 56, C_MAIN);
        c.fillRect(x - 10 + int(p.gazeH * 2) * 6, y - 10 + int(p.gazeV * 2) * 6, 20, 20, C_BG);
        lid(c, x, y, 56, 56, s, p);
      }
    }
    static constexpr uint8_t shape[] = {35, 70, 50, 100, 60, 80, 40};
    for (int i = 0; i < 7; ++i) {
      const int h = 8 + shape[i] * p.mouth * 0.52f;
      c.fillRect(160 - 66 + i * 20, 172 + dy - h / 2, 12, h, C_MAIN);
    }
  }

  // ウト: いつも半分眠っている
  static void drawUto(M5Canvas& c, const Pose& base, int dy) {
    Pose p = base;
    p.eyeOpen *= 0.55f;
    for (int s = -1; s <= 1; s += 2) {
      const int x = 160 + s * 68, y = 104 + dy;
      if (p.exp == Expression::Happy) {
        smileEye(c, x, y, 34);
      } else if (closed(p)) {
        c.fillArc(x, y - 6, 32, 26, 20, 160, C_MAIN);  // 下向きに閉じた目
      } else {
        c.fillCircle(x, y, 31, C_MAIN);
        c.fillCircle(x + p.gazeH * 9 - 6, y + 12 + p.gazeV * 4, 6, C_WHITE);
        lid(c, x, y, 62, 62, s, p);
        const int ly = y - 32 + (1.0f - p.eyeOpen) * 62;
        c.fillRoundRect(x - 36, ly - 4, 72, 7, 3, C_MAIN);
      }
      c.fillEllipse(160 + s * 116, 152 + dy, 18, 8, C_CHEEK);
    }
    c.fillEllipse(160, 170 + dy, 9 + p.mouth * 7, 5 + p.mouth * 20, C_MAIN);
  }

  // ホシ: ひし形の目と三角の口
  static void diamond(M5Canvas& c, int x, int y, int w, int h, uint8_t col) {
    c.fillTriangle(x - w, y, x + w, y, x, y - h, col);
    c.fillTriangle(x - w, y, x + w, y, x, y + h, col);
  }
  static void drawHoshi(M5Canvas& c, const Pose& p, int dy) {
    for (int s = -1; s <= 1; s += 2) {
      const int x = 160 + s * 70 + p.gazeH * 6, y = 98 + dy + p.gazeV * 5;
      if (p.exp == Expression::Happy) {
        c.fillTriangle(x - 30, y + 14, x, y - 20, x + 30, y + 14, C_MAIN);
        c.fillTriangle(x - 22, y + 16, x, y - 8, x + 22, y + 16, C_BG);
      } else if (closed(p)) {
        diamond(c, x, y + 6, 30, 5, C_MAIN);
      } else {
        diamond(c, x, y, 27, 40, C_MAIN);
        diamond(c, x, y, 9, 15, C_BG);
        lid(c, x, y, 54, 80, s, p);
      }
      diamond(c, 160 + s * 122, 156 + dy, 11, 11, C_CHEEK);
    }
    const int h = 9 + p.mouth * 40;
    c.fillTriangle(132, 158 + dy, 188, 158 + dy, 160, 158 + dy + h, C_MAIN);
  }

  // ガブ: ぎざぎざの歯の大きな口
  static void drawGabu(M5Canvas& c, const Pose& p, int dy) {
    for (int s = -1; s <= 1; s += 2) {
      const int x = 160 + s * 64, y = 92 + dy;
      if (p.exp == Expression::Happy) {
        smileEye(c, x, y, 28);
      } else if (closed(p)) {
        closedEye(c, x, y + 6, 48);
      } else {
        c.fillCircle(x, y, 27, C_WHITE);
        c.fillCircle(x + p.gazeH * 10, y + p.gazeV * 10, 12, C_MAIN);
        lid(c, x, y, 54, 54, s, p);
      }
      c.fillCircle(160 + s * 128, 140 + dy, 11, C_CHEEK);
    }
    const int half = 9 + p.mouth * 24, y = 174 + dy;
    c.fillRoundRect(76, y - half - 6, 168, half * 2 + 12, 14, C_MAIN);
    for (int i = 0; i < 6; ++i) {
      const int x = 88 + i * 24;
      c.fillTriangle(x, y - half, x + 23, y - half, x + 12, y - half + 13, C_WHITE);
      if (i < 5)
        c.fillTriangle(x + 12, y + half, x + 35, y + half, x + 24, y + half - 13, C_WHITE);
    }
  }

  m5avatar::ColorPalette palette_;
  m5avatar::Mouth mouth_{50, 90, 4, 60};
  m5avatar::Eye eyeR_{8, false}, eyeL_{8, true};
  m5avatar::Eyeblow browR_{32, 0, false}, browL_{32, 0, true};
  m5avatar::Effect effect_;
};

}  // namespace faces
