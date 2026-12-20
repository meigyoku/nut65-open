![Nocturne · NUT65 Open v1.0](https://raw.githubusercontent.com/meigyoku/nut65-open/v1.0/docs/nocturne.png)

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)**　·　**[打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　**[Download v1.0 / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v1.0/NUT65-Open-v1.0.zip)**

## Nocturne · NUT65 Open v1.0

The first official release of NUT65 Open brings a bilingual configurator and QMK firmware to the **Weikav NUT65 Standard and NUT65 CU**. Open Studio in desktop Chrome or Edge to try the 67-key editor without connecting a keyboard.

- **Input** · Each switch has its own debounce timer. Adjust press and release thresholds separately from 0 to 8 ms in 0.1 ms steps. Optional SOCD gives the last input priority for A/D and W/S.
- **Wireless** · Set two sleep timers for Bluetooth and another pair for 2.4 GHz. Compatible receivers expose the configuration interface. Use wired USB for flashing.
- **Layout and lighting** · Edit five layers and 32 macro slots, keep separate Windows and Mac Fn Lock settings, and hold **Fn + Space** to see battery level even with RGB off.

[USB installation for macOS and Windows x64](https://github.com/meigyoku/nut65-open/blob/v1.0/flash/FLASH.md) · [Guided setup](https://github.com/meigyoku/nut65-open/blob/v1.0/docs/AI-GUIDE.md) · [English manual](https://github.com/meigyoku/nut65-open/releases/download/v1.0/NUT65-Open-en.pdf)

| Board / 型号 | Image inside the package / 包内镜像 | USB | Firmware ID |
| --- | --- | --- | --- |
| Standard / 普通版 | `NUT65-Standard-E51A.bin` | `342D:E51A` | `4E360109` |
| CU | `NUT65-CU-E545.bin` | `342D:E545` | `4E360209` |

**Before flashing**, verify the physical PCB, save your settings and prepare a matching recovery image. Both bootloaders show `342D:DFA0`. Never cross-flash. Host tests pass. Physical installation, recovery, wireless performance and power draw still need verification on both models.

## 夜曲 · NUT65 Open v1.0

这是为**维咖 NUT65 普通版与 CU 版**制作的首个正式版本，包含 QMK 固件和中英双语驱动。用桌面 Chrome 或 Edge 打开在线驱动，无需连接键盘就能预览 67 键布局。

- **输入** · 逐键独立计时。按下与松开去抖分别可调，范围 0–8 ms，步进 0.1 ms。可选 SOCD，A/D 和 W/S 两组分别后按优先。
- **无线** · 蓝牙和 2.4 GHz 可分别设置浅睡与深睡。兼容的接收器可用于无线调参，刷机须用 USB 数据线。
- **键位与灯光** · 五层键图、32 个宏槽，Windows 与 Mac 独立记忆 Fn Lock。全局关灯后仍可按住 **Fn + 空格** 查看电量。

**进入 DFU 前**，按上表确认实际 PCB，备份配置并准备同型号恢复镜像。两款键盘的 DFU 标识相同，禁止混刷。主机测试已通过，两版的实机安装、恢复、无线表现和功耗仍待验证。

[macOS 与 Windows x64 刷写指南](https://github.com/meigyoku/nut65-open/blob/v1.0/flash/FLASH.zh-CN.md) · [AI 辅助使用](https://github.com/meigyoku/nut65-open/blob/v1.0/docs/AI-GUIDE.zh-CN.md) · [中文手册](https://github.com/meigyoku/nut65-open/releases/download/v1.0/NUT65-Open-zh.pdf)

---

[Offline Studio / 离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.0/NUT65.html) · [Source with dependencies / 完整源码](https://github.com/meigyoku/nut65-open/releases/download/v1.0/NUT65-Open-v1.0-source.zip) · [SHA-256](https://github.com/meigyoku/nut65-open/releases/download/v1.0/SHA256SUMS) · [Test data / 测试数据](https://github.com/meigyoku/nut65-open/blob/v1.0/docs/COMPARISON.md)
