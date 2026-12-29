/*
 * 抓水母 JellyFishing —— ESP32-S3-N16R8 + ST7789 240x240（BL 接 3V3，无触摸）
 * 纯黑底 + 像素精灵（透明键 = 索引 0），供分光棱镜悬浮虚像使用。
 * 手机连热点 JellyFishTank -> http://192.168.4.1：
 *   一个「召唤水母潮」按钮 + 四个角色按钮（各自 跳跃 / 挥网）。
 *
 * 抄网按现实捕蝶抄网建模：长竹柄 + 金属箍 + 大圆环 + 圆筒形圆底深网袋 + 细网格。
 * 环平面垂直于柄（侧视为短椭圆），网袋沿环法线方向伸出；袋不是刚体，
 * 它的摆角以杆方向为基准，用弹簧-阻尼叠加「重力下垂 + 跑动后飘 + 挥网惯性滞后」，
 * 并被约束在杆的 ±75° 内，因此不会从环的侧面长出来。命中点取在网袋内部，
 * 捕捉姿势由握杆手臂 + 杆角 + 袋角共同表现。
 *
 * 背景生物按真实运动：蝠鲼胸鳍上下拍翼（4 帧，下压前冲、上扬滑翔）、章鱼外套膜
 * 喷水脉动（膨胀吸水近乎停住 / 收缩喷射前窜，3 帧）、小鱼 S 形行波摆尾（3 帧，成群错落）。
 * 朝向约定：精灵一律头朝右，dir<0 时水平翻转；dir 由实际速度符号推导（有符号类型），
 * 且同种个体的帧相位随机错开，因此相向而行的两只不会保持同一姿势。
 *
 * 交互：跳跃按钮让角色跳起的同时挥网；挥网按钮 3 秒冷却；水母路过时偶尔自动挥一次网
 * （随机 60~95 秒冷却，绝不每次遇到都挥），平常两人只举网在底层走动。
 */
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <esp_heap_caps.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "config.h"
#include "sprites.h"
#include "web.h"

Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
WebServer server(80);
Preferences prefs;

static uint16_t* fb = nullptr;

// ---------------- 画面常量 ----------------
#define GROUND_Y      196          // 底层角色精灵顶端（26x32 -> 底边 228）
#define ROD_LEN       26           // 竹柄长度
#define HOOP_R         8           // 圆环半径（长轴，直径 16px）
#define BAG_DEP       18           // 软网袋深度（约 1.1 倍环径，现实捕蝶网是深袋）
#define CATCH_R       15           // 命中半径（网袋内部到水母中心）
#define SWING_MS      480
#define BTN_SWING_CD  3000           // 按钮激活挥网的冷却（ms）
#define AUTO_SWING_CD 60000          // 自动挥网最小冷却 1 分钟，触发后随机 60~95 秒
#define JUMP_V        190.0f       // 起跳初速（px/s）
#define GRAVITY       460.0f
#define WAVE_Y_MIN    138          // 水母潮高度：站着够得着 / 跳起够得着
#define WAVE_Y_MAX    186
#define MAX_JELLY     16
#define MAX_PART      40
#define MAX_BUBBLE    10
#define MAX_SWIM      10

static const uint8_t* const JELLY_SPR[6][4] = {
  {J_CYAN_0_SPR,   J_CYAN_1_SPR,   J_CYAN_2_SPR,   J_CYAN_3_SPR},
  {J_BLUE_0_SPR,   J_BLUE_1_SPR,   J_BLUE_2_SPR,   J_BLUE_3_SPR},
  {J_PINK_0_SPR,   J_PINK_1_SPR,   J_PINK_2_SPR,   J_PINK_3_SPR},
  {J_ORANGE_0_SPR, J_ORANGE_1_SPR, J_ORANGE_2_SPR, J_ORANGE_3_SPR},
  {J_PURPLE_0_SPR, J_PURPLE_1_SPR, J_PURPLE_2_SPR, J_PURPLE_3_SPR},
  {J_LIME_0_SPR,   J_LIME_1_SPR,   J_LIME_2_SPR,   J_LIME_3_SPR},
};
static const uint8_t* const HERO_SPR[2][2] = {
  {SPONGEBOB_0_SPR, SPONGEBOB_1_SPR},
  {PATRICK_0_SPR,   PATRICK_1_SPR},
};
// 0=蝠鲼(4 帧拍翼) 1=小鱼(3 帧摆尾) 2=章鱼(3 帧喷水脉动)
static const uint8_t* const SWIM_SPR[3][4] = {
  {MANTA_0_SPR, MANTA_1_SPR, MANTA_2_SPR, MANTA_3_SPR},
  {FISH_0_SPR,  FISH_1_SPR,  FISH_2_SPR,  nullptr},
  {OCTOPUS_0_SPR, OCTOPUS_1_SPR, OCTOPUS_2_SPR, nullptr},
};
static const uint8_t SWIM_NFR[3] = {4, 3, 3};
static const int SWIM_W[3] = {44, 18, 26}, SWIM_H[3] = {22, 10, 24};

