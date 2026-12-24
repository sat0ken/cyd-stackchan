# cyd-stackchan

ESP32-2432S028R(通称 CYD / Cheap Yellow Display、2.8インチ)に、複数のスタックチャンの顔を並べて表示するファームウェアです。

![画面プレビュー(PCで描画したもの)](docs/preview.png)

顔たちはまばたきや視線移動をしながら順番におしゃべりし、ほかの顔は話している顔のほうを見ます。

## 画面と操作

| 操作 | 動き |
|---|---|
| 顔をタップ | 表情が切り替わり、ひとこと話す |
| 顔を長押し(0.6秒) | その顔だけ全画面表示。もう一度長押しで戻る |
| 背面の BOOT ボタン | 4人(1〜4番) → 4人(5〜8番) → 9人 の順に切り替え |

顔のパーツは、すべてスタックチャン公式ライブラリ [m5stack-avatar](https://github.com/stack-chan/m5stack-avatar) のものです。

| 番号 | 公式ライブラリでの名前 | 背景色 |
|---|---|---|
| 1・2・7 | `Face`(標準の顔) | 黒・オレンジ・青 |
| 3・9 | `SimpleFace` | ミント・黄 |
| 4 | `OmegaFace` | ピンク |
| 5 | `GirlyFace` | クリーム |
| 6 | `DoggyFace` | 茶 |
| 8 | `GirlyFace2` | ラベンダー |

## 書き込み方

[PlatformIO](https://platformio.org/) を使います。CYD を USB でつないで、次を実行します。

```bash
pio run -e cyd -t upload
```

書き込みが始まらないときは、BOOT を押しながら RESET を押して離し、もう一度実行してください。

### 基板の種類

データシートの液晶は ILI9341 ですが、ST7789 を載せた派生基板(USB端子が2つのものに多い)もあります。色や向きがおかしいときは、こちらを試してください。

```bash
pio run -e cyd_st7789 -t upload
```

## GitHub Actions でのビルド

プルリクエスト、`main` へのプッシュ、手動実行(Actions タブ → Build firmware → Run workflow)で、両方の基板向けにビルドします。

できたファームは、実行結果ページの Artifacts からダウンロードできます。zip の中の `.bin` は一体型なので、`0x0` 番地にそのまま書き込めます。

```bash
esptool --chip esp32 write-flash 0x0 cyd-stackchan-cyd.bin
```

## カスタマイズ

- 顔の種類・色・タップ時のセリフ: `src/Characters.hpp` の `kCharacters`(9人を前提に画面を組んでいるので、数を変えるときは `src/Stage.hpp` の `nextView` / `charAt` も直してください)
- おしゃべりのセリフ: `src/Stage.hpp` の `lines`
- ピン番号・タッチ補正値: `src/CydDisplay.hpp`

## ファイル構成

| ファイル | 役割 |
|---|---|
| `src/main.cpp` | 初期化、タッチとボタンの処理 |
| `src/CydDisplay.hpp` | 液晶(ILI9341 / ST7789)、タッチ(XPT2046)、バックライト |
| `src/Characters.hpp` | 顔の一覧と、公式パーツの配置 |
| `src/Stage.hpp` | レイアウト、会話、表情、縮小描画 |
| `tools/preview/` | 同じ描画コードを PC で動かして画像に書き出す確認用ツール |

## 利用しているもの

- m5stack-avatar (MIT, Shinya Ishikawa)
- M5GFX / M5Unified (MIT, M5Stack)
- ピン定義と ILI9341 初期化コマンド: LovyanGFX (FreeBSD License, lovyan03)
