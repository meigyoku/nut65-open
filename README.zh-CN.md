![夜曲 · NUT65 Open v1.2，适用于普通版与 CU 版](docs/nocturne.png)

<p align="center">
  <a href="README.md">English</a>　·　<b>简体中文</b>　·　<a href="https://github.com/meigyoku/nut65-open/releases/tag/v1.2.1">发布说明</a>　·　<a href="docs/COMPARISON.md">测试结果</a>　·　<a href="docs/BUILD.md">源码构建</a>
</p>

# NUT65 Open · 夜曲 v1.2.1

**Nocturne（夜曲）** 是为**维咖 NUT65 普通版与 CU 版**制作的第三方 QMK 开源固件。打开在线驱动或离线 HTML，就能分别调节按下与松开的去抖时间、设置两种无线连接的休眠时间，或编辑五层键图。

**[打开在线驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　[AI 辅助使用与刷机](docs/AI-GUIDE.zh-CN.md)　·　[有线刷写指南](flash/FLASH.zh-CN.md)

**[下载 v1.2.1 完整包](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1.zip)**　·　[离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65.html)　·　[中文手册（PDF）](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-zh.pdf)　·　[English guide (PDF)](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-en.pdf)

> [!IMPORTANT]
> **刷写前**，请先核对实际 PCB，备份配置并准备同型号恢复镜像。两款键盘已通过主机模拟，实机刷写、恢复、无线体验与功耗仍待验证。[USB 刷写指南](flash/FLASH.zh-CN.md)

## v1.2.1 更新

**这次只更新网页驱动，固件与 v1.2 完全相同，不需要重新刷写。** 完整备份改为保存键盘里的实际设置，不再是页面草稿。提示始终看得见，页面不再移动导致误点，没收到回应时会自动重新请求。有改动没应用时，关闭网页前会先询问。目前只用模拟键盘测试过。[完整说明](https://github.com/meigyoku/nut65-open/releases/tag/v1.2.1)

## v1.2 固件更新

- **断电不再锁死设置。** v1.1 整理已存设置时若突然断电，存储可能永久锁死。v1.2 先写好并校验一份备份，下次开机自动完成恢复。
- **久置后的首键。** 电脑先休眠、键盘后休眠时，v1.1 会丢掉唤醒连接的那几个键。v1.2 在重连期间最多保留 8 秒。
- **无线恢复。** 能识别漏掉的断开通知和失败的选通道，并自动重试。短按当前通道的组合键即可重连。过期的按键会丢弃，不会延迟打出。
- **按键与快捷键。** 开始或结束灯光录制时按住的键不再卡住。剪切、复制、粘贴、查找在 Mac 模式下使用 ⌘。两套系统的 Fn Lock 都不覆盖自定义键位。
- **无线诊断。** Studio 可读取当前通道、按键积压和重试次数，不读取输入内容。

从 v1.0 或 v1.1 升级会保留有效的设置、键图和宏。[测试内容与已知限制](docs/COMPARISON.md#v12-against-v11)

## 先试用 Studio

用桌面 Chrome 或 Edge [直接打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)。不用连接就能预览 67 键布局。连接时由你选择并授权设备，支持的键盘会向页面提供键图、宏和配置。当前驱动在浏览器内处理这些数据，无需登录。也可下载同一份 HTML 离线使用。切换语言会重载页面，请先导出草稿。

## 让 AI 帮忙

解压完整包或下载整个仓库，在 WorkBuddy 等助手中打开含有 [AGENTS.md](AGENTS.md) 的文件夹。源码目录中的助手可获取并校验固定发布包。详见[分步指南与故障排查](docs/AI-GUIDE.zh-CN.md)。

> 先读根目录 AGENTS.md 和中文引导。一次只做一步，先判断我需要调参还是安装固件。若需要安装，先检查电脑环境。未经同意不要访问 USB。不要替我启动刷写或输入确认。

![Studio 中文界面，展示 Windows Fn 层、蓝牙槽位和按键库](docs/studio-zh.png)

## 核心功能

| 功能 | 使用体验 |
| --- | --- |
| **全键无冲** | NKRO 固定开启。主机请求 USB Boot 协议时，临时使用 6 个普通键槽，修饰键另计。无线同时按键上限待实测。 |
| **逐键计时，按下与松开分开调** | 连按时，第二个键不会让第一个键重新等待。全键盘共用一组按下和松开阈值，均可在 **0–8 ms** 内按 **0.1 ms** 调节，默认各 4 ms。 |
| **SOCD 后按优先** | A/D、W/S 两组独立处理。按住 A 再按 D 时输出 D，松开 D 后恢复 A。默认关闭。 |
| **2.4 GHz 无线调参** | 通过兼容接收器读取键图、调整设置，键盘无需插线。详见[接收器支持范围](#接收器支持范围)。 |
| **两段式无线休眠** | 2.4 GHz 和蓝牙可分别设置。浅睡可选 5–240 秒，深睡可选 1–30 分钟的预设档位，可单独关闭任一档。正常待机时两档都保留无线通道。 |
| **自动切换有线与无线** | 电脑识别键盘后自动切到 USB，拔线回到之前的无线设备。接充电器时仍可无线打字。 |
| **灯光按需供电** | 关闭全局 RGB 并退出律动后，无提示时切断灯珠供电和升压。关灯后仍可按住 **Fn + 空格** 查看电量。 |
| **Windows 与 Mac 独立键层** | 两套系统分别记忆 Fn Lock。可直接分配聚焦搜索、调度中心、地球仪、听写等 Mac 功能键。 |
| **改键、宏与备份** | 支持五个键层，32 个宏槽共用 2,382 字节。可先预览、备份并核对改动，应用后 Studio 会自动回读验证。 |

## 选择型号

| 型号 | 灯珠 | 应用 USB 标识 | 固件标识 | 包内镜像 |
| --- | --- | --- | --- | --- |
| 普通版 | 71 颗主区灯 + 80 颗灯带 | `342D:E51A` | `4E36010D` | `NUT65-Standard-E51A.bin` |
| CU 版 | 8 颗指示灯 + 80 颗灯带 | `342D:E545` | `4E36020D` | `NUT65-CU-E545.bin` |

**两版严禁混刷。** 两款键盘的 DFU 标识均为 `342D:DFA0`，请在进入 DFU 前确认实际 PCB。刷写工具仅更新键盘主控。

1. **进入 DFU 前**，用当前固件对应的驱动备份键图、宏和设置。首次迁移可能初始化存储，请妥善保管备份。
2. 完整解压[发布包](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1.zip)，按 [macOS 或 Windows x64 刷写指南](flash/FLASH.zh-CN.md)离线核对镜像。确认已备好恢复文件，并且可以重新进入 DFU，再通过 USB 刷写。
3. 刷写完成后用数据线重连，在 Studio 的「测试」中对照上表核对固件标识，再检查键图和参数。未适配的固件可能仅支持查询单键。

## 接收器支持范围

使用已配对且提供 VIA 接口的 2.4 GHz 接收器，按 **Fn + R**，在 Studio 中点击「连接键盘」，选择接收器并核对型号。首次读取超时时，可刷新后再点「读取 VIA」。浏览器找不到接收器时，请改用数据线。刷写固件始终需要 USB 有线连接。

能否无线调参取决于接收器是否提供 VIA 接口。**两个型号的接收器兼容性均待实机验证。**

## 常用快捷键

Windows 和 Mac 的 **Fn + N** 默认留空，可自行改键。原有自定义映射继续生效，旧版三个无冲控制键码按禁用处理。Studio 在连接 v1.1 及以上版本的键盘时适配导入的草稿，原始备份不变。只打开新版 Studio 不会改变键盘上的固件。

| 快捷键 | 作用 |
| --- | --- |
| **Fn + Q / W / E** · **Fn + R** · **Fn + T** | 依次选择蓝牙 1–3、2.4 GHz 和 USB。长按无线组合键 3 秒配对。 |
| **Fn + M** · **Fn + 右 Alt 所在键** | 长按 Fn + M 3 秒切换系统。按 Fn + 右 Alt 所在键切换当前系统的 Fn Lock。 |
| **Fn + 空格** | 按住查看电量。单独按住 Fn 只切层。 |
| **Fn + Esc** | **按住超过 5 秒会清除设置。** 安装前请核对[正确的 DFU 组合键](flash/FLASH.zh-CN.md)。 |

浅睡和深睡都从最后一次输入开始计时。2.4 GHz 默认 30 秒浅睡、10 分钟深睡，三个蓝牙槽共用 15 秒浅睡、15 分钟深睡。

## 测到了什么

- **重叠按键。** 去抖阈值同为 8 ms 时，Open 在 **128/128** 组模拟输入中完整保留两键，方案商公开 QMK 代码和所测 Nut65CU 社区版本各为 **92/128**。三者的单键确认时间都是 8 ms。[方法、原始数据与限制](docs/COMPARISON.md)
- **改键写入。** Studio 每包最多合并 14 个相邻按键。在[模拟写入测试](tests/open-studio.cjs)中，修改全部 450 个位置共发出 **33 条写入指令**。只改一个键时仅写该位置。

以上数据衡量去抖表现和写入指令数量，整机延迟与续航仍需实测。

[构建与测试](docs/BUILD.md) · [配套源码包](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1-source.zip) · [校验清单](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/SHA256SUMS) · [许可和致谢](NOTICE.md) · [反馈问题](https://github.com/meigyoku/nut65-open/issues)
