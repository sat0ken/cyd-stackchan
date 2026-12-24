// 表示する顔の一覧。
// 顔はすべてスタックチャン公式ライブラリ m5stack-avatar (MIT) の標準の顔で、
// パーツも配置も同ライブラリの Face() の既定値と同じ。色とセリフだけを変えている。
//
// Face クラス自体は「1つの顔が画面全体を使う」前提の描画をするため使わず、
// 目・口・効果のパーツを直接 320x240 のキャンバスへ描く。
#pragma once
#include <Avatar.h>

namespace faces {

using m5avatar::Expression;

// 4bitキャンバスのパレット番号
enum : uint8_t { C_BG = 0, C_MAIN = 1, C_TEXT = 2, C_BALLOON = 3 };

struct Pose {
  Expression exp = Expression::Neutral;
  float breath = 0;            // -1..1
  float eyeOpen = 1;           // 0..1
  float mouth = 0;             // 0..1
  float gazeV = 0, gazeH = 0;  // -1..1 目線
  float turnV = 0, turnH = 0;  // -1..1 顔全体の向き
  bool surprised = false;
};

struct Character {
  uint32_t bg, main;  // 背景と顔の色 0xRRGGBB
  const char* cry;    // タッチされて驚いた時の声
};

// 先頭4つが起動時の2x2画面、5〜8番目が2ページ目、9つ全部が3x3画面に並ぶ
constexpr Character kCharacters[] = {
    {0x000000, 0xFFFFFF, "わっ！"},  // 黒
    {0xFF9A1F, 0x2A1400, "ひゃっ！"},    // オレンジ
    {0x8FE8C8, 0x0B3B30, "うわっ！"},    // ミント
    {0xFFB3CC, 0x5A1030, "きゃっ！"},    // ピンク
    {0x2456C8, 0xFFFFFF, "おっと！"},    // 青
    {0xFFF0CC, 0x3A2418, "えっ！？"},    // クリーム
    {0xC4B2F0, 0x33235C, "びくっ！"},    // ラベンダー
    {0xC8322E, 0xFFFFFF, "おおっ！"},    // 赤
    {0xFFD84A, 0x33260A, "ひゃー！"},    // 黄
};
constexpr int kCharacterCount = sizeof(kCharacters) / sizeof(kCharacters[0]);

class Artist {
 public:
  // ColorPalette::set() は M5 のログ機能を使うので、グローバル変数の初期化中ではなく
  // setup() 以降に呼ぶこと
  void begin() {
    // パレット番号を「色」として公式パーツへ渡す
    palette_.set(COLOR_PRIMARY, C_MAIN);
    palette_.set(COLOR_BACKGROUND, C_BG);
  }

  void draw(M5Canvas& c, const Pose& p, bool effect) {
    using m5avatar::BoundingRect;  // 引数は (top, left)
    c.fillScreen(C_BG);
    m5avatar::Gaze gaze(p.gazeV, p.gazeH);
    m5avatar::DrawContext ctx(p.exp, p.breath, &palette_, gaze, p.eyeOpen, gaze,
                              p.eyeOpen, p.mouth, "", 0, 1, 4,
                              m5avatar::BatteryIconStatus::invisible, 0, nullptr);
    const int dy = p.breath * 3;
    // 標準の顔の眉は高さ0 (非表示) なので描かない
    // 横や上下を向く時は顔ごと寄せる。目を口より大きく動かすと振り向いて見える
    const int ex = p.turnH * 44, ey = p.turnV * 30 + dy;
    const int mx = p.turnH * 34, my = p.turnV * 22 + dy;
    mouth_.draw(&c, BoundingRect(148 + my, 163 + mx), &ctx);
    (p.surprised ? wideR_ : eyeR_).draw(&c, BoundingRect(93 + ey, 90 + ex), &ctx);
    (p.surprised ? wideL_ : eyeL_).draw(&c, BoundingRect(96 + ey, 230 + ex), &ctx);
    if (effect) effect_.draw(&c, BoundingRect(0, 0), &ctx);
  }

 private:
  m5avatar::ColorPalette palette_;
  m5avatar::Mouth mouth_{50, 90, 4, 60};
  m5avatar::Eye eyeR_{8, false}, eyeL_{8, true};
  m5avatar::Eye wideR_{16, false}, wideL_{16, true};  // 驚いて見開いた目
  m5avatar::Effect effect_;
};

}  // namespace faces