struct Jelly   { bool on; float x, y, vx, phase; uint8_t tone, contract, wig; };
struct Part    { bool on; float x, y, vx, vy; uint16_t life; uint8_t col; };
struct Bubble  { float x, y, v; };
// dir 必须是有符号类型：-1 需要真的为负，否则 blit 的翻转判断永远不成立
struct Swimmer { bool on; float x, y, vx; uint8_t type; int8_t dir; uint32_t t0; uint16_t phase; };

static Jelly jellies[MAX_JELLY];
static Part parts[MAX_PART];
static Bubble bubbles[MAX_BUBBLE];
static Swimmer swimmers[MAX_SWIM];

// 角色：只在底层自主跑动，跳跃由手机按钮触发
static float pX[2] = {56, 158};
static float pV[2] = {32, -27};
static float pY[2] = {GROUND_Y, GROUND_Y};
static float pVY[2] = {0, 0};
static bool pAir[2] = {false, false};
static int pFacing[2] = {1, -1};
static uint8_t pFrame[2] = {0, 0};
static uint32_t pFrameT[2] = {0, 0}, pDecide[2] = {0, 0};

// 抄网：杆角（刚体）与网袋摆角（柔性）分开，绘制与命中判定共用同一坐标
static float netAngle[2] = {-150.0f, -30.0f};   // 竹柄角度（度，屏幕坐标）
static float bagAng[2]   = {-125.0f, -55.0f};   // 网袋摆角（度，绝对角；以杆方向为基准）
static float bagVel[2]   = {0.0f, 0.0f};
static int netHX[2], netHY[2], netCX[2], netCY[2], netTipX[2], netTipY[2];
static bool netActive[2] = {false, false};

static uint32_t swingStart[2] = {0, 0};
static bool swinging[2] = {false, false};
static uint32_t lastBtnSwing[2]  = {0, 0};            // 挥网按钮 3 秒冷却
static uint32_t nextAutoSwing[2] = {60000, 75000};    // 开机 1 分钟后才可能自动挥网，两人错开
static uint32_t lastAutoCheck = 0;
static int score[2] = {0, 0};
static uint32_t caughtTotal = 0, missedTotal = 0;
static volatile int pendingWave = 0;
static volatile bool pendingSwing[2] = {false, false};
static volatile bool pendingJump[2] = {false, false};

// ---------------- 基础绘图（RGB565 大端） ----------------
inline uint16_t col(uint8_t r, uint8_t g, uint8_t b) {
  return BSWAP16((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}
inline void px(int x, int y, uint16_t c) {
  if (x < 0 || y < 0 || x >= TFT_W || y >= TFT_H) return;
  fb[(int32_t)y * TFT_W + x] = c;
}
inline void px(int x, int y, uint8_t idx) { px(x, y, SPR_PALETTE[idx]); }

inline void blit(const uint8_t* spr, int w, int h, int x0, int y0, bool flip = false) {
  for (int y = 0; y < h; y++) {
    int yy = y0 + y;
    if (yy < 0 || yy >= TFT_H) continue;
    const uint8_t* row = spr + y * w;
    for (int x = 0; x < w; x++) {
      uint8_t c = flip ? row[w - 1 - x] : row[x];
      if (!c) continue;                 // 透明底色
      int xx = x0 + x;
      if (xx < 0 || xx >= TFT_W) continue;
      fb[(int32_t)yy * TFT_W + xx] = SPR_PALETTE[c];
    }
  }
}

inline void line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    px(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}
inline void line(int x0, int y0, int x1, int y1, uint8_t idx) { line(x0, y0, x1, y1, SPR_PALETTE[idx]); }

inline void circle(int cx, int cy, int r, uint16_t c) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    px(cx + x, cy + y, c); px(cx - x, cy + y, c);
    px(cx + x, cy - y, c); px(cx - x, cy - y, c);
    px(cx + y, cy + x, c); px(cx - y, cy + x, c);
    px(cx + y, cy - x, c); px(cx - y, cy - x, c);
    y++;
    if (err < 0) err += 2 * y + 1;
    else { x--; err += 2 * (y - x) + 1; }
  }
}

// 3x5 数字字体（用于计分）
static const uint8_t DIGITS[10][5] = {
  {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
  {7,4,7,1,7}, {7,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}, {7,5,7,1,7},
};
inline void digits(int n, int x, int y, int scale, uint8_t idx) {
  if (n > 99) n = 99;
  int d[2] = {n / 10, n % 10};
  for (int k = 0; k < 2; k++) {
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < 3; c++)
        if (DIGITS[d[k]][r] & (4 >> c))
          for (int sy = 0; sy < scale; sy++)
            for (int sx = 0; sx < scale; sx++)
              px(x + (k * 4 + c) * scale + sx, y + r * scale + sy, idx);
  }
}

