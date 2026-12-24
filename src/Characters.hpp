// 表示する顔の一覧。
// 顔のパーツはすべてスタックチャン公式ライブラリ m5stack-avatar (MIT) のものを使い、
// 配置は同ライブラリの Face() と faces/FaceTemplates.hpp に合わせている。
//
// Face クラス自体は「1つの顔が画面全体を使う」前提の描画をするため使わず、
// 目・口・眉・効果のパーツを直接 320x240 のキャンバスへ描く。
#pragma once
#include <Avatar.h>
#include <Eyebrows.hpp>
#include <Eyes.hpp>
#include <Mouths.hpp>

namespace faces {

using m5avatar::Expression;

// 4bitキャンバスのパレット番号。
// 公式パーツの一部は色を直値で指定しており、下位4bitがパレット番号になる:
//   TFT_RED → 0 (犬の口の中) / 0x04EE → 14 (Girlyの瞳) / 白 → 15 (瞳のハイライト)
enum : uint8_t {
  C_RED = 0, C_BG = 1, C_MAIN = 2, C_CHEEK = 3, C_TEXT = 4, C_BALLOON = 5,
  C_IRIS = 14, C_WHITE = 15,
};

struct Pose {
  Expression exp = Expression::Neutral;
  float breath = 0;            // -1..1
  float eyeOpen = 1;           // 0..1
  float mouth = 0;             // 0..1
  float gazeV = 0, gazeH = 0;  // -1..1
};

// 公式ライブラリの顔。名前はライブラリ内のクラス名に対応する
enum class Kind : uint8_t { Standard, Simple, Omega, Girly, Girly2, Doggy };

struct Character {
  Kind kind;
  uint32_t bg, main, cheek;  // 0xRRGGBB (cheek は Omega / Girly のほっぺ)
  const char* hello;         // タップした時のひとこと
};

// 先頭4つが起動時の2x2画面、5〜8番目が2ページ目、9つ全部が3x3画面に並ぶ
constexpr Character kCharacters[] = {
    {Kind::Standard, 0x000000, 0xFFFFFF, 0xFFFFFF, "こんにちは"},
    {Kind::Standard, 0xFF9A1F, 0x2A1400, 0x2A1400, "やっほー"},
    {Kind::Simple, 0x8FE8C8, 0x0B3B30, 0x0B3B30, "げんき？"},
    {Kind::Omega, 0xFFD3DF, 0x5A1030, 0xFF7F9F, "あそぼう"},
    {Kind::Girly, 0xFFF0CC, 0x3A2418, 0xFF9E94, "ごきげんよう"},
    {Kind::Doggy, 0xE8C48F, 0x2B1A0E, 0x2B1A0E, "わんわん"},
    {Kind::Standard, 0x2456C8, 0xFFFFFF, 0xFFFFFF, "はーい"},
    {Kind::Girly2, 0xD9CCF7, 0x33235C, 0xF08FC0, "うふふ"},
    {Kind::Simple, 0xFFD84A, 0x33260A, 0x33260A, "きらーん"},
};
constexpr int kCharacterCount = sizeof(kCharacters) / sizeof(kCharacters[0]);

class Artist {
 public:
  // ColorPalette::set() は M5 のログ機能を使うので、グローバル変数の初期化中ではなく
  // setup() 以降に呼ぶこと
  void begin() {
    // パレット番号を「色」として公式パーツへ渡す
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
    auto put = [&](m5avatar::Drawable& part, int top, int left) {
      part.draw(&c, m5avatar::BoundingRect(top + dy, left), &ctx);
    };
    // 描く順番も公式の Face::draw() と同じ (口 → 右目 → 左目 → 右眉 → 左眉)
    switch (kind) {
      case Kind::Standard:
        put(mouth_, 148, 163);
        put(eyeR_, 93, 90);
        put(eyeL_, 96, 230);
        break;
      case Kind::Simple:
        put(rectMouth_, 148, 163);
        put(simpleEyeR_, 93, 90);
        put(simpleEyeL_, 96, 230);
        break;
      case Kind::Omega:
        put(omegaMouth_, 225, 160);
        put(omegaEyeR_, 165, 84);
        put(omegaEyeL_, 165, 238);
        break;
      case Kind::Girly:
        put(girlyMouth_, 222, 160);
        put(girlyEyeR_, 163, 64);
        put(girlyEyeL_, 163, 256);
        put(girlyBrowR_, 107, 102);
        put(girlyBrowL_, 107, 218);
        break;
      case Kind::Girly2:
        put(girlyMouth_, 222, 160);
        put(girlyEyeR_, 163, 64);
        put(girlyEyeL_, 163, 256);
        put(bowBrowR_, 163, 64);
        put(bowBrowL_, 163, 256);
        break;
      case Kind::Doggy:
        put(doggyMouth_, 168, 163);
        put(doggyEyeR_, 103, 80);
        put(doggyEyeL_, 106, 240);
        put(doggyBrowR_, 67, 96);
        put(doggyBrowL_, 72, 230);
        break;
    }
    if (effect) effect_.draw(&c, m5avatar::BoundingRect(0, 0), &ctx);
  }

 private:
  m5avatar::ColorPalette palette_;
  m5avatar::Effect effect_;

  m5avatar::Mouth mouth_{50, 90, 4, 60};
  m5avatar::Eye eyeR_{8, false}, eyeL_{8, true};

  m5avatar::RectMouth rectMouth_{50, 90, 4, 60};
  m5avatar::EllipseEye simpleEyeR_{16, 16, false}, simpleEyeL_{16, 16, true};

  m5avatar::OmegaMouth omegaMouth_;
  m5avatar::EllipseEye omegaEyeR_{false}, omegaEyeL_{true};

  m5avatar::UShapeMouth girlyMouth_{44, 44, 0, 16};
  m5avatar::GirlyEye girlyEyeR_{84, 84, false}, girlyEyeL_{84, 84, true};
  m5avatar::EllipseEyebrow girlyBrowR_{36, 20, false}, girlyBrowL_{36, 20, true};
  m5avatar::BowEyebrow bowBrowR_{160, 160, false}, bowBrowL_{160, 160, true};

  m5avatar::DoggyMouth doggyMouth_{50, 90, 4, 60};
  m5avatar::DoggyEye doggyEyeR_{false}, doggyEyeL_{true};
  m5avatar::RectEyebrow doggyBrowR_{15, 2, false}, doggyBrowL_{15, 2, true};
};

}  // namespace faces
