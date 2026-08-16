#!/usr/bin/env bash
# Cardputer + Unit AudioPlayer(U197) MP3プレイヤー ビルド&書き込みスクリプト
#
# 使い方:
#   ./build.sh compile          コンパイルのみ
#   ./build.sh upload /dev/ttyACM0   書き込み(ポートは環境に応じて変更)
#   ./build.sh setup            初回セットアップ(コア/ライブラリ導入)まで一括実行
set -euo pipefail

SKETCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/cardputer_mp3_player"
FQBN="esp32:esp32:m5stack_cardputer"

cmd_setup() {
  # arduino-cliが無ければインストール(~/bin配下)
  if ! command -v arduino-cli >/dev/null 2>&1; then
    curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh -s -- -b "$HOME/bin"
    export PATH="$HOME/bin:$PATH"
  fi

  arduino-cli config init --overwrite
  # M5Stackボード(ESP32コア)のボードマネージャURLを登録
  arduino-cli config add board_manager.additional_urls \
    "https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json"

  arduino-cli core update-index
  arduino-cli core install esp32:esp32

  # 必要ライブラリ(依存のM5Unified/M5GFXも自動解決される)
  arduino-cli lib install "M5Cardputer"
  arduino-cli lib install "M5Unit-AudioPlayer"
}

cmd_compile() {
  arduino-cli compile --fqbn "$FQBN" "$SKETCH_DIR"
}

cmd_upload() {
  local port="${1:?ポートを指定してください 例: ./build.sh upload /dev/ttyACM0}"
  arduino-cli compile --fqbn "$FQBN" --upload -p "$port" "$SKETCH_DIR"
}

case "${1:-}" in
  setup)   cmd_setup ;;
  compile) cmd_compile ;;
  upload)  shift; cmd_upload "$@" ;;
  *)
    echo "使い方: $0 {setup|compile|upload <port>}" >&2
    exit 1
    ;;
esac
