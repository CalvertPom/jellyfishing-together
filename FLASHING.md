# 烧录说明

仅适用于 ESP32-S3 N16R8 + ST7789 SPI 240×240，8 针 GPIO 接线见 [README](README.md#硬件与接线)。

![一起捉水母游戏界面](docs/images/ui-overview.png)

## 方式 A：浏览器（推荐）

电脑 Chrome / Edge 打开 https://calvertpom.github.io/jellyfishing-together/ 。插入**能传数据**的 Type-C 线（板子标 `COM` 的接口），点击安装按钮并选择串口。ESP Web Tools 会校验芯片家族，但不能替你识别屏幕型号、接线或 PSRAM 规格。固件使用固定的 16MB Flash / 8MB OPI PSRAM 配置。

首次安装可清空旧数据。更新时取消「清空设备」选项，四段固件写入不会覆盖 NVS 区域，两人成绩保留。

## 方式 B：Windows 免 Python 一键包

从 [Releases](https://github.com/CalvertPom/jellyfishing-together/releases/latest) 下载 `jellyfishing-firmware.zip` 并解压，保持 `一键烧录.bat`、`esptool.exe`、`jellyfishing-merged-16MB.bin` 在同一文件夹：

1. 断电按表接好 8 根线，用数据线连接电脑与板子 `COM` 口。
2. 双击 `一键烧录.bat`，输入设备管理器里的 COM 口号（默认 `COM3`），等待约 1 分钟。
3. 若长时间停在 `Connecting....`，按住板子 `BOOT` 键不放，看到开始传输再松手。

**一键包使用工厂合并镜像写入 `0x0`，会清空成绩存档**，适合新板或全新初始化；想保留成绩请用方式 A 或方式 C。解压到任意含中文/空格的路径都可以（bat 为 GBK 编码 + `%~dp0` 定位）。

## 方式 C：下载后使用 Python

```sh
python3 -m pip install "esptool==5.3.0"
python3 scripts/flash.py --port /dev/cu.usbmodemXXXX
```

Windows 使用 `py -m pip install "esptool==5.3.0"`，然后 `py scripts/flash.py --port COM3`。脚本先校验 `docs/firmware/SHA256SUMS`，再按 ESP32-S3 的四个偏移分段写入，默认保留 NVS。需要清空存档时追加 `--erase`；`--dry-run` 只打印命令。

## 方式 D：Flash Download Tool 3.9.11 普通烧录

工具为 32 位免安装 exe：官方直链 `https://dl.espressif.com/public/flash_download_tool.zip`，国内镜像 `https://dl.espressif.cn/public/flash_download_tool.zip`。缺 DLL 时安装 VC++ 2015-2022 运行库 x86（`https://aka.ms/vs/17/release/vc_redist.x86.exe`），认不出串口时装 WCH CH343/CH340 驱动。完整镜像地址清单见 `extras/工具下载/下载说明.txt`。

设置：ChipType `ESP32-S3`、WorkMode `Develop`、LoadMode `UART`、SPI Mode `DIO`、SPI Speed `80MHz`、Flash Size `16MB`、勾选 `DoNotChgBin`、BAUD `460800`。四行全部勾选：

| 地址 | 文件 |
| --- | --- |
| `0x0` | `bootloader.bin` |
| `0x8000` | `partitions.bin` |
| `0xe000` | `boot_app0.bin` |
| `0x10000` | `jellyfishing.bin` |

也可只烧 `jellyfishing-merged-16MB.bin` 到 `0x0`（整片写入，清空成绩）。

## 方式 E：工厂合并镜像

也可下载 `jellyfishing-merged-16MB.bin`，用 esptool 写入 **0x0**：

```sh
python3 -m esptool --chip esp32s3 -p COM3 -b 460800 write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m 0x0 jellyfishing-merged-16MB.bin
```

烧完短按一次 RST，等 3–8 秒出画面；手机连 `JellyFishTank` → `http://192.168.4.1/`。
