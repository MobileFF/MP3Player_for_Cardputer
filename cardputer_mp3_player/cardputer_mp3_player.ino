/*
 * Cardputer + M5Stack Unit AudioPlayer (U197 / N9301) MP3プレイヤー
 * ------------------------------------------------------------
 * 【配線】
 *   Cardputer本体上部のGrove(Port A)ポートと、Unit AudioPlayerの
 *   Grove(HY2.0-4P)ポートを付属のGroveケーブルで直結するだけでOK。
 *   (GND-GND, 5V-5V, G1/G2がそのままUART RX/TXに割り当てられる)
 *
 *   Unit AudioPlayer側のmicroSDカードに再生したいMP3/WAVファイルを
 *   入れておくこと(Cardputer本体のSDではない点に注意)。
 *
 * 【必要ライブラリ】(Arduino Library Managerで検索してインストール)
 *   - M5Cardputer        https://github.com/m5stack/M5Cardputer
 *   - M5Unit-AudioPlayer  https://github.com/m5stack/M5Unit-AudioPlayer
 *   (依存: M5Unified, M5GFX も自動でインストールされます)
 *
 * 【操作方法】
 *   Enter / Space : 再生・一時停止トグル (数字入力中はEnterで曲番へジャンプ)
 *   ;              : 音量+
 *   .              : 音量-
 *   ,              : 前の曲
 *   /              : 次の曲
 *   `              : 停止
 *   Tab            : 再生モード切り替え(全曲/1曲/フォルダ/ランダム等)
 *   0-9            : 曲番号を入力(Enterで確定してジャンプ再生)
 *   Backspace      : 曲番号入力の取り消し
 *
 * ※ インストールされているM5Cardputerライブラリのバージョンによっては
 *   Fnレイヤー(矢印キー/ESC等の特殊割り当て)が実装されていないため、
 *   本スケッチはFnを使わず物理キーそのもの(; . , / `)で操作する設計にしている。
 */

#include "M5Cardputer.h"
#include <unit_audioplayer.hpp>

AudioPlayerUnit audioplayer;

// 再生モードの一覧(Tabキーで巡回)
static const play_mode_t kPlayModes[] = {
    AUDIO_PLAYER_MODE_ALL_LOOP,    AUDIO_PLAYER_MODE_SINGLE_LOOP, AUDIO_PLAYER_MODE_FOLDER_LOOP,
    AUDIO_PLAYER_MODE_RANDOM,      AUDIO_PLAYER_MODE_SINGLE_STOP, AUDIO_PLAYER_MODE_ALL_ONCE,
    AUDIO_PLAYER_MODE_FOLDER_ONCE,
};
static const char* kPlayModeNames[] = {
    "All Loop", "Single Loop", "Folder Loop", "Random", "Single Stop", "All Once", "Folder Once",
};
static const uint8_t kPlayModeCount = sizeof(kPlayModes) / sizeof(kPlayModes[0]);
uint8_t playModeIndex                = 0;

String numberEntry = "";  // 曲番号の入力バッファ

// 画面再描画の差分検出用キャッシュ
uint8_t  lastPlayStatus   = 0xFF;
uint8_t  lastVolume       = 0xFF;
uint16_t lastAudioNum     = 0xFFFF;
uint16_t lastTotalNum     = 0xFFFF;
uint8_t  lastPlayModeIdx  = 0xFF;
String   lastNumberEntry  = "\x01";  // 初回は必ず不一致にする
int16_t  lastBatteryLevel = -2;      // -1(取得不可)とも区別するため初期値は-2
bool     lastCharging     = false;
bool     firstDraw        = true;

uint32_t lastPollMs = 0;
const uint32_t kPollIntervalMs = 250;  // UART帯域(9600bps)を圧迫しないための問い合わせ間隔

uint32_t lastBatteryPollMs         = 0;
const uint32_t kBatteryPollIntervalMs = 2000;  // バッテリー残量はゆっくり更新で十分