// ---------------- 场景元素 ----------------
static void drawSeaweed(uint32_t ms) {
  const int xs[5] = {10, 30, 118, 210, 230};
  float t = ms * 0.001f;
  for (int i = 0; i < 5; i++) {
    int baseY = 239;
    int topY = 148 + (i % 3) * 18;
    int prevX = xs[i], prevY = baseY;
    for (int y = baseY; y >= topY; y -= 3) {
      float k = (float)(baseY - y) / (baseY - topY);
      int x = xs[i] + (int)(sinf(t * 1.1f + i * 1.7f + k * 2.2f) * 7.0f * k);
      line(prevX, prevY, x, y, SPR_PALETTE[C_GREEN]);
      prevX = x; prevY = y;
    }
  }
}

static void drawBubbles(uint32_t ms) {
  for (int i = 0; i < MAX_BUBBLE; i++) {
    int y = (int)bubbles[i].y;
    if (y < 6 || y > 239) continue;
    circle((int)bubbles[i].x, y, 2, SPR_PALETTE[C_CYAN]);
    px((int)bubbles[i].x - 1, y - 1, SPR_PALETTE[C_WHITE]);
  }
}

// 背景生物：帧按各自物种的运动周期选择，phase 让同种个体不同步
static int swimFrame(const Swimmer& s, uint32_t ms) {
  uint32_t el = (ms - s.t0) + s.phase;
  if (s.type == 0) return (el / 260) % 4;        // 蝠鲼拍翼 ~1.04s
  if (s.type == 1) return (el / 75) % 3;         // 小鱼尾摆 ~0.225s
  return (el / 300) % 3;                         // 章鱼喷水脉动 ~0.9s
}

static void drawSwimmers(uint32_t ms) {
  for (int i = 0; i < MAX_SWIM; i++) {
    Swimmer& s = swimmers[i];
    if (!s.on) continue;
    int fr = swimFrame(s, ms);
    // 拍翼（俯视 z 方向）与喷水推进都是沿前进方向的力，不做画面上下起伏
    blit(SWIM_SPR[s.type][fr], SWIM_W[s.type], SWIM_H[s.type],
         (int)s.x, (int)s.y, s.dir < 0);   // dir 为 int8_t，-1 时真正镜像
  }
}

static void drawJellies(uint32_t ms) {
  for (int i = 0; i < MAX_JELLY; i++) {
    Jelly& j = jellies[i];
    if (!j.on) continue;
    blit(JELLY_SPR[j.tone][j.contract * 2 + j.wig], 18, 22, (int)j.x, (int)j.y);
  }
}

static void drawParticles() {
  for (int i = 0; i < MAX_PART; i++) {
    Part& p = parts[i];
    if (!p.on) continue;
    px((int)p.x, (int)p.y, SPR_PALETTE[p.col]);
    px((int)p.x + 1, (int)p.y, SPR_PALETTE[p.col]);
    px((int)p.x, (int)p.y + 1, SPR_PALETTE[p.col]);
  }
}

// 握杆手臂：肩 -> 手，捕捉姿势随手部高度与杆角变化
static void drawArm(int who) {
  int sx = (int)pX[who] + (pFacing[who] > 0 ? 18 : 8);
  int sy = (int)pY[who] + 9;
  uint8_t c = who == 0 ? C_YELLOW : C_PBODY;
  line(sx, sy, netHX[who], netHY[who], c);
  line(sx, sy + 1, netHX[who], netHY[who] + 1, c);
}

