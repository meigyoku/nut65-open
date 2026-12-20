![Nocturne · NUT65 Open v1.1](https://raw.githubusercontent.com/meigyoku/nut65-open/v1.1/docs/nocturne.png)

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)**　·　**[打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　**[Download v1.1 / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v1.1/NUT65-Open-v1.1.zip)**

## Nocturne · NUT65 Open v1.1

**N-key rollover stays on.** Both Windows and Mac leave **Fn + N** free for your own mapping. Open Studio in desktop Chrome or Edge to try the 67-key editor. Flash the matching v1.1 firmware to change keyboard behavior.

- **Compatibility** · When a USB host requests Boot protocol, reports use six ordinary keys plus modifiers. Full reporting resumes when the host switches back. Wireless rollover awaits hardware testing.
- **Saved layouts** · The old on, off and toggle actions are no longer offered. On v1.1, those codes read as disabled without rewriting the stored layout. Other assignments and macros are preserved.

- **Input** · Each switch has its own debounce timer. Adjust press and release thresholds separately from 0 to 8 ms in 0.1 ms steps. Optional SOCD gives the last input priority for A/D and W/S.
- **Wireless** · Set two sleep timers for Bluetooth and another pair for 2.4 GHz. Compatible receivers expose the configuration interface. Use wired USB for flashing.
- **Layout and lighting** · Edit five layers and 32 macro slots, keep separate Windows and Mac Fn Lock settings, and hold **Fn + Space** to see battery level even with RGB off.

[USB installation for macOS and Windows x64](https://github.com/meigyoku/nut65-open/blob/v1.1/flash/FLASH.md) · [Guided setup](https://github.com/meigyoku/nut65-open/blob/v1.1/docs/AI-GUIDE.md) · [English manual](https://github.com/meigyoku/nut65-open/releases/download/v1.1/NUT65-Open-en.pdf)

| Board / 型号 | Image inside the package / 包内镜像 | USB | Firmware ID |
| --- | --- | --- | --- |
| Standard / 普通版 | `NUT65-Standard-E51A.bin` | `342D:E51A` | `4E36010A` |
| CU | `NUT65-CU-E545.bin` | `342D:E545` | `4E36020A` |

**Before flashing**, verify the physical PCB, save your settings and prepare a matching recovery image. Both bootloaders show `342D:DFA0`. Never cross-flash. Host tests pass. Physical installation, recovery, wireless performance and power draw still need verification on both models.

## 夜曲 · NUT65 Open v1.1

**全键无冲固定开启。** Windows 和 Mac 均将 **Fn + N** 留给用户自定义。桌面 Chrome 或 Edge 可在线预览 67 键布局。键盘本身需要刷入对应的 v1.1 固件才能使用新行为。

- **兼容性** · 主机请求 USB Boot 协议时临时上报最多 6 个普通键，修饰键另计。切回 Report 协议后恢复完整上报。无线同时按键上限待实测。
- **旧键图** · 驱动移除无冲的启用、关闭和切换选项。v1.1 将这三个旧键码读作禁用，不改写原始键图。其他自定义键位和宏保持不变。

- **输入** · 逐键独立计时。按下与松开去抖分别可调，范围 0–8 ms，步进 0.1 ms。可选 SOCD，A/D 和 W/S 两组分别后按优先。
- **无线** · 蓝牙和 2.4 GHz 可分别设置浅睡与深睡。兼容的接收器可用于无线调参，刷机须用 USB 数据线。
- **键位与灯光** · 五层键图、32 个宏槽，Windows 与 Mac 独立记忆 Fn Lock。全局关灯后仍可按住 **Fn + 空格** 查看电量。

**进入 DFU 前**，按上表确认实际 PCB，备份配置并准备同型号恢复镜像。两款键盘的 DFU 标识相同，禁止混刷。主机测试已通过，两版的实机安装、恢复、无线表现和功耗仍待验证。

[macOS 与 Windows x64 刷写指南](https://github.com/meigyoku/nut65-open/blob/v1.1/flash/FLASH.zh-CN.md) · [AI 辅助使用](https://github.com/meigyoku/nut65-open/blob/v1.1/docs/AI-GUIDE.zh-CN.md) · [中文手册](https://github.com/meigyoku/nut65-open/releases/download/v1.1/NUT65-Open-zh.pdf)

---

[Offline Studio / 离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.1/NUT65.html) · [Source with dependencies / 完整源码](https://github.com/meigyoku/nut65-open/releases/download/v1.1/NUT65-Open-v1.1-source.zip) · [SHA-256](https://github.com/meigyoku/nut65-open/releases/download/v1.1/SHA256SUMS) · [Test data / 测试数据](https://github.com/meigyoku/nut65-open/blob/v1.1/docs/COMPARISON.md)