void drawStaticUI() {
    auto& d = M5Cardputer.Display;
    d.fillScreen(BLACK);
    d.setTextDatum(top_left);
    d.setTextColor(CYAN, BLACK);
    d.setTextFont(&fonts::Font0);
    d.setTextSize(2);
    d.drawString("U197 MP3 Player", 4, 4);
    d.drawFastHLine(0, 24, d.width(), DARKGREY);

    d.setTextSize(1);
    d.setTextColor(WHITE, BLACK);
    d.drawString("Track", 4, 34);
    d.drawString("Status", 4, 56);
    d.drawString("Volume", 4, 78);
    d.drawString("Mode", 4, 100);

    d.drawFastHLine(0, d.height() - 22, d.width(), DARKGREY);
    d.setTextColor(DARKGREY, BLACK);
    d.drawString("Enter/Space:Play  ,/.:Prev/Next  ;/.:Vol+/-  Tab:Mode  `:Stop",
                 4, d.height() - 16);
}

// 画面右上にバッテリー残量(%)とアイコンを描画する
void drawBatteryIndicator(int16_t level, bool charging) {
    auto& d = M5Cardputer.Display;
    const int iconW = 22, iconH = 10, nubW = 2;
    const int x = d.width() - iconW - nubW - 4;
    const int y = 6;

    d.fillRect(d.width() - 66, 2, 66, 18, BLACK);

    uint16_t color = WHITE;
    d.setTextFont(&fonts::Font0);
    d.setTextSize(1);
    d.setTextDatum(top_right);
    if (level < 0) {
        d.setTextColor(DARKGREY, BLACK);
        d.drawString("--%", x - 4, 5);
    } else {
        color = (level <= 15) ? RED : (level <= 40) ? YELLOW : GREEN;
        d.setTextColor(color, BLACK);
        d.drawString(String(level) + "%", x - 4, 5);
    }
    d.setTextDatum(top_left);

    d.drawRect(x, y, iconW, iconH, WHITE);
    d.fillRect(x + iconW, y + 2, nubW, iconH - 4, WHITE);

    if (level >= 0) {
        int fillW = constrain((iconW - 4) * (int)level / 100, 0, iconW - 4);
        if (fillW > 0) d.fillRect(x + 2, y + 2, fillW, iconH - 4, color);
    }

    if (charging) {
        // 雷マーク代わりの小さな三角(充電中を示す)
        d.fillTriangle(x + iconW / 2 - 3, y + iconH - 1, x + iconW / 2 + 2, y + 1, x + iconW / 2 + 5,
                       y + iconH / 2, YELLOW);
    }
}

const char* statusText(uint8_t status) {
    switch (status) {
        case AUDIO_PLAYER_STATUS_PLAYING: return "> Playing";
        case AUDIO_PLAYER_STATUS_PAUSED: return "|| Paused";
        case AUDIO_PLAYER_STATUS_STOPPED: return "[] Stopped";
        default: return "? Unknown";
    }
}

void updateBatteryStatus() {
    int16_t level    = (int16_t)M5Cardputer.Power.getBatteryLevel();
    bool    charging = (M5Cardputer.Power.isCharging() == m5::Power_Class::is_charging);
    if (firstDraw || level != lastBatteryLevel || charging != lastCharging) {
        drawBatteryIndicator(level, charging);
        lastBatteryLevel = level;
        lastCharging     = charging;
    }
}

void refreshUI(uint8_t playStatus, uint8_t volume, uint16_t audioNum, uint16_t totalNum) {
    auto& d = M5Cardputer.Display;
    d.setTextFont(&fonts::Font0);
    d.setTextSize(1);

    if (firstDraw || audioNum != lastAudioNum || totalNum != lastTotalNum) {
        d.fillRect(70, 34, d.width() - 74, 12, BLACK);
        d.setTextColor(YELLOW, BLACK);
        d.drawString(String(audioNum) + " / " + String(totalNum), 70, 34);
    }

    if (firstDraw || playStatus != lastPlayStatus) {
        d.fillRect(70, 56, d.width() - 74, 12, BLACK);
        d.setTextColor(playStatus == AUDIO_PLAYER_STATUS_PLAYING ? GREEN : ORANGE, BLACK);
        d.drawString(statusText(playStatus), 70, 56);
    }

    if (firstDraw || volume != lastVolume) {
        d.fillRect(70, 78, d.width() - 74, 12, BLACK);
        d.setTextColor(WHITE, BLACK);
        d.drawString(String(volume), 70, 78);
        // 簡易ボリュームバー(0-30想定、レンジ外でもクリップして描画)
        int barW = constrain((int)volume, 0, 30) * 4;
        d.fillRect(110, 79, 120, 8, BLACK);
        d.drawRect(110, 79, 122, 8, DARKGREY);
        d.fillRect(111, 80, barW, 6, CYAN);
    }

    if (firstDraw || playModeIndex != lastPlayModeIdx) {
        d.fillRect(70, 100, d.width() - 74, 12, BLACK);
        d.setTextColor(MAGENTA, BLACK);
        d.drawString(kPlayModeNames[playModeIndex], 70, 100);
    }

    if (firstDraw || numberEntry != lastNumberEntry) {
        d.fillRect(0, d.height() - 40, d.width(), 16, BLACK);
        if (numberEntry.length() > 0) {
            d.setTextColor(YELLOW, BLACK);
            d.drawString("Jump to track: " + numberEntry + "_", 4, d.height() - 40);
        }
    }

    lastPlayStatus  = playStatus;
    lastVolume      = volume;
    lastAudioNum    = audioNum;
    lastTotalNum    = totalNum;
    lastPlayModeIdx = playModeIndex;
    lastNumberEntry = numberEntry;
    firstDraw       = false;
}

