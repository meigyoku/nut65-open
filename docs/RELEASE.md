![Nocturne · NUT65 Open V9 RC1](https://raw.githubusercontent.com/meigyoku/nut65-open/v9-rc1/docs/nocturne.png)

**[Download the firmware package / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/NUT65-Open-V9-rc1.zip)**　·　[Studio HTML](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/NUT65.html)　·　[English PDF](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/NUT65-Open-en.pdf)　·　[中文 PDF](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/NUT65-Open-zh.pdf)

## Nocturne for NUT65 and NUT65 CU

Adjust press and release debounce independently, enable last-input priority for A/D and W/S, or set different sleep timers for Bluetooth and 2.4 GHz. Try the five-layer editor and 32 macro slots by opening **NUT65.html** in desktop Chrome or Edge. No keyboard is needed for the preview.

**RC1 is for testing.** Both Open V9 images and the updater have passed host checks. Physical flashing, recovery, receiver support and battery life still need testing on both models. Use a board with a known recovery path.

| PCB | Image in the firmware package | USB application | Expected V9 ID |
| --- | --- | --- | --- |
| Standard · 普通版 | `NUT65-Standard-E51A.bin` | `342D:E51A` | `4E360109` |
| CU | `NUT65-CU-E545.bin` | `342D:E545` | `4E360209` |

**Before entering DFU**, save a private backup of your keymap, macros and settings. Confirm the physical PCB. Both bootloaders show `342D:DFA0` and the images are incompatible. Extract the full package and follow the [macOS / Windows x64 guide](https://github.com/meigyoku/nut65-open/blob/v9-rc1/flash/FLASH.md). Updates require wired USB.

## 夜曲 · 简体中文

可以先单独下载 **NUT65.html**，在桌面 Chrome 或 Edge 中打开，点击右上角「简体中文」。不用连接键盘就能预览五层键图和 32 个宏槽。按下与松开去抖可分别调节，A/D 和 W/S 后按优先默认关闭，蓝牙和 2.4 GHz 可独立设置两档休眠。

**RC1 为候选测试版。** 主机模拟已通过，两款 Open V9 的实机刷写、恢复、接收器兼容性和续航仍待验证。请先准备同型号恢复镜像，确认能重新进入 DFU。

**进入 DFU 前先备份**键位、宏和设置。按上表核对实际 PCB，两版 DFU 标识相同，严禁混刷。完整解压发布包，按[中文刷写指南](https://github.com/meigyoku/nut65-open/blob/v9-rc1/flash/FLASH.zh-CN.md)使用 USB 数据线升级。

---

[Checksums · 校验清单](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/SHA256SUMS)　·　[Full source with dependencies · 含上游源码](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1/NUT65-Open-V9-rc1-source.zip)　·　[Test results · 对照测试](https://github.com/meigyoku/nut65-open/blob/v9-rc1/docs/COMPARISON.md)　·　[Feedback · 反馈](https://github.com/meigyoku/nut65-open/issues)