// 捕蝶抄网：竹柄 + 金属箍 + 大圆环为刚体；圆筒形圆底软网袋箍在环上甩动。
// 袋的局部坐标是斜坐标：u 轴沿 bagAng（袋深方向），v 轴垂直于杆（与环长轴一致），
// 所以袋口永远贴在环上，袋身随重力/阻力偏转而弯曲，符合现实软布袋。
static void drawNet(int who) {
  const uint16_t METAL = col(186, 206, 218);   // 金属箍
  const uint16_t MESH  = col(104, 164, 190);   // 细密纱布网眼
  const uint16_t EDGE  = SPR_PALETTE[C_WHITE]; // 袋口缝线/轮廓
  int hx = netHX[who], hy = netHY[who];
  float a = netAngle[who] * 0.0174533f;
  float ca = cosf(a), sa = sinf(a);
  int x0, y0, x1, y1;
  // 刚体局部坐标：u 沿杆，v 垂直杆
  auto L = [&](float u0, float v0, float u1, float v1, uint16_t c) {
    x0 = hx + (int)(u0 * ca - v0 * sa); y0 = hy + (int)(u0 * sa + v0 * ca);
    x1 = hx + (int)(u1 * ca - v1 * sa); y1 = hy + (int)(u1 * sa + v1 * ca);
    line(x0, y0, x1, y1, c);
  };
  // 竹柄（2px）+ 三道竹节
  L(0, 0, ROD_LEN, 0, SPR_PALETTE[C_BAMBOO]);
  L(0, 1, ROD_LEN, 1, SPR_PALETTE[C_BAMBOO]);
  for (int u = 8; u <= 24; u += 8) L(u, -1, u, 2, SPR_PALETTE[C_KNOT]);
  // 杆端金属箍（套筒）：现实捕蝶网的环就是靠它固定在柄上
  L(ROD_LEN - 4, -2, ROD_LEN + 1, -2, METAL);
  L(ROD_LEN - 4,  2, ROD_LEN + 1,  2, METAL);
  for (int u = ROD_LEN - 4; u <= ROD_LEN + 1; u += 2) L(u, -2, u, 2, METAL);
  // 大圆环：环平面垂直于柄，侧视为短椭圆（短轴沿杆 3px，长轴垂直杆 HOOP_R）
  const int HC = ROD_LEN + 2;
  for (int k = 0; k < 24; k++) {
    float t0 = k * 0.2617994f, t1 = (k + 1) * 0.2617994f;
    L(HC + 3 * cosf(t0), HOOP_R * sinf(t0),
      HC + 3 * cosf(t1), HOOP_R * sinf(t1), EDGE);
  }
  // 软网袋斜坐标：u 沿 bagAng，v 沿环长轴（垂直于杆）
  int cx = netCX[who], cy = netCY[who];
  float b = bagAng[who] * 0.0174533f;
  float ubx = cosf(b), uby = sinf(b);
  float vbx = -sa,     vby = ca;
  auto B = [&](float u, float v, int& x, int& y) {
    x = cx + (int)(u * ubx + v * vbx);
    y = cy + (int)(u * uby + v * vby);
  };
  auto LB = [&](float u0, float v0, float u1, float v1, uint16_t c) {
    B(u0, v0, x0, y0); B(u1, v1, x1, y1);
    line(x0, y0, x1, y1, c);
  };
  auto PATH = [&](const float pts[][2], int n, uint16_t c) {
    for (int k = 0; k + 1 < n; k++) LB(pts[k][0], pts[k][1], pts[k + 1][0], pts[k + 1][1], c);
  };
  // 袋身：从环口等宽出发，缓收成圆筒，末端是不尖的半圆袋底
  static const float TOP[5][2]   = {{0, -HOOP_R}, {4, -8}, {8, -7}, {12, -6}, {15, -4}};
  static const float BOT[5][2]   = {{0,  HOOP_R}, {4,  8}, {8,  7}, {12,  6}, {15,  4}};
  static const float ROUND[5][2] = {{15, -4}, {17, -3}, {18, 0}, {17, 3}, {15, 4}};
  PATH(TOP, 5, EDGE); PATH(BOT, 5, EDGE); PATH(ROUND, 5, EDGE);
  // 环向横筋（三段折线近似圆筒截面的弧，而非平面直线）
  for (int k = 0; k < 3; k++) {
    float u = 4.0f + k * 4.0f, half = 8.0f - k;
    LB(u - 1, -half, u + 1, 0, MESH);
    LB(u + 1, 0, u - 1, half, MESH);
  }
  // 纵向缝合线（向袋底汇聚）
  LB(0, 0, 15, 0, MESH);
  LB(0, -5, 15, -3.5f, MESH);
  LB(0,  5, 15,  3.5f, MESH);
  if (netActive[who]) {
    px(netTipX[who], netTipY[who], EDGE);
    px(netTipX[who] + 1, netTipY[who], EDGE);
  }
}

static void drawHud() {
  digits(score[0], 8, 8, 2, C_YELLOW);
  digits(score[1], 214, 8, 2, C_PINK);
  for (int i = 0; i < 4; i++) {
    px(8 + i, 22, swinging[0] ? SPR_PALETTE[C_YDARK] : SPR_PALETTE[C_YELLOW]);
    px(228 + i, 22, swinging[1] ? SPR_PALETTE[C_PBODY] : SPR_PALETTE[C_WHITE]);
  }
}

