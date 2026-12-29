# 一起捉水母 JellyFishing Together

把海绵宝宝和派大星放进 45° 分光棱镜里：纯黑底 + 透明底像素精灵的桌面小游戏。两人举着**捕蝶抄网**（竹柄 + 金属箍 + 大圆环 + 圆筒形圆底深网袋）在底层走动，手机网页召唤水母潮、分别点「跳跃挥网」与「挥网」，**网袋兜住水母即算抓住**，成绩断电不丢。无 App、无云服务。

**[浏览器烧录](https://calvertpom.github.io/jellyfishing-together/) · [下载一键包](https://github.com/CalvertPom/jellyfishing-together/releases/latest) · [详细烧录说明](FLASHING.md) · [从买到玩（图文指引）](docs/从买到玩.html)**

![一起捉水母游戏界面：板子屏幕画面与手机网页控制台](docs/images/ui-overview.png)

当前稳定版 **V1.0**，已在 ESP32-S3 N16R8 + 1.54 英寸 ST7789 240×240 上实机验证，整帧缓冲 25 FPS。

## 可以做什么

- **手机网页遥控**：板子自建热点 `JellyFishTank`（无密码）→ 浏览器打开 `http://192.168.4.1/`。一个「召唤水母潮」按钮（3/6/10 只）+ 四个角色按钮（海绵宝宝 / 派大星 各「跳跃挥网」「挥网」）；状态卡每 0.4 秒刷新缸内水母数、已抓住、溜走、天上鱼与两人成绩。
- **跳跃挥网与冷却**：默认两人只在底层举网走动，不点按钮不跳也不挥网。点「跳跃挥网」约 0.6 秒滞空（升高约 36px）**同时就挥网**，能够到更高的水母；「挥网」站着挥，按钮冷却 3 秒（冷却时网页提示）；水母路过时偶尔自动挥一次网，随机 60~95 秒冷却，不会每次遇到都挥。BOOT 键短按召唤水母潮，长按两人同时挥网。
- **现实抄网物理**：竹柄换向平滑不瞬跳，袋口永远箍在环上，袋身以杆（环法线）方向为基准做弹簧-阻尼摆动（重力略下垂 + 跑动后飘 + 挥网惯性滞后，±30° 内），挥出去滞后甩在身后、收手过冲回摆。命中点取在网袋内部，只在挥网中段判定。
- **水母按真实脉动**：6 种颜色 × 收缩/舒张 × 触手摆动帧；伞盖收缩上冲约 34px/s、舒张下沉约 26px/s，约 1.65 秒一个周期。
- **背景生物按真实运动且朝向正确**：蝠鲼俯视朝右 4 帧拍翼（下压前冲、上扬滑翔）；章鱼侧视朝右 3 帧喷水脉动（膨胀吸水几乎停住、收缩喷射触手并拢猛窜、水流朝身后）；小鱼 3 帧 S 形行波摆尾，常成 4~6 只错落鱼群同向游过。精灵统一头朝右，`dir`（有符号）由实际速度推导、向左游整体翻转，同种个体帧相位随机错开，因此相向而行不会保持同一姿势。
- **棱镜模式**：背景刻意保持纯黑（RGB565 `0x0000`），只有霓虹描边角色与水母发光，正是佩珀尔幻象悬浮虚像需要的黑场。

## 硬件与接线

预编译固件针对 **ESP32-S3 N16R8（16MB Flash / 8MB OPI PSRAM）** 和 **ST7789 SPI 240×240**。不是通用 ESP32 固件，不适用于 SSD1306 OLED、ILI9341 或 10P 排线屏。屏幕需为**已焊排针的 8 针模块**，板子需为**已焊排针**版本，靠母对母杜邦线直插，无需电烙铁。

| 屏幕标识 | ESP32-S3 引脚 |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| BL / BLK | 3V3 |
| SCL / SCK | GPIO12 |
| SDA / MOSI | GPIO11 |
| RST / RES | GPIO8 |
| DC | GPIO9 |
| CS | GPIO10 |

另需一根**能传数据**的 Type-C 线（普通充电线灯亮但认不到 COM 口）、一台 Windows 电脑、一部手机与 30×30 mm 分光棱镜。完整配件清单、接线图、杜邦线插法、Type-C 避坑、找 COM 口与故障速查见 [《从买到玩》](docs/从买到玩.html)。

## 烧录（三选一）

1. **浏览器**：电脑 Chrome / Edge 打开 [在线安装页](https://calvertpom.github.io/jellyfishing-together/)，选串口安装（四段写入，可保留成绩）。
2. **Windows 一键包**：从 [Releases](https://github.com/CalvertPom/jellyfishing-together/releases/latest) 下载 `jellyfishing-firmware.zip`，全部解压后双击 `一键烧录.bat`，输入 COM 口号（默认 COM3），约 1 分钟。包内自带 `esptool.exe` 与 16MB 合并镜像，任意含中文/空格路径可用。
3. **Flash Download Tool 3.9.11**：用 `firmware/` 四段按 `0x0 / 0x8000 / 0xe000 / 0x10000` 烧录，或只烧 `jellyfishing-merged-16MB.bin` 到 `0x0`。工具与运行库/驱动下载地址见 `extras/工具下载/` 与 [FLASHING.md](FLASHING.md)。

## 源码与构建

Arduino-ESP32 3.2.1，工程在 `JellyFishing/`，依赖 Adafruit GFX 1.13.0 / ST7735-ST7789 1.12.0 / BusIO 1.17.4（`extras/离线库/` 有 zip）。

```sh
arduino-cli core install esp32:esp32@3.2.1
arduino-cli lib install "Adafruit GFX Library@1.13.0" "Adafruit ST7735 and ST7789 Library@1.12.0" "Adafruit BusIO@1.17.4"
python3 scripts/build.py      # 产出 docs/firmware 四段 + firmware/jellyfishing-merged-16MB.bin
python3 scripts/test.py       # 静态一致性检查
```

`gen_sprites.py` 可重新烘焙 `JellyFishing/sprites.h` 与 `assets/` 预览图（调色板索引 0 = 全透明）。`scripts/flash.py --port COM3` 会先校验 SHA-256 再按四段烧录，默认保留 NVS 成绩。

## 许可

原创代码 MIT；第三方 Adafruit 库保留各自许可，详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
