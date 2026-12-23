![Nocturne · NUT65 Open v1.2](https://raw.githubusercontent.com/meigyoku/nut65-open/v1.2/docs/nocturne.png)

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)**　·　**[打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　**[Download v1.2 / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65-Open-v1.2.zip)**

## Nocturne · NUT65 Open v1.2

A reliability update for saved settings and wireless typing. **Recommended for everyone on v1.0 or v1.1.** Valid settings, keymaps and macros carry over.

- **Saved settings** · In v1.1, losing power while the keyboard tidied its saved settings could lock storage permanently, even against a factory reset. v1.2 writes and checks a backup first, then recovers at the next start.
- **First keys after a break** · When the computer sleeps before the keyboard, the keys that wake the link are now held for up to 8 seconds and delivered in order. v1.1 lost them.
- **Wireless recovery** · Missed disconnect notices and failed channel changes are retried. Tap the current channel shortcut to reconnect. Old key presses are discarded instead of typed late.
- **Keys** · Keys held while light recording starts or stops no longer stick. Cut, Copy, Paste and Find use ⌘ in Mac mode. Fn Lock leaves custom keys alone on both systems. Tap-hold keys release after 2 ms instead of 10 ms.
- **Studio** · New wireless diagnostics show the channel, queue and retry counters. They never include typed content. Studio still works with v1.0 and v1.1.
- **Power** · With all lights off, the main chip wakes every 2 ms instead of every 0.4 or 0.6 ms before light sleep. Current draw has not been measured.

**Trade-off** · If the wireless module stops answering for more than about 0.25 seconds, v1.2 drops the unsent keys and reconnects. v1.1 kept them and typed them late. [Test data and known limits](https://github.com/meigyoku/nut65-open/blob/v1.2/docs/COMPARISON.md)

[USB installation for macOS and Windows x64](https://github.com/meigyoku/nut65-open/blob/v1.2/flash/FLASH.md) · [Guided setup](https://github.com/meigyoku/nut65-open/blob/v1.2/docs/AI-GUIDE.md) · [English manual](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65-Open-en.pdf)

| Board / 型号 | Image inside the package / 包内镜像 | USB | Firmware ID |
| --- | --- | --- | --- |
| Standard / 普通版 | `NUT65-Standard-E51A.bin` | `342D:E51A` | `4E36010D` |
| CU | `NUT65-CU-E545.bin` | `342D:E545` | `4E36020D` |

**Before flashing**, verify the physical PCB, save your settings and prepare a matching recovery image. Both bootloaders show `342D:DFA0`. Never cross-flash. Host tests pass. Physical installation, recovery, wireless performance and power draw still need verification on both models. If Studio reports damaged settings after the update, hold **Fn + Esc** for 5 seconds to reset, then import your backup.

## 夜曲 · NUT65 Open v1.2

本次更新重点修复设置保存与无线输入的可靠性。**建议 v1.0 和 v1.1 用户升级。** 有效的设置、键图和宏会保留。

- **设置保存** · v1.1 整理已存设置时若突然断电，存储可能永久锁死，恢复出厂也无效。v1.2 先写好并校验备份，下次开机自动恢复。
- **久置后的首键** · 电脑先休眠、键盘后休眠时，唤醒连接的按键现在最多保留 8 秒并按顺序送出。v1.1 会丢掉这几个键。
- **无线恢复** · 漏掉的断开通知和失败的选通道会自动重试。短按当前通道的组合键即可重连。过期的按键会丢弃，不会延迟打出。
- **按键** · 开始或结束灯光录制时按住的键不再卡住。剪切、复制、粘贴、查找在 Mac 模式下使用 ⌘。两套系统的 Fn Lock 都不覆盖自定义键位。点按与长按复合键的松开等待由 10 ms 缩短为 2 ms。
- **驱动** · 新增无线诊断，可查看当前通道、按键积压和重试次数，不含输入内容。仍可连接 v1.0 和 v1.1。
- **功耗** · 灯光全灭、进入浅睡前，主控由每 0.4 或 0.6 ms 唤醒一次改为每 2 ms 一次。实际电流尚未测量。

**取舍** · 无线模块停止应答超过约 0.25 秒时，v1.2 会丢弃尚未送出的按键并重新连接。v1.1 会留到恢复后延迟打出。[测试数据与已知限制](https://github.com/meigyoku/nut65-open/blob/v1.2/docs/COMPARISON.md)

**进入 DFU 前**，按上表确认实际 PCB，备份配置并准备同型号恢复镜像。两款键盘的 DFU 标识相同，禁止混刷。主机测试已通过，两版的实机安装、恢复、无线表现和功耗仍待验证。升级后若 Studio 提示设置已损坏，按住 **Fn + Esc** 5 秒恢复出厂，再导入备份。

[macOS 与 Windows x64 刷写指南](https://github.com/meigyoku/nut65-open/blob/v1.2/flash/FLASH.zh-CN.md) · [AI 辅助使用](https://github.com/meigyoku/nut65-open/blob/v1.2/docs/AI-GUIDE.zh-CN.md) · [中文手册](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65-Open-zh.pdf)

---

[Offline Studio / 离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65.html) · [Source with dependencies / 完整源码](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65-Open-v1.2-source.zip) · [SHA-256](https://github.com/meigyoku/nut65-open/releases/download/v1.2/SHA256SUMS) · [Test data / 测试数据](https://github.com/meigyoku/nut65-open/blob/v1.2/docs/COMPARISON.md)
