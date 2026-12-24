// XPT2046 との通信手順と、生値から「本当に触れているか」を判定する処理。
// ピン操作は io に任せ、PC上の模擬チップ (tools/preview) でも同じコードを試験する。
// 判定式と有効範囲は LovyanGFX (FreeBSD License, (c) lovyan03) の Touch_XPT2046 に合わせている。
#pragma once
#include <algorithm>
#include <cstdint>

namespace cyd {

struct TouchSample {
  int x, y, z1, z2;  // 12bit の測定値
};

// 1チャンネルを測定する (24クロック: コマンド8 + BUSY 1 + データ12 + 余り3)。
// io には mosi(bool) / clock() / miso() を用意する
template <class Io>
int xptMeasure(Io& io, uint8_t cmd) {
  for (int i = 7; i >= 0; --i) {
    io.mosi((cmd >> i) & 1);
    io.clock();
  }
  io.mosi(false);  // 1 のままだと、測定の途中で次のコマンドの開始と誤認される
  io.clock();      // BUSY
  int v = 0;
  for (int i = 0; i < 12; ++i) {
    v = (v << 1) | (io.miso() ? 1 : 0);
    io.clock();
  }
  for (int i = 0; i < 3; ++i) io.clock();
  return v;
}

template <class Io>
TouchSample xptRead(Io& io) {
  // コマンド末尾の 1 は、測定の合間も回路を動かしたままにする指定。0 にすると
  // X+ が電源側へ引き上げられ、Y の測定値が乱れる
  TouchSample v;
  v.y = xptMeasure(io, 0x91);
  v.z1 = xptMeasure(io, 0xB1);
  v.x = xptMeasure(io, 0xD1);
  v.z2 = xptMeasure(io, 0xC1);
  return v;
}

struct TouchFilter {
  static constexpr int kSamples = 7, kNeeded = 3;

  // 触れていれば中央値を x, y に入れて true を返す
  static bool decide(const TouchSample (&s)[kSamples], int& x, int& y) {
    int xs[kSamples], ys[kSamples], nx = 0, ny = 0, nz = 0;
    for (const TouchSample& v : s) {
      // 無接触だと 0 や 4095 に張り付く。この範囲確認がないと x=0, y=4095 が
      // 「画面の右上を押した」ことになってしまう
      if (valid(v.x)) xs[nx++] = v.x;
      if (valid(v.y)) ys[ny++] = v.y;
      if (0x3200 + v.y - v.x + (v.z1 - v.z2) * 4 >= 256) ++nz;
    }
    if (nx < kNeeded || ny < kNeeded || nz < kNeeded) return false;
    std::sort(xs, xs + nx);
    std::sort(ys, ys + ny);
    x = xs[nx / 2];
    y = ys[ny / 2];
    return true;
  }

 private:
  static bool valid(int v) { return v > 128 && v <= 3968; }
};

}  // namespace cyd
