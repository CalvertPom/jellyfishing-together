#pragma once
#include <Arduino.h>

// 抓水母 JellyFishing —— 与既有赛博鱼缸 / PocketReef 完全一致的接线
#define TFT_SCLK   12
#define TFT_MOSI   11
#define TFT_DC      9
#define TFT_RST     8
#define TFT_CS     10
#define TFT_BL     -1        // BL 接 3V3 常亮
#define PIN_BOOT    0

#define TFT_W      240
#define TFT_H      240
#define TFT_ROTATION 0
#define TFT_SPI_SPEED 40000000
#define FRAME_MS      40     // 25 FPS

#define AP_SSID "JellyFishTank"

#define BSWAP16(v) ((uint16_t)(((uint16_t)(v) >> 8) | ((uint16_t)(v) << 8)))

// 精灵调色板速查（索引同 sprites.h）
#define C_TRANSPARENT 0
#define C_YELLOW      1
#define C_YDARK       2
#define C_WHITE       3
#define C_PUPIL       4
#define C_CYAN        5
#define C_BLUE        6
#define C_PINK        7
#define C_GREEN       8
#define C_ORANGE      9
#define C_PBODY      10   // 派大星 亮粉
#define C_PDARK      11   // 派大星 深粉
#define C_LIME       12   // 沙滩短裤 酸橙绿
#define C_VIOLET     13   // 短裤紫斑
#define C_BAMBOO     14   // 竹竿
#define C_KNOT       15   // 竹节
#define C_MANTA      16   // 蝠鲼蓝
#define C_FISH       17   // 小鱼黄
#define C_HIGHLIGHT  18   // 派大星浅粉高光
#define C_PURPLE     19   // 紫（水母/章鱼）
#define C_LIMEJ      20   // 黄绿（水母）
