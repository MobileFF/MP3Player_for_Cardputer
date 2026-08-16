# Cardputer MP3 Player

M5Stack **Cardputer** と **Unit AudioPlayer (U197 / N9301)** を組み合わせた、
microSDカード内のMP3/WAVファイルを再生するシンプルなミュージックプレイヤーです。

![platform](https://img.shields.io/badge/platform-M5Stack%20Cardputer-orange)
![framework](https://img.shields.io/badge/framework-Arduino%20(ESP32)-blue)
![license](https://img.shields.io/badge/license-MIT-green)

## 特徴

- Cardputerの物理キーボードだけで再生・音量・曲送り・再生モードを操作
- 曲番号を直接入力してジャンプ再生
- トラック番号 / 再生状態 / 音量 / 再生モード / バッテリー残量を画面に表示
- 差分描画による画面ちらつきの抑制

## 必要なハードウェア

- [M5Stack Cardputer](https://docs.m5stack.com/en/core/Cardputer)
- [M5Stack Unit AudioPlayer (U197 / N9301)](https://docs.m5stack.com/en/unit/Unit-AudioPlayer)
- microSDカード(Unit AudioPlayer側に挿入し、再生したいMP3/WAVを格納)

## 配線

Cardputer本体上部のGrove(Port A)ポートと、Unit AudioPlayerのGrove(HY2.0-4P)ポートを
付属のGroveケーブルで直結するだけです。GND-GND, 5V-5V に加えて G1/G2 がそのまま
UARTのRX/TXに割り当てられます。

> **注意**: 再生対象のMP3/WAVファイルは **Unit AudioPlayer側のmicroSDカード** に
> 入れてください(Cardputer本体のSDスロットではありません)。

## 必要なライブラリ

Arduino Library Managerで以下をインストールしてください。

- [M5Cardputer](https://github.com/m5stack/M5Cardputer)
- [M5Unit-AudioPlayer](https://github.com/m5stack/M5Unit-AudioPlayer)

依存ライブラリの `M5Unified` / `M5GFX` は自動的に解決・インストールされます。

## ビルド & 書き込み

同梱の `build.sh` から [arduino-cli](https://arduino.github.io/arduino-cli/) を使って
セットアップ・コンパイル・書き込みができます。

```bash
# 初回セットアップ(ESP32コア+必要ライブラリの導入)
./build.sh setup

# コンパイルのみ
./build.sh compile

# コンパイル&書き込み(ポートは環境に応じて変更)
./build.sh upload /dev/ttyACM0
```

Arduino IDEを使う場合は `cardputer_mp3_player/cardputer_mp3_player.ino` を開き、
ボードに `M5Cardputer` を選択して書き込んでください。

## 操作方法

| キー          | 機能                                             |
|---------------|--------------------------------------------------|
| Enter / Space | 再生・一時停止トグル(数字入力中はEnterで曲番へジャンプ) |
| `;`           | 音量 +                                            |
| `.`           | 音量 -                                            |
| `,`           | 前の曲                                            |
| `/`           | 次の曲                                            |
| `` ` ``       | 停止                                              |
| Tab           | 再生モード切り替え(全曲/1曲/フォルダ/ランダム等)  |
| 0-9           | 曲番号を入力(Enterで確定してジャンプ再生)         |
| Backspace     | 曲番号入力の取り消し                              |

> インストールされている M5Cardputer ライブラリのバージョンによっては
> Fnレイヤー(矢印キー/ESC等の特殊割り当て)が実装されていないため、
> 本スケッチはFnを使わず物理キーそのもの(`; . , / \``)で操作する設計にしています。

## ディレクトリ構成

```
.
├── build.sh                                 # arduino-cliによるビルド/書き込みスクリプト
└── cardputer_mp3_player/
    └── cardputer_mp3_player.ino             # メインスケッチ
```

## ライセンス

[MIT License](LICENSE)
