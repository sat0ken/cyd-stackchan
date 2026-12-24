// 複数の顔を並べて動かす「舞台」。表示レイアウト・会話・表情・縮小描画を受け持つ。
// ハードウェアに依存しないので、PC上のプレビュー (tools/preview) でも同じコードが動く。
#pragma once
#include <algorithm>
#include <cmath>
#include "Characters.hpp"

namespace faces {

constexpr int kScreenW = 320, kScreenH = 240;

class Stage {
 public:
  // メモリ確保に失敗したら false
  bool begin(uint32_t now, uint32_t seed) {
    rng_ = seed | 1;
    artist_.begin();
    canvas_.setPsram(false);
    canvas_.setColorDepth(4);
    if (!canvas_.createSprite(kScreenW, kScreenH) || !canvas_.createPalette()) return false;
    for (int i = 0; i < kCharacterCount; ++i) {
      Actor& a = actors_[i];
      a.phase = rnd(1000) * 0.00628f;
      a.nextBlink = now + 500 + rnd(3000);
      a.nextGaze = now + rnd(1500);
      a.nextMood = now + 3000 + rnd(9000);
    }
    nextTalk_ = now + 1500;
    return true;
  }

  // ---- 操作 ----
  void nextView() {  // 2x2(前半) → 2x2(後半) → 3x3 → ...
    solo_ = -1;
    view_ = (view_ + 1) % 3;
    stopTalk();
  }
  // 触れている間、毎フレーム呼ぶ。触れた顔は驚き、ほかの顔は触れた場所を向く
  void touch(int x, int y, uint32_t now) {
    touchX_ = std::clamp(x, 0, kScreenW - 1);
    touchY_ = std::clamp(y, 0, kScreenH - 1);
    const int id = hit(touchX_, touchY_);
    if (!attending_ || id != touched_) {  // 触れ始め、または指が別の顔へ移った
      touched_ = id;
      actors_[id].jumpAt = now;
      actors_[id].jumping = true;
      stopTalk();  // 話の途中でも黙って驚く
    }
    attending_ = true;
    attendEnd_ = now + kAfterTouchMs;
  }
  void toggleSolo(int x, int y) {  // 1つを全画面に / もう一度で戻る
    solo_ = solo_ >= 0 ? -1 : hit(x, y);
    stopTalk();
  }

  // ---- 毎フレームの状態更新 ----
  void update(uint32_t now) {
    updateTalk(now);
    for (int id = 0; id < kCharacterCount; ++id) {
      Actor& a = actors_[id];
      a.pose.breath = sinf(now * 0.0019f + a.phase);

      if (due(now, a.nextBlink)) {
        a.blinkAt = now;
        a.blinking = true;
        a.nextBlink = now + 2200 + rnd(3500);
      }
      // タッチへの反応中は、普段の表情やまばたきを止めて注目する
      a.pose.surprised = attending_ && id == touched_;
      a.pose.exp = attending_ ? Expression::Neutral : a.mood;

      a.pose.eyeOpen = 1;
      if (attending_) a.blinking = false;
      if (a.blinking) {
        const int t = now - a.blinkAt;  // 80ms閉じ → 120ms静止 → 100ms開く
        if (t < 80) a.pose.eyeOpen = 1 - t / 80.0f;
        else if (t < 200) a.pose.eyeOpen = 0;
        else if (t < 300) a.pose.eyeOpen = (t - 200) / 100.0f;
        else a.blinking = false;
      }

      if (due(now, a.nextGaze)) {
        a.gazeV = frand() * 2 - 1;
        a.gazeH = frand() * 2 - 1;
        a.nextGaze = now + 600 + rnd(2200);
      }
      float gv = a.gazeV, gh = a.gazeH, tv = 0, th = 0;
      if (a.pose.surprised) {
        gv = gh = 0;
      } else if (attending_) {
        lookAtTouch(id, tv, th);
        gv = tv;
        gh = th;
      } else if (speaker_ >= 0 && id != speaker_) {
        lookAt(id, speaker_, gv, gh);
      }
      a.pose.turnV += (tv - a.pose.turnV) * 0.35f;
      a.pose.turnH += (th - a.pose.turnH) * 0.35f;
      a.pose.gazeV += (gv - a.pose.gazeV) * 0.35f;
      a.pose.gazeH += (gh - a.pose.gazeH) * 0.35f;

      if (due(now, a.nextMood)) {
        if (a.mood == Expression::Neutral) {
          static constexpr Expression moods[] = {
              Expression::Happy, Expression::Happy, Expression::Doubt,
              Expression::Sleepy, Expression::Sad, Expression::Angry};
          a.mood = moods[rnd(6)];
          a.nextMood = now + 2500 + rnd(2500);
        } else {
          a.mood = Expression::Neutral;
          a.nextMood = now + 5000 + rnd(9000);
        }
      }

      if (a.pose.surprised) {
        a.mouthTarget = 0.7f;  // 口を開けたまま固まる
      } else if (id == speaker_) {
        if (due(now, a.nextSyllable)) {
          a.mouthTarget = a.mouthTarget > 0.3f ? frand() * 0.2f : 0.45f + frand() * 0.55f;
          a.nextSyllable = now + 70 + rnd(90);
        }
      } else {
        a.mouthTarget = 0;
      }
      a.pose.mouth += (a.mouthTarget - a.pose.mouth) * 0.5f;
      if (a.pose.mouth < 0.01f) a.pose.mouth = 0;

      a.lift = 0;
      if (a.jumping) {
        const float t = (now - a.jumpAt) / 600.0f;
        if (t < 1) a.lift = fabsf(sinf(t * 6.2832f)) * (1 - t) * 34;
        else a.jumping = false;
      }
    }
  }

