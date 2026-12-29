# 一起捉水母 JellyFishing Together · 源码

ESP32-S3-N16R8（16MB Flash + 8MB OPI PSRAM）+ 1.54 寸 ST7789 240×240，Arduino-ESP32 3.2.1。

## 文件
- `JellyFishing.ino`：主程序，纯黑底整帧缓冲、抄网柔性物理、跳跃同时挥网与冷却、偶尔自动挥网、水母脉动、背景生物、WiFi AP + HTTP 控制台
- `config.h`：引脚、颜色宏、屏幕与玩法参数
- `sprites.h`：由 `gen_sprites.py` 烘焙的调色板索引精灵（索引 0 = 透明）
- `web.h`：手机网页控制台（热点 `JellyFishTank` → `http://192.168.4.1`）
- `gen_sprites.py`：改配色/造型后重新运行即可重新烘焙 `sprites.h` 与预览图
- `离线库/`：Adafruit GFX / ST7735-ST7789 / BusIO 三个库 zip

## 编译
```
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app" \
  --libraries <你的库目录> --build-path build .
```
把生成的 `JellyFishing.ino.merged.bin` 写到 `0x0` 即可。接线见包内《一起捉水母-从买到玩.html》。

## 网页接口
`/` 页面、`/s` 状态 JSON、`/a?act=wave&n=3|6|10`、`/a?act=jump&who=sb|pt`、`/a?act=swing&who=sb|pt`。

仓库：https://github.com/CalvertPom/jellyfishing-together
