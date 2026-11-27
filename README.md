# AURA — Electronic Hair Clip / 电子发夹

**English** | [中文](#中文)

An open-source wearable electronic hair clip: a 1.47" round/rect touch display powered by
Seeed XIAO nRF52840 Plus, worn in the hair as a smart accessory with live visuals,
Bluetooth music display, and interactive bird pets.

A smart piece of wearable jewelry, not a gadget with a screen bolted on — everything is
drawn in real time on a microcontroller framebuffer, and all interactions come from the
wearer's own movement (IMU) and touch.

---

## Features

### 1. Bluetooth Music Display / 蓝牙音乐显示

Pair it with your iPhone over Bluetooth and the clip becomes a tiny Now Playing screen
in your hair: track title, artist, album, play/pause state and progress update in real
time, retrieved directly from the media app via **Apple Media Service** (AMS).

- **iPhone**: pair `AURA Earring` in *Settings → Bluetooth*. No companion app needed —
  the firmware is an AMS client and reads the current track directly.
- **Android**: Android does not expose system media info over BLE, so media metadata is
  forwarded through the built-in **Nordic UART Service (NUS)** by a companion app
  (newline-terminated messages):

  ```text
  TITLE\tChoosin' Texas
  ARTIST\tElla Langley
  ALBUM\tStill Hungover
  STATE\tPLAYING
  POS\t37\t214
  ```

  `STATE` is `PLAYING` / `PAUSED`; `POS` is elapsed/total seconds; `CLEAR` resets the track.

### 2. Zodiac Social Interaction / 星座社交互动

A swipe away from the music page is a full **12-sign zodiac chart**: English sign names,
animated nebula particles, constellation lines and a page-dot indicator. Designed for
social photo-taking and interactive sharing — pick your sign, wear it, shoot it.

### 3. Bird Pet Interaction / 飞鸟宠物互动

Four+ bird "outfits" (ORIGIN / PEARL / PARROT / LOVEBIRD / CUCKOO) live on the screen
and respond to how you move and touch:

| Hardware input / 硬件输入 | Screen response / 屏幕反馈 |
|---|---|
| Tap 轻触 | Light motes converge on the bird, energy +1 光点汇聚到飞鸟 |
| Drag 拖动 | Bird follows the touch light, returns to center on release 飞鸟追随触摸点 |
| Long press >550ms 长按 | Charge ring releases, energy +2 蓄能环释放 |
| 5 energy cells 集满 5 格 | 2.3s `AURORA` starlight resonance 星光共鸣 |
| Nod / shake / tilt / jolt 点头/摇头/歪头/快速晃动 | `FLIGHT` / `ECHO` / `CURIOUS` / `BURST` poses 姿态变换 |
| Horizontal swipe 左右滑动 | Switch between the five birds 切换五款穿搭鸟 |

HUD, orbit ellipses, motion arcs, afterimages, speed lines and particles are all drawn
in real time in the MCU framebuffer — the same state machine as the
`AURA_Original_Bird_Interactive_V3.html` web demo, ported to the device.

## Hardware / 硬件

Target hardware: [Seeed 1.47" Touch Display Powered by XIAO nRF52840 Plus](https://www.seeedstudio.com/1-47-Inch-Touch-Display-Powered-by-XIAO-nRF52840-Plus-p-6995.html)
— an all-in-one board (no wiring needed / 一体板无需飞线):

| Function | Part | Notes |
|---|---|---|
| Display | JD9853A 172×320 IPS | via Seeed_GFX2 (`Driver_JD9853A` + `Panel_TFT`) |
| Touch | AXS5106L capacitive | `Touch_AXS5106L` |
| IMU | LSM6DS3 | on-board I²C, `Seeed_Arduino_LSM6DS3` |
| Microphone | PDM mic | Adafruit nRF52 core `PDM.h` (currently disabled) |
| Backlight | pin 37 | PWM dimming |
| LCD reset | pin 38 | `Board_XIAO_1inch47_Touch_Display<38, 37>` |
| Mode button | D19 (touchpad USR1) | short press: cycle mode / long press: record entry |

## Repository Layout / 目录结构

```
code/
├── platformio.ini             # PlatformIO build config 构建配置
├── src/                       # Firmware 固件 (C++ / Arduino)
│   ├── screen_hal.*           # Display HAL: framebuffer + drawing primitives
│   ├── imu_service.*          # LSM6DS3 sampling + low-pass + static baseline
│   ├── gesture.*              # 6-axis gesture classification: NOD/SHAKE/TILT/JOLT/TAP
│   ├── animation.*            # Animation engine: expressions/birds/zodiac/heart/volume
│   ├── music_service.*        # BLE media client (Apple Media Service)
│   ├── music_page.*           # Now Playing UI
│   ├── zodiac.*               # 12-sign zodiac page + nebula particles
│   ├── app_state.*            # Event arbitration state machine + mode cycling
│   ├── power_manager.*        # Awake → Dim(20s) → Sleep(30s) + wake
│   └── main.cpp               # setup/loop (18fps, halved in bird mode)
├── ios/AuraCover/             # iPhone companion app (album art, see its README)
├── assets/                    # Bird artwork 飞鸟素材
├── tools/                     # Asset conversion tools 素材转换工具
├── AURA_Original_Bird_Interactive_V3.html   # Web demo of the bird interaction
└── Smart_Emotion_Earring_PRD_V1.0.docx      # Product requirement doc
```

## Build & Flash / 构建与烧录

```bash
pio run                  # build 编译
pio run -t upload        # flash 烧录（1200bps triggers bootloader）
pio device monitor       # serial monitor 串口监视（115200）
```

> **Board ID must be `seeed-xiao-afruitnrf52-nrf52840-plus`**, not `sense-plus`:
> Seeed's LSM6DS3 library switches to `Wire1` on Sense targets, but this board's IMU
> is on the `Wire` bus (D4/D5).
>
> 板 ID 必须用 `seeed-xiao-afruitnrf52-nrf52840-plus`，不能用 `sense-plus`：
> Sense 目标下 Seeed 的 LSM6DS3 库会自动改用 `Wire1`，而本板的 IMU 在 `Wire` 总线上。

`DEBUG_ALWAYS_ON=1` (platformio.ini build flag) disables screen sleep for bench debugging.

## Firmware Modes / 固件模式

Short press cycles **Expression → Bird → Reactive → Status**; 30s of inactivity sleeps
the panel (tap or button wakes it). IMU gestures drive expressions in Expression mode
(nod → Happy, shake → Speechless, tilt → Shy, jolt → Dizzy). Serial logs at 115200
report recognized gestures and signal peaks for threshold calibration.

## Companion App / 伴侣 App

`ios/AuraCover` is an iPhone companion: it receives track metadata from the clip over
NUS, fetches album art from NetEase Cloud Music (fallback: iTunes Search API), crops it
to 64×64 RGB565 and streams it back to the device. Build with XcodeGen — see
[its README](ios/AuraCover/README.md) for details.

---

# 中文

**English** | [中文](#中文)

一个开源的可穿戴**电子发夹**：基于 Seeed XIAO nRF52840 Plus 的 1.47" 触摸显示屏，
夹在头发上作为智能饰品，拥有实时视觉效果、蓝牙音乐显示和可互动的飞鸟宠物。

它的定位是「带屏幕的智能首饰」而不是「贴了屏幕的小工具」：所有画面都在单片机
framebuffer 上实时绘制，所有交互都来自佩戴者自己的动作（IMU）和触摸。

## 三大功能

1. **蓝牙音乐显示**：与 iPhone 配对后，发夹变成头发上的迷你 Now Playing 屏，
   通过 **Apple Media Service** 直接读取媒体 App 的曲名、歌手、专辑、播放状态和进度，
   实时显示。Android 通过固件内置的 Nordic UART Service 由伴侣 App 转发元数据
   （协议见上方英文部分）。

2. **星座社交**：从音乐页滑动即达**十二星座图**，含英文星座名、动态星云粒子、
   星座连线与页码点，专为拍照打卡与社交分享设计。

3. **飞鸟宠物互动**：ORIGIN / PEARL / PARROT / LOVEBIRD / CUCKOO 五款穿搭鸟，
   响应 IMU 摇晃与触摸交互（轻触汇聚光点、拖动跟随、长按蓄能、集满触发星光共鸣、
   点头/摇头/歪头/快速晃动变换姿态、左右滑动换款），全部效果在 MCU 上实时绘制。

## 硬件

目标硬件为 [Seeed 1.47" 触摸显示屏（XIAO nRF52840 Plus 一体板）](https://www.seeedstudio.com/1-47-Inch-Touch-Display-Powered-by-XIAO-nRF52840-Plus-p-6995.html)，
JD9853A 172×320 IPS + AXS5106L 触摸 + LSM6DS3 IMU + PDM MIC，无需飞线。

## 构建与烧录

```bash
pio run                  # 编译
pio run -t upload        # 烧录
pio device monitor       # 串口监视（115200）
```

> 板 ID 必须使用 `seeed-xiao-afruitnrf52-nrf52840-plus`，不能使用 `sense-plus`
> （Sense 目标下 LSM6DS3 库会改用 `Wire1`，而本板 IMU 在 `Wire` 总线 D4/D5 上）。

开发栈：PlatformIO + Arduino（Adafruit nRF52 core，经 Seeed `platform-seeedboards`），
语言 C++，视觉为纯代码参数化绘制。目录结构、固件模式、伴侣 App 说明见上方英文部分；
iPhone 伴侣 App（封面获取）在 `ios/AuraCover/`，详见其自带 README。