  // ---- 描画 ----
  int tileCount() const { return grid() * grid(); }
  bool talking() const { return text_ != nullptr; }
  const Pose& poseAt(int slot) const { return actors_[charAt(slot)].pose; }

  // slot番目の顔を描き、kStripH 行ずつ push(x, y, w, h, pixels) に渡す。
  // pixels はバイト順を入れ替えた RGB565 (液晶へそのままDMA転送できる形)。
  template <class Push>
  void render(int slot, Push&& push) {
    const int n = grid(), id = charAt(slot);
    Actor& a = actors_[id];
    const Character& ch = kCharacters[id];
    const bool talking = id == speaker_ && text_;
    artist_.draw(canvas_, a.pose, !talking);
    if (talking) drawBalloon(n);

    uint16_t pal[16];
    for (auto& v : pal) v = rgb565(0xFFFFFF);
    pal[C_BG] = rgb565(ch.bg);
    pal[C_MAIN] = rgb565(ch.main);
    pal[C_TEXT] = rgb565(0x202020);

    const int x0 = edge(slot % n, n), w = edge(slot % n + 1, n) - x0;
    const int h = kScreenH / n, y0 = (slot / n) * h;
    for (int y = 0; y < h; y += kStripH) {
      const int rows = std::min(kStripH, h - y);
      uint16_t* buf = strip_[flip_];
      flip_ ^= 1;
      for (int r = 0; r < rows; ++r) shrinkRow(buf + r * w, w, y + r, n, (int)a.lift, pal);
      push(x0, y0 + y, w, rows, buf);
    }
  }

 private:
  static constexpr int kStripH = 16;
  static constexpr uint32_t kAfterTouchMs = 900;  // 指を離してから普段に戻るまで

  struct Actor {
    Pose pose;
    Expression mood = Expression::Neutral;
    float phase = 0, gazeV = 0, gazeH = 0, mouthTarget = 0, lift = 0;
    uint32_t nextBlink = 0, blinkAt = 0, nextGaze = 0, nextMood = 0;
    uint32_t nextSyllable = 0, jumpAt = 0;
    bool blinking = false, jumping = false;
  };

  static bool due(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }
  static uint16_t rgb565(uint32_t c) {
    return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  }

  uint32_t rnd(uint32_t n) {  // xorshift
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_ % n;
  }
  float frand() { return rnd(10000) / 9999.0f; }

  // ---- レイアウト ----
  int grid() const { return solo_ >= 0 ? 1 : view_ == 2 ? 3 : 2; }
  int charAt(int slot) const { return solo_ >= 0 ? solo_ : view_ == 1 ? slot + 4 : slot; }
  static int edge(int col, int n) { return (col * kScreenW + n / 2) / n; }
  int slotOf(int id) const {
    for (int s = 0; s < tileCount(); ++s)
      if (charAt(s) == id) return s;
    return -1;
  }
  int hit(int x, int y) const {
    if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return -1;
    const int n = grid();
    int col = 0;
    while (col < n - 1 && x >= edge(col + 1, n)) ++col;
    return charAt(y / (kScreenH / n) * n + col);
  }
  void lookAt(int from, int to, float& v, float& h) const {
    const int a = slotOf(from), b = slotOf(to), n = grid();
    if (a < 0 || b < 0) return;
    h = std::clamp(b % n - a % n, -1, 1);
    v = std::clamp(b / n - a / n, -1, 1);
  }

  // 顔の中心から見たタッチ位置の方向。顔1つ分以上離れていれば最大まで向く
  void lookAtTouch(int id, float& v, float& h) const {
    const int s = slotOf(id), n = grid();
    if (s < 0) return;
    const float w = kScreenW / (float)n, t = kScreenH / (float)n;
    h = std::clamp((touchX_ - (s % n + 0.5f) * w) / w, -1.0f, 1.0f);
    v = std::clamp((touchY_ - (s / n + 0.5f) * t) / t, -1.0f, 1.0f);
  }

