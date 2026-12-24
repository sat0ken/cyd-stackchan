// XPT2046 の生値から「本当に触れているか」を判定する。
// 判定式と有効範囲は LovyanGFX (FreeBSD License, (c) lovyan03) の Touch_XPT2046 に合わせている。
#pragma once
#include <algorithm>

namespace cyd {

struct TouchSample {
  int x, y, z1, z2;  // 12bit の測定値
};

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