// ---------------- 游戏逻辑 ----------------
static int countJellies() {
  int n = 0;
  for (int i = 0; i < MAX_JELLY; i++) n += jellies[i].on ? 1 : 0;
  return n;
}
static int freeJelly() {
  for (int i = 0; i < MAX_JELLY; i++) if (!jellies[i].on) return i;
  return -1;
}
static void addJelly(float x, float y, uint8_t tone, float vx) {
  int i = freeJelly();
  if (i < 0) return;
  Jelly& j = jellies[i];
  j.on = true; j.x = x; j.y = y; j.vx = vx;
  j.phase = random(0, 628) * 0.01f; j.tone = tone;
  j.contract = 0; j.wig = 0;
}
// 一个「召唤水母潮」：多只水母在中下底层、两人够得着/跳起够得着的高度飘过
static void spawnWave(int n) {
  if (n < 1) n = 1;
  if (n > MAX_JELLY) n = MAX_JELLY;
  for (int k = 0; k < n; k++) {
    bool fromLeft = (k % 2 == 1);
    int seq = k / 2;
    float x = fromLeft ? (-20.0f - seq * 10.0f) : (242.0f + seq * 16.0f);
    float vx = (18.0f + random(0, 14)) * (fromLeft ? 1.0f : -1.0f);
    addJelly(x, (float)random(WAVE_Y_MIN, WAVE_Y_MAX + 1), random(0, 6), vx);
  }
  Serial.printf("Wave +%d (now %d)\n", n, (int)countJellies());
}
static int freeSwimmer() {
  for (int i = 0; i < MAX_SWIM; i++) if (!swimmers[i].on) return i;
  return -1;
}
// 鱼群：4~6 只同向、前后左右错落、速度相近但尾摆相位不同（真实鱼群不同步）
static void spawnSwimmer(uint8_t type, uint32_t ms) {
  int dir = random(0, 2) ? 1 : -1;
  if (type == 1) {
    float baseV = (14.0f + random(0, 12)) * dir;
    int n = 4 + random(0, 3);
    float y0 = (float)random(20, 76);
    for (int k = 0; k < n; k++) {
      int i = freeSwimmer();
      if (i < 0) return;
      Swimmer& s = swimmers[i];
      s.on = true; s.type = 1; s.dir = dir; s.t0 = ms;
      s.phase = (uint16_t)random(0, 225);
      s.vx = baseV + (random(0, 7) - 3) * 0.3f * dir;
      s.y = y0 + (random(0, 15) - 7);
      s.x = dir > 0 ? (-18.0f - k * 16.0f) : (240.0f + k * 16.0f);
    }
    return;
  }
  int i = freeSwimmer();
  if (i < 0) return;
  Swimmer& s = swimmers[i];
  s.on = true; s.type = type; s.dir = dir; s.t0 = ms;
  // 同种个体帧相位错开：相向而行的两只蝠鲼/章鱼不会保持同一姿势
  s.phase = (uint16_t)random(0, type == 0 ? 1040 : 900);
  s.vx = (type == 0 ? 10.0f + random(0, 12) : 12.0f + random(0, 10)) * dir;
  s.x = dir > 0 ? -SWIM_W[type] - 4.0f : 244.0f;
  s.y = (float)random(16, 86);
}
static void burst(int x, int y, uint8_t who) {
  for (int k = 0; k < 9; k++) {
    for (int i = 0; i < MAX_PART; i++) {
      if (parts[i].on) continue;
      float a = random(0, 628) * 0.01f;
      parts[i] = {true, (float)x, (float)y, cosf(a) * (20 + random(0, 40)),
                  sinf(a) * (20 + random(0, 40)), (uint16_t)(320 + random(0, 260)),
                  (uint8_t)(k % 3 == 0 ? C_WHITE : (who == 0 ? C_ORANGE : C_CYAN))};
      break;
    }
  }
}
static void saveScores() {
  prefs.begin("jelly", false);
  prefs.putInt("sb", score[0]);
  prefs.putInt("pt", score[1]);
  prefs.end();
}
// byButton=true 走 3 秒冷却；force=true 供跳跃按钮「跳跃同时挥网」强制触发
static void doSwing(int who, uint32_t ms, bool byButton, bool force = false) {
  if (swinging[who]) return;
  if (byButton) {
    if (!force && lastBtnSwing[who] && ms - lastBtnSwing[who] < BTN_SWING_CD) return;
    lastBtnSwing[who] = ms;
  } else {
    if (ms < nextAutoSwing[who]) return;
    nextAutoSwing[who] = ms + (uint32_t)random(60000, 95000);  // 下次自动挥网 ≥1 分钟
  }
  swinging[who] = true;
  swingStart[who] = ms;
}
static void doJump(int who, uint32_t ms) {
  if (pAir[who]) return;
  pAir[who] = true;
  pVY[who] = -JUMP_V;
  doSwing(who, ms, true, true);   // 跳跃的同时就挥网，不是单纯跳一下
}