  // ---- 会話: 画面に出ている顔が順番にしゃべり、ほかの顔はそちらを見る ----
  void startTalk(int id, const char* text, uint32_t now, uint32_t ms) {
    speaker_ = id;
    text_ = text;
    talkEnd_ = now + ms;
  }
  void stopTalk() {
    speaker_ = -1;
    text_ = nullptr;
    attending_ = false;
  }
  void updateTalk(uint32_t now) {
    if (attending_) {
      if (!due(now, attendEnd_)) return;
      stopTalk();
      nextTalk_ = now + 700 + rnd(1800);
    }
    if (speaker_ >= 0) {
      if (due(now, talkEnd_)) {
        lastSpeaker_ = speaker_;
        stopTalk();
        nextTalk_ = now + 700 + rnd(1800);
      }
    } else if (due(now, nextTalk_)) {
      static constexpr const char* lines[] = {
          "ねえねえ", "なになに？", "そうだね", "たのしい！", "おなかすいた",
          "いい天気", "えへへ", "すごい！", "ほんと？", "またね"};
      int id = charAt(rnd(tileCount()));
      if (id == lastSpeaker_) id = charAt((slotOf(id) + 1) % tileCount());
      startTalk(id, lines[rnd(10)], now, 1400 + rnd(1400));
    }
  }

  void drawBalloon(int n) {
    // 縮小後に16px (全画面時は32px) の文字になるよう拡大して描く
    canvas_.setFont(&fonts::lgfxJapanGothicP_16);
    canvas_.setTextSize(n == 1 ? 2 : n);
    int tw = canvas_.textWidth(text_);
    if (tw > 296) {
      canvas_.setTextSize(296.0f / tw * (n == 1 ? 2 : n));
      tw = canvas_.textWidth(text_);
    }
    const int bh = canvas_.fontHeight() + 8, bw = std::min(316, tw + 28);
    canvas_.fillTriangle(146, bh, 174, bh, 160, bh + 14, C_BALLOON);
    canvas_.fillRoundRect(160 - bw / 2, 2, bw, bh, 12, C_BALLOON);
    canvas_.setTextColor(C_TEXT);
    canvas_.setTextDatum(textdatum_t::middle_center);
    canvas_.drawString(text_, 160, 2 + bh / 2);
  }

  // 4bitキャンバスの n×n 画素を平均して1画素にする (輪郭がなめらかになる)
  void shrinkRow(uint16_t* out, int w, int row, int n, int lift, const uint16_t* pal) {
    const uint8_t* base = static_cast<const uint8_t*>(canvas_.getBuffer());
    uint8_t line[3][kScreenW];
    for (int j = 0; j < n; ++j) {
      const int sy = row * n + j + lift;
      if (sy >= kScreenH) {
        memset(line[j], C_BG, kScreenW);
        continue;
      }
      const uint8_t* src = base + sy * (kScreenW / 2);
      for (int i = 0; i < kScreenW; i += 2) {
        line[j][i] = *src >> 4;
        line[j][i + 1] = *src++ & 15;
      }
    }
    const int nn = n * n, off = (kScreenW - w * n) / 2;
    for (int x = 0; x < w; ++x) {
      const int sx = std::clamp(x * n + off, 0, kScreenW - n);
      const uint8_t first = line[0][sx];
      bool flat = true;
      uint32_t r = 0, g = 0, b = 0;
      for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) flat &= line[j][sx + i] == first;
      uint32_t c = pal[first];
      if (!flat) {
        for (int j = 0; j < n; ++j)
          for (int i = 0; i < n; ++i) {
            const uint32_t p = pal[line[j][sx + i]];
            r += p >> 11;
            g += (p >> 5) & 63;
            b += p & 31;
          }
        c = ((r + nn / 2) / nn) << 11 | ((g + nn / 2) / nn) << 5 | ((b + nn / 2) / nn);
      }
      out[x] = c << 8 | c >> 8;
    }
  }

  M5Canvas canvas_;
  Artist artist_;
  Actor actors_[kCharacterCount];
  alignas(4) uint16_t strip_[2][kScreenW * kStripH];
  int flip_ = 0, view_ = 0, solo_ = -1;
  int speaker_ = -1, lastSpeaker_ = -1;
  const char* text_ = nullptr;
  bool attending_ = false;  // タッチに反応している間 true
  int touched_ = -1, touchX_ = 0, touchY_ = 0;
  uint32_t attendEnd_ = 0;
  uint32_t talkEnd_ = 0, nextTalk_ = 0, rng_ = 1;
};

}  // namespace faces
