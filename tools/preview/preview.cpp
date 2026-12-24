// 実機と同じ Stage を PC で動かし、画面を PPM 画像として書き出す確認用プログラム
#include <M5GFX.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../../src/Stage.hpp"
#include "../../src/TouchFilter.hpp"

static std::vector<uint8_t> screen(320 * 240 * 3);
static std::vector<int> hits(320 * 240);
static faces::Stage stage;
static uint32_t now_ms = 0;
static std::string dir;

static void frame() {
  std::fill(hits.begin(), hits.end(), 0);
  for (int i = 0; i < stage.tileCount(); ++i)
    stage.render(i, [](int x, int y, int w, int h, const uint16_t* px) {
      for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
          if (x + i >= 320 || y + j >= 240) { puts("NG: out of screen"); exit(1); }
          const uint16_t s = px[j * w + i], c = s << 8 | s >> 8;
          const int k = (y + j) * 320 + x + i;
          ++hits[k];
          screen[k * 3] = (c >> 11) * 255 / 31;
          screen[k * 3 + 1] = ((c >> 5) & 63) * 255 / 63;
          screen[k * 3 + 2] = (c & 31) * 255 / 31;
        }
    });
  for (int v : hits)
    if (v != 1) { puts("NG: tiles do not cover the screen exactly once"); exit(1); }
}
static void run(int ms) {
  for (int t = 0; t < ms; t += 50) { now_ms += 50; stage.update(now_ms); frame(); }
}
static void save(const char* name) {
  FILE* f = fopen((dir + "/" + name + ".ppm").c_str(), "wb");
  if (!f) { perror("open"); exit(1); }
  fprintf(f, "P6 320 240 255\n");
  fwrite(screen.data(), 1, screen.size(), f);
  fclose(f);
}

static void check(bool ok, const char* what) {
  if (!ok) { printf("NG: %s\n", what); exit(1); }
}
static void hold(int x, int y, int ms) {
  for (int t = 0; t < ms; t += 50) { stage.touch(x, y, now_ms); run(50); }
}
// (x, y) に触れて、触れた顔だけが驚き、ほかは全員そちらを向くことを確かめる
static void checkTouch(int n, int col, int row) {
  hold(320 * (2 * col + 1) / (2 * n), 240 * (2 * row + 1) / (2 * n), 800);
  for (int s = 0; s < n * n; ++s) {
    const faces::Pose& p = stage.poseAt(s);
    const int dx = col - s % n, dy = row - s / n;
    check(p.surprised == (dx == 0 && dy == 0), "only the touched face is surprised");
    auto toward = [](float v, int d) { return d == 0 ? fabsf(v) < 0.1f : v * d > 0.5f; };
    check(toward(p.turnH, dx) && toward(p.turnV, dy), "others turn to the touched place");
  }
}

// 無接触時の値を「触れた」と誤判定しないことを確かめる
static void checkTouchFilter() {
  using cyd::TouchFilter;
  auto touched = [](cyd::TouchSample v, int noisy = 0) {
    cyd::TouchSample s[TouchFilter::kSamples];
    for (int i = 0; i < TouchFilter::kSamples; ++i)
      s[i] = i < noisy ? cyd::TouchSample{2000, 2000, 700, 1900} : v;
    int x, y;
    return TouchFilter::decide(s, x, y) && x == v.x && y == v.y;
  };
  check(!touched({0, 4095, 0, 3600}), "idle x=0 y=4095 (top right)");
  check(!touched({0, 0, 0, 0}), "idle all 0");
  check(!touched({4095, 4095, 4095, 4095}), "idle all 1");
  check(!touched({2000, 2000, 0, 4095}), "no pressure");
  check(!touched({0, 4095, 0, 3600}, 2), "idle with 2 noisy samples");
  check(touched({2000, 2000, 700, 1900}), "center");
  check(touched({350, 3650, 500, 2500}), "top right corner");
  check(touched({3850, 250, 500, 2500}), "bottom left corner");
}

int main(int argc, char** argv) {
  checkTouchFilter();
  dir = argc > 1 ? argv[1] : ".";
  if (!stage.begin(now_ms, 12345)) return 1;
  run(1000); save("view1");
  for (int s = 0; s < 4; ++s) checkTouch(2, s % 2, s / 2);
  hold(240, 60, 800); save("touch2x2");
  run(2500);
  for (int s = 0; s < 4; ++s) {
    const faces::Pose& p = stage.poseAt(s);
    check(!p.surprised && fabsf(p.turnH) < 0.05f && fabsf(p.turnV) < 0.05f,
          "faces return to normal after release");
  }
  stage.nextView(); run(500); save("view2");
  stage.nextView(); run(500); save("view3");
  for (int s = 0; s < 9; ++s) checkTouch(3, s % 3, s / 3);
  hold(160, 120, 800); save("touch_center");
  hold(300, 220, 800); save("touch_corner");
  stage.toggleSolo(160, 120); run(300); check(stage.tileCount() == 1, "solo");
  hold(160, 120, 800); save("solo_touch");
  stage.toggleSolo(10, 10); check(stage.tileCount() == 9, "back from solo");
  if (argc > 2) {  // 動きの確認用: 指を動かしながら連番で保存
    for (int i = 0; i < 60; ++i) {
      const float a = i * 0.105f;
      hold(160 + 125 * cosf(a), 120 + 90 * sinf(a), 50);
      char f[16]; snprintf(f, sizeof f, "drag%02d", i); save(f);
    }
  }
  run(120000);  // 2分ぶん動かして破綻しないか見る
  save("after2min");
  puts("OK");
}