void togglePlayPause() {
    if (audioplayer.checkPlayStatus() == AUDIO_PLAYER_STATUS_PLAYING) {
        audioplayer.pauseAudio();
    } else {
        audioplayer.playAudio();
    }
}

void handleKeyboard() {
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;

    auto state = M5Cardputer.Keyboard.keysState();

    if (state.enter) {
        if (numberEntry.length() > 0) {
            uint16_t idx = numberEntry.toInt();
            if (idx > 0) audioplayer.playAudioByIndex(idx);
            numberEntry = "";
        } else {
            togglePlayPause();
        }
        return;
    }

    if (state.space) {
        togglePlayPause();
        return;
    }

    if (state.del) {
        if (numberEntry.length() > 0) numberEntry.remove(numberEntry.length() - 1);
        return;
    }

    if (state.tab) {
        playModeIndex = (playModeIndex + 1) % kPlayModeCount;
        audioplayer.setPlayMode(kPlayModes[playModeIndex]);
        return;
    }

    // このライブラリバージョンには矢印/ESC専用フラグが無いため、
    // 対応する物理キーの文字そのもの(; . , / `)で判定する。
    for (auto c : state.word) {
        switch (c) {
            case ';': audioplayer.increaseVolume(); break;
            case '.': audioplayer.decreaseVolume(); break;
            case ',': audioplayer.previousAudio(); break;
            case '/': audioplayer.nextAudio(); break;
            case '`':
                audioplayer.stopAudio();
                numberEntry = "";
                break;
            default:
                if (c >= '0' && c <= '9' && numberEntry.length() < 4) {
                    numberEntry += c;
                }
                break;
        }
    }
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);

    drawStaticUI();
    M5Cardputer.Display.setTextColor(WHITE, BLACK);
    M5Cardputer.Display.drawString("Connecting to Unit AudioPlayer...", 4, 120);

    int8_t rxPin = M5.getPin(m5::pin_name_t::port_a_pin1);
    int8_t txPin = M5.getPin(m5::pin_name_t::port_a_pin2);
    while (!audioplayer.begin(&Serial1, rxPin, txPin)) {
        delay(500);
    }

    audioplayer.setVolume(15);
    audioplayer.setPlayMode(kPlayModes[playModeIndex]);

    drawStaticUI();
    lastTotalNum = audioplayer.getTotalAudioNumber();
    refreshUI(audioplayer.checkPlayStatus(), audioplayer.getVolume(), audioplayer.getCurrentAudioNumber(),
              lastTotalNum);
    updateBatteryStatus();
    lastBatteryPollMs = millis();
}

void loop() {
    M5Cardputer.update();
    audioplayer.update();

    handleKeyboard();

    uint32_t now = millis();
    if (now - lastPollMs >= kPollIntervalMs) {
        lastPollMs = now;
        uint8_t  playStatus = audioplayer.checkPlayStatus();
        uint8_t  volume     = audioplayer.getVolume();
        uint16_t audioNum   = audioplayer.getCurrentAudioNumber();
        uint16_t totalNum   = audioplayer.getTotalAudioNumber();
        refreshUI(playStatus, volume, audioNum, totalNum);
    }

    if (now - lastBatteryPollMs >= kBatteryPollIntervalMs) {
        lastBatteryPollMs = now;
        updateBatteryStatus();
    }
}