static void updateGame(uint32_t ms, float dt) {
  // 手机端指令：浪潮 / 两人各自的跳跃（含挥网）与挥网
  if (pendingWave) { spawnWave(pendingWave); pendingWave = 0; }
  for (int w = 0; w < 2; w++) {
    if (pendingJump[w])  { doJump(w, ms);  pendingJump[w] = false; }
    if (pendingSwing[w]) { doSwing(w, ms, true); pendingSwing[w] = false; }
  }

  // 底层自主跑动 + 跳跃抛物线
  for (int w = 0; w < 2; w++) {
    pX[w] += pV[w] * dt;
    if (pX[w] < 14)  { pX[w] = 14;  pV[w] =  fabsf(pV[w]); }
    if (pX[w] > 200) { pX[w] = 200; pV[w] = -fabsf(pV[w]); }
    if (ms > pDecide[w]) {
      float sp = 16.0f + random(0, 34);
      pV[w] = (random(0, 2) ? sp : -sp);
      pDecide[w] = ms + (uint32_t)random(1000, 2800);
    }
    pFacing[w] = pV[w] >= 0 ? 1 : -1;
    if (ms - pFrameT[w] > 140) { pFrameT[w] = ms; pFrame[w] ^= 1; }
    if (pAir[w]) {
      pVY[w] += GRAVITY * dt;
      pY[w] += pVY[w] * dt;
      if (pY[w] >= GROUND_Y) { pY[w] = GROUND_Y; pVY[w] = 0; pAir[w] = false; }
    }
  }

  // 抄网：竹柄是刚体，网袋是柔性摆（弹簧-阻尼追踪目标角）
  for (int w = 0; w < 2; w++) {
    bool right = pFacing[w] > 0;
    netHX[w] = (int)pX[w] + (right ? 20 : 6);
    netHY[w] = (int)pY[w] + 10 - (pFrame[w] ? 1 : 0) - (swinging[w] ? 3 : 0);
    float prevAngle = netAngle[w];
    float restAngle = right ? -150.0f : -30.0f;
    if (!swinging[w]) {
      // 换向时竹柄也要花时间划到另一侧（有惯性，不是瞬间跳变）
      netAngle[w] += (restAngle - netAngle[w]) * fminf(1.0f, dt * 9.0f);
      netActive[w] = false;
    } else {
      uint32_t el = ms - swingStart[w];
      if (el >= SWING_MS) {
        swinging[w] = false; netActive[w] = false;   // 角度交由后续帧平滑回位
      } else {
        float t = (float)el / SWING_MS;
        netAngle[w] = right ? (-150.0f + 130.0f * t) : (-30.0f - 130.0f * t);
        netActive[w] = (t > 0.08f && t < 0.94f);
      }
    }
    float rodVel = constrain((netAngle[w] - prevAngle) / (dt > 0.001f ? dt : 0.04f), -450.0f, 450.0f);
    // 最短角差，避免 -180/180 环绕让软袋整圈猛甩
    auto angDiff = [](float x, float y) {
      float d = fmodf(x - y, 360.0f);
      if (d > 180.0f) d -= 360.0f;
      if (d <= -180.0f) d += 360.0f;
      return d;
    };
    float rod = netAngle[w];
    // 袋口箍在环上，法线即杆方向；目标角 = 杆方向 + 重力下坠(≤55°) + 跑动后飘 + 挥动滞后
    float drag = fminf(fabsf(pV[w]) / 40.0f, 1.0f);
    float grav = constrain(angDiff(90.0f, rod) * 0.16f, -25.0f, 25.0f);
    float target = rod + grav + (right ? 10.0f : -10.0f) * drag - rodVel * 0.04f;
    // 半隐式欧拉弹簧-阻尼：挥网时袋滞后甩在身后，收手后过冲回摆再衰减
    bagVel[w] += (angDiff(target, bagAng[w]) * 85.0f - bagVel[w] * 9.0f) * dt;
    bagVel[w] = constrain(bagVel[w], -420.0f, 420.0f);
    bagAng[w] += bagVel[w] * dt;
    // 软袋箍在环上，不能翻过环口贴到柄前面，也不能被斜切得太厉害：±30°
    float bias = angDiff(bagAng[w], rod);
    if (fabsf(bias) > 30.0f) {
      bagAng[w] = rod + (bias > 0 ? 30.0f : -30.0f);
      bagVel[w] *= 0.4f;
    }
    // 环心与袋内命中点（绘制与判定共用同一坐标系）
    float a = netAngle[w] * 0.0174533f;
    netCX[w] = netHX[w] + (int)((ROD_LEN + 2) * cosf(a));
    netCY[w] = netHY[w] + (int)((ROD_LEN + 2) * sinf(a));
    float b = bagAng[w] * 0.0174533f;
    netTipX[w] = netCX[w] + (int)(BAG_DEP * 0.62f * cosf(b));
    netTipY[w] = netCY[w] + (int)(BAG_DEP * 0.62f * sinf(b));
  }

  // 水母：收缩上升、舒张下沉（真实脉动），同时水平漂移
  for (int i = 0; i < MAX_JELLY; i++) {
    Jelly& j = jellies[i];
    if (!j.on) continue;
    j.x += j.vx * dt;
    float cyc = fmodf(ms * 0.0038f + j.phase, 6.2831853f);
    float s = sinf(cyc);
    j.contract = s > 0 ? 1 : 0;
    j.wig = (ms / 260) & 1;
    float vy = (s > 0) ? (-34.0f * s) : (26.0f * (-s));   // 收缩上冲强、舒张下沉缓
    j.y += (vy + 4.0f) * dt;
    if (j.y < WAVE_Y_MIN - 22) j.y = WAVE_Y_MIN - 22;
    if (j.y > WAVE_Y_MAX + 12) j.y = WAVE_Y_MAX + 12;
    if (j.x < -24 || j.x > 262) { j.on = false; missedTotal++; }
  }

  // 命中判定：网袋内部中心与水母中心距离（跳起来挥网能覆盖更高处）
  for (int w = 0; w < 2; w++) {
    if (!netActive[w]) continue;
    for (int i = 0; i < MAX_JELLY; i++) {
      Jelly& j = jellies[i];
      if (!j.on) continue;
      float dx = (j.x + 9.0f) - netTipX[w];
      float dy = (j.y + 9.0f) - netTipY[w];
      if (dx * dx + dy * dy < (float)CATCH_R * CATCH_R) {
        j.on = false;
        score[w]++;
        caughtTotal++;
        burst((int)(j.x + 9), (int)(j.y + 9), w);
        saveScores();
        Serial.printf("Catch! who=%d air=%d bag=%d score=%d/%d total=%u\n", w, pAir[w] ? 1 : 0,
                      (int)bagAng[w], score[0], score[1], (unsigned)caughtTotal);
      }
    }
  }

  // 自动挥网：水母路过时偶尔挥一次，随机 60~95 秒冷却，平常只举网走动
  if (ms - lastAutoCheck > 500) {
    lastAutoCheck = ms;
    for (int w = 0; w < 2; w++) {
      if (swinging[w] || pAir[w] || ms < nextAutoSwing[w]) continue;
      bool near = false;
      for (int i = 0; i < MAX_JELLY; i++) {
        Jelly& j = jellies[i];
        if (!j.on) continue;
        float dx = fabsf((j.x + 9.0f) - (pX[w] + 13.0f));
        float dy = (j.y + 9.0f) - (pY[w] + 16.0f);
        if (dx < 40.0f && dy > -70.0f && dy < 20.0f) { near = true; break; }
      }
      if (near && random(0, 100) < 30) doSwing(w, ms, false);
    }
  }

  // 背景生物：拍翼下压前冲/上扬滑翔、小鱼摆尾行波、章鱼喷水一冲一停
  for (int i = 0; i < MAX_SWIM; i++) {
    Swimmer& s = swimmers[i];
    if (!s.on) continue;
    int fr = swimFrame(s, ms);
    float mul = 1.0f;
    if (s.type == 0) mul = (fr == 2) ? 1.6f : ((fr == 0) ? 0.55f : 0.95f);  // 翼下压前冲、上扬滑翔
    else if (s.type == 1) mul = (fr == 1) ? 1.12f : 0.94f;                    // 摆尾推力起伏
    else mul = (fr == 2) ? 2.8f : ((fr == 0) ? 0.18f : 0.8f);                 // 喷射/吸水
    s.x += s.vx * mul * dt;
    // 朝向永远由实际速度符号推导：精灵统一头朝右，dir<0 才翻转，杜绝倒着游
    s.dir = s.vx >= 0 ? 1 : -1;
    if (s.x < -70 || s.x > 340) s.on = false;   // 留出鱼群末位出场的余量
  }
  static uint32_t lastSwim = 0;
  if (ms - lastSwim > (uint32_t)random(4200, 7200)) {
    lastSwim = ms;
    spawnSwimmer(random(0, 3), ms);
  }

  // 粒子
  for (int i = 0; i < MAX_PART; i++) {
    Part& p = parts[i];
    if (!p.on) continue;
    p.x += p.vx * dt; p.y += p.vy * dt; p.vy += 30.0f * dt;
    if (p.life <= (uint32_t)(dt * 1000.0f)) p.on = false;
    else p.life -= (uint16_t)(dt * 1000.0f);
  }
  // 气泡
  for (int i = 0; i < MAX_BUBBLE; i++) {
    bubbles[i].y -= bubbles[i].v * dt;
    if (bubbles[i].y < 4) { bubbles[i].y = 244; bubbles[i].x = (float)random(6, 234); }
  }
  // 保底：缸里至少留几只慢慢游，画面不空
  static uint32_t lastAmbient = 0;
  if (ms - lastAmbient > 6000 && countJellies() < 4) {
    lastAmbient = ms;
    bool fromLeft = random(0, 2) == 0;
    addJelly(fromLeft ? -20.0f : 242.0f, (float)random(WAVE_Y_MIN, WAVE_Y_MAX), random(0, 6),
             (14.0f + random(0, 10)) * (fromLeft ? 1.0f : -1.0f));
  }
}

