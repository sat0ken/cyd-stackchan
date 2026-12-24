// 実機と同じ Stage を PC で動かし、画面を PPM 画像として書き出す確認用プログラム
#include <M5GFX.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../../src/Stage.hpp"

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

int main(int argc, char** argv) {
  dir = argc > 1 ? argv[1] : ".";
  if (!stage.begin(now_ms, 12345)) return 1;
  run(1000); save("view1");
  stage.tap(240, 60, now_ms); run(200); save("view1_tap");
  stage.nextView(); run(500); save("view2");
  stage.tap(80, 180, now_ms); run(900); save("view2_tap");
  stage.nextView(); run(500); save("view3");
  for (int i = 0; i < 9; ++i) stage.tap(i % 3 * 107 + 50, i / 3 * 80 + 40, now_ms);
  run(900);
  const char* n[] = {"happy", "angry", "sad", "doubt", "sleepy"};
  for (int e = 0; e < 5; ++e) {
    save((std::string("exp_") + n[e]).c_str());
    for (int i = 0; i < 9; ++i) stage.tap(i % 3 * 107 + 50, i / 3 * 80 + 40, now_ms);
    run(900);
  }
  stage.longPress(280, 200); run(300); save("solo");
  stage.longPress(10, 10);
  if (stage.tileCount() != 9) { puts("NG: long press did not return"); return 1; }
  run(120000);  // 2分ぶん動かして破綻しないか見る
  save("after2min");
  puts("OK");
}
