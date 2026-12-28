# cyd-stackchan

ESP32-2432S028R(通称 CYD / Cheap Yellow Display、2.8インチ)に、複数のスタックチャンの顔を並べて表示するファームウェアです。

![画面プレビュー(PCで描画したもの)](docs/preview.png)

顔たちはまばたきや視線移動をしながら順番におしゃべりし、ほかの顔は話している顔のほうを見ます。

## 画面と操作

| 操作 | 動き |
|---|---|
| 顔にタッチ | その顔がびっくりする。ほかの顔はタッチした場所を向き、指を動かすと追いかける |
| 顔をダブルタップ | その顔だけ全画面表示。もう一度ダブルタップで戻る |
| 背面の BOOT ボタン | 4人(1〜4番) → 4人(5〜8番) → 9人 の順に切り替え |

顔は9つとも、スタックチャン公式ライブラリ [m5stack-avatar](https://github.com/stack-chan/m5stack-avatar) の標準の顔(`Face`)です。背景色で見分けられます。

- 1〜4番: 黒・オレンジ・ミント・ピンク
- 5〜8番: 青・クリーム・ラベンダー・赤
- 9番: 黄

## ケース

スタックチャン公式の台座に傾けて載せる、3Dプリント用のケースがあります。印刷データと組み立て方は [`case/`](case/README.md) を見てください。

![ケース](docs/case.png)

## 書き込み方

[PlatformIO](https://platformio.org/) を使います。CYD を USB でつないで、次を実行します。

```bash
pio run -e cyd -t upload
```

書き込みが始まらないときは、BOOT を押しながら RESET を押して離し、もう一度実行してください。

### タッチの反応がおかしいとき

シリアルモニタ(115200bps)に、触れたと判定した座標 `touch (x, y)` と、直近5秒で最も強く押された時の生値 `touch raw ...` が出ます。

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

- 色: `src/Characters.hpp` の `kCharacters`(9人を前提に画面を組んでいるので、数を変えるときは `src/Stage.hpp` の `nextView` / `charAt` も直してください)
- おしゃべりのセリフ: `src/Stage.hpp` の `lines`
- ピン番号・タッチ補正値: `src/CydDisplay.hpp`

## ファイル構成

| ファイル | 役割 |
|---|---|
| `src/main.cpp` | 初期化、タッチとボタンの処理 |
| `src/CydDisplay.hpp` | 液晶(ILI9341 / ST7789)、タッチ(XPT2046)、バックライト |
| `src/TouchFilter.hpp` | タッチICとの通信手順と、触れているかどうかの判定 |
| `src/Characters.hpp` | 顔の色の一覧と、公式パーツの描画 |
| `src/Stage.hpp` | レイアウト、会話、表情、縮小描画 |
| `case/` | ケースの印刷データ(3MF / STL / STEP) |
| `tools/preview/` | 同じ描画コードを PC で動かして画像に書き出す確認用ツール |

## 利用しているもの

- m5stack-avatar (MIT, Shinya Ishikawa)
- ケースの台座 `feet_SG90`: [stack-chan](https://github.com/stack-chan/stack-chan) (Apache License 2.0)
- M5GFX / M5Unified (MIT, M5Stack)
- ピン定義、ILI9341 初期化コマンド、タッチの判定式: LovyanGFX (FreeBSD License, lovyan03)