static void render(uint32_t ms) {
  memset(fb, 0, (size_t)TFT_W * TFT_H * sizeof(uint16_t));   // 纯黑透明底
  drawSeaweed(ms);
  drawBubbles(ms);
  drawSwimmers(ms);
  drawJellies(ms);
  drawParticles();
  for (int w = 0; w < 2; w++) {
    int yy = (int)pY[w] - (pFrame[w] && !pAir[w] ? 1 : 0);
    blit(HERO_SPR[w][pFrame[w]], 26, 32, (int)pX[w], yy, pFacing[w] < 0);
    drawArm(w);
    drawNet(w);
  }
  drawHud();
}

// ---------------- 网页接口 ----------------
void handleRoot() { server.send_P(200, "text/html", PAGE); }

void handleAction() {
  String act = server.arg("act");
  String who = server.arg("who");
  int w = who == "sb" ? 0 : (who == "pt" ? 1 : -1);
  if (act == "wave") {
    int n = server.hasArg("n") ? server.arg("n").toInt() : 6;
    pendingWave = constrain(n, 1, MAX_JELLY);
    server.send(200, "text/plain", "ok");
    return;
  }
  if (w < 0) { server.send(400, "text/plain", "bad who"); return; }
  if (act == "jump") {
    pendingJump[w] = true;
    server.send(200, "text/plain", "ok");
    return;
  }
  if (act == "swing") {
    // 3 秒冷却：连点不叠挥网，网页会提示「挥网冷却中」
    uint32_t last = lastBtnSwing[w];
    if (last && millis() - last < BTN_SWING_CD) {
      server.send(429, "text/plain", "cooldown");
      return;
    }
    pendingSwing[w] = true;
    server.send(200, "text/plain", "ok");
    return;
  }
  server.send(400, "text/plain", "bad act");
}

void handleStatus() {
  int ns = 0;
  for (int i = 0; i < MAX_SWIM; i++) ns += swimmers[i].on ? 1 : 0;
  uint32_t now = millis();
  auto cdLeft = [&](int w) {
    uint32_t last = lastBtnSwing[w];
    return (last && now - last < BTN_SWING_CD) ? (int)(BTN_SWING_CD - (now - last)) : 0;
  };
  auto autoLeft = [&](int w) {
    return nextAutoSwing[w] > now ? (int)((nextAutoSwing[w] - now) / 1000) : 0;
  };
  char buf[320];
  snprintf(buf, sizeof(buf),
           "{\"jelly\":%d,\"sb\":%d,\"pt\":%d,\"caught\":%u,\"missed\":%u,"
           "\"sbSwing\":%d,\"ptSwing\":%d,\"sbAir\":%d,\"ptAir\":%d,"
           "\"sbX\":%d,\"ptX\":%d,\"sbY\":%d,\"ptY\":%d,\"fish\":%d,"
           "\"bagSb\":%d,\"bagPt\":%d,\"rodSb\":%d,"
           "\"cdSb\":%d,\"cdPt\":%d,\"autoSb\":%d,\"autoPt\":%d}",
           countJellies(), score[0], score[1], (unsigned)caughtTotal, (unsigned)missedTotal,
           swinging[0] ? 1 : 0, swinging[1] ? 1 : 0, pAir[0] ? 1 : 0, pAir[1] ? 1 : 0,
           (int)pX[0], (int)pX[1], (int)pY[0], (int)pY[1], ns,
           (int)bagAng[0], (int)bagAng[1], (int)netAngle[0],
           cdLeft(0), cdLeft(1), autoLeft(0), autoLeft(1));
  server.send(200, "application/json", buf);
}

// ---------------- 入口 ----------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.init(TFT_W, TFT_H, SPI_MODE0);
  tft.setSPISpeed(TFT_SPI_SPEED);
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(ST77XX_BLACK);

  fb = (uint16_t*)heap_caps_malloc((size_t)TFT_W * TFT_H * sizeof(uint16_t),
                                   MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  bool inInternal = fb != nullptr;
  if (!fb) fb = (uint16_t*)heap_caps_malloc((size_t)TFT_W * TFT_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (!fb) { Serial.println("FRAMEBUFFER ALLOC FAILED"); while (1) delay(1000); }
  Serial.printf("framebuffer in %s, free heap %u, free psram %u\n", inInternal ? "IRAM" : "PSRAM",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

  prefs.begin("jelly", true);
  score[0] = prefs.getInt("sb", 0);
  score[1] = prefs.getInt("pt", 0);
  prefs.end();

  for (int i = 0; i < MAX_BUBBLE; i++) {
    bubbles[i] = {(float)random(6, 234), (float)random(10, 240), (float)(8 + random(0, 14))};
  }
  for (int i = 0; i < 4; i++) addJelly((float)(30 + i * 55),
                                      (float)random(WAVE_Y_MIN, WAVE_Y_MAX), i % 6,
                                      -(14.0f + random(0, 10)));
  spawnSwimmer(0, 0);
  spawnSwimmer(2, 300);
  spawnSwimmer(1, 600);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID);
  server.on("/", handleRoot);
  server.on("/a", handleAction);
  server.on("/s", handleStatus);
  server.begin();
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
  Serial.println("JellyFishing ready: http://192.168.4.1");
}

static uint32_t lastFrameMs = 0;
static bool prevBoot = false;
static uint32_t bootDown = 0;

void loop() {
  server.handleClient();

  uint32_t ms = millis();
  float dt = (float)(ms - lastFrameMs) / 1000.0f;
  lastFrameMs = ms;
  if (dt > 0.1f) dt = 0.1f;

  // BOOT：短按召唤浪潮，长按两人同时挥网
  bool boot = digitalRead(PIN_BOOT) == LOW;
  if (boot && !prevBoot) bootDown = ms;
  if (!boot && prevBoot) {
    if (ms - bootDown < 1200) pendingWave = 6;
    else { pendingSwing[0] = true; pendingSwing[1] = true; }
  }
  prevBoot = boot;

  updateGame(ms, dt);   // 先更新跑动、跳跃、抄网物理与命中，再绘制
  render(ms);

  tft.startWrite();
  tft.setAddrWindow(0, 0, TFT_W, TFT_H);
  tft.writePixels(fb, (uint32_t)TFT_W * TFT_H, true, true);
  tft.endWrite();

  uint32_t used = millis() - ms;
  if (used < FRAME_MS) delay(FRAME_MS - used);
}
