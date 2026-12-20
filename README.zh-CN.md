![夜曲 · NUT65 Open V9 RC1，适用于普通版与 CU 版](docs/nocturne.png)

<p align="center">
  <a href="README.md">English</a>　·　<b>简体中文</b>　·　<a href="https://github.com/meigyoku/nut65-open/releases/tag/v9-rc1.1">发布说明</a>　·　<a href="docs/COMPARISON.md">测试结果</a>　·　<a href="docs/BUILD.md">源码构建</a>
</p>

# NUT65 Open

**Nocturne（夜曲）** 是为**维咖 NUT65 普通版与 CU 版**制作的第三方 QMK 开源固件。打开一个离线 HTML 文件，就能分别调节按下与松开的去抖时间、设置两种无线连接的休眠时间，或编辑五层键图。

**[打开在线驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　[AI 辅助使用与刷机](docs/AI-GUIDE.zh-CN.md)　·　[有线刷写指南](flash/FLASH.zh-CN.md)

**[下载 RC1.1 完整包](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-V9-rc1.1.zip)**　·　[离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65.html)　·　[中文手册（PDF）](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-zh.pdf)　·　[English guide (PDF)](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-en.pdf)

> [!IMPORTANT]
> **当前为候选测试版。** 本机模拟通过。两款 PCB 的 Open V9 刷写、恢复、无线体验和功耗仍待实机验证。请先确认实际型号、准备同型号恢复镜像，再阅读 [USB 刷写指南](flash/FLASH.zh-CN.md)。

## 先试用 Studio

用桌面 Chrome 或 Edge [直接打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)。不用连接就能预览 67 键布局。连接时由你选择并授权设备，支持的键盘会向页面提供键图、宏和配置。当前驱动在浏览器内处理这些数据，无需登录。也可下载同一份 HTML 离线使用。切换语言会重载页面，请先导出草稿。

## 让 AI 帮忙

**RC1.1 只更新辅助工具，已安装 Open V9 RC1 无需重刷。** 解压完整包或下载整个仓库，在 WorkBuddy 等助手中打开含有 [AGENTS.md](AGENTS.md) 的文件夹。源码目录中的助手可获取并校验固定发布包。详见[分步指南与故障排查](docs/AI-GUIDE.zh-CN.md)。

> 先读根目录 AGENTS.md 和中文引导。一次只做一步，先判断我需要调参还是升级。若需要升级，先检查电脑环境。未经同意不要访问 USB。不要替我启动刷写或输入确认。

![Studio 中文界面，展示 Windows Fn 层、蓝牙槽位和按键库](docs/studio-zh.png)

## 核心功能

| 功能 | 使用体验 |
| --- | --- |
| **逐键计时，按下与松开分开调** | 连按时，第二个键不会让第一个键重新等待。全键盘共用一组按下和松开阈值，均可在 **0–8 ms** 内按 **0.1 ms** 调节，默认各 4 ms。 |
| **SOCD 后按优先** | A/D、W/S 两组独立处理。按住 A 再按 D 时输出 D，松开 D 后恢复 A。默认关闭。 |
| **2.4 GHz 无线调参** | 通过兼容接收器读取键图、调整设置，键盘无需插线。详见[接收器支持范围](#接收器支持范围)。 |
| **两段式无线休眠** | 2.4 GHz 和蓝牙可分别设置。浅睡可选 5–240 秒，深睡可选 1–30 分钟的预设档位，可单独关闭任一档。正常待机时两档都保留无线通道。 |
| **自动切换有线与无线** | 电脑识别键盘后自动切到 USB，拔线回到之前的无线设备。接充电器时仍可无线打字。 |
| **灯光按需供电** | 关闭全局 RGB 并退出律动后，无提示时切断灯珠供电和升压。关灯后仍可按住 **Fn + 空格** 查看电量。 |
| **Windows 与 Mac 独立键层** | 两套系统分别记忆 Fn Lock。可直接分配聚焦搜索、调度中心、地球仪、听写等 Mac 功能键。 |
| **改键、宏与备份** | 支持五个键层，32 个宏槽共用 2,382 字节。可先预览、备份并核对改动，应用后 Studio 会自动回读验证。 |

## 选择型号

| 型号 | 灯珠 | 应用 USB 标识 | V9 固件标识 | 包内镜像 |
| --- | --- | --- | --- | --- |
| 普通版 | 71 颗主区灯 + 80 颗灯带 | `342D:E51A` | `4E360109` | `NUT65-Standard-E51A.bin` |
| CU 版 | 8 颗指示灯 + 80 颗灯带 | `342D:E545` | `4E360209` | `NUT65-CU-E545.bin` |

**两版严禁混刷。** 两款键盘的 DFU 标识均为 `342D:DFA0`，请在进入 DFU 前确认实际 PCB。刷写工具仅更新键盘主控。

1. **进入 DFU 前**，用当前固件对应的驱动备份键图、宏和设置。首次迁移可能初始化存储，请妥善保管备份。
2. 完整解压[发布包](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-V9-rc1.1.zip)，按 [macOS 或 Windows x64 刷写指南](flash/FLASH.zh-CN.md)离线核对镜像。确认已备好恢复文件，并且可以重新进入 DFU，再通过 USB 刷写。
3. 升级后用数据线重连，在「测试」中核对固件标识、键图和参数。Studio 支持本项目的 V4 至 V9 定制固件，其他固件可能仅可查询单键。

## 接收器支持范围

使用已配对且提供 VIA 接口的 2.4 GHz 接收器，按 **Fn + R**，在 Studio 中点击「连接键盘」，选择接收器并核对型号。首次读取超时时，可刷新后再点「读取 VIA」。浏览器找不到接收器时，请改用数据线。刷写固件始终需要 USB 有线连接。

普通版 V7 已用 Studio 通过接收器修改主灯速度、回读确认并恢复原值。普通版 V8 另通过接收器只读核对了 450 个键图位置和 15 项参数。**Open V9 和 CU 版仍待接收器实机验证。**

## 常用快捷键

| 快捷键 | 作用 |
| --- | --- |
| **Fn + Q / W / E** · **Fn + R** · **Fn + T** | 依次选择蓝牙 1–3、2.4 GHz 和 USB。长按无线组合键 3 秒配对。 |
| **Fn + M** · **Fn + 右 Alt 所在键** | 长按 Fn + M 3 秒切换系统。按 Fn + 右 Alt 所在键切换当前系统的 Fn Lock。 |
| **Fn + 空格** · **Fn + N** | 按住 Fn + 空格查看电量，按 Fn + N 切换全键无冲。单独按住 Fn 只切层。 |
| **Fn + Esc** | **按住超过 5 秒会清除设置。** 升级前请核对[正确的 DFU 组合键](flash/FLASH.zh-CN.md)。 |

浅睡和深睡都从最后一次输入开始计时。2.4 GHz 默认 30 秒浅睡、10 分钟深睡，三个蓝牙槽共用 15 秒浅睡、15 分钟深睡。升级时保留有效的旧设置。

## 测到了什么

- **重叠按键。** 去抖阈值同为 8 ms 时，Open 在 **128/128** 组模拟输入中完整保留两键，方案商公开 QMK 代码和所测 Nut65CU 社区版本各为 **92/128**。三者的单键确认时间都是 8 ms。[方法、原始数据与限制](docs/COMPARISON.md)
- **改键写入。** 在[模拟整张键图变更](tests/open-studio.cjs)时，同样修改 450 个位置，写入指令从 V8 的 450 条降到 **V9 的 33 条**。每包最多合并 14 个相邻按键，只改一个键时仍只写该位置。

以上数据衡量去抖表现和写入指令数量。整机延迟与续航仍需实测。V9 还停用了工厂测试动作，同步灯带亮度为零且无其他用灯需求时可以断电。

[构建与测试](docs/BUILD.md) · [配套源码包](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-V9-rc1.1-source.zip) · [校验清单](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/SHA256SUMS) · [许可和致谢](NOTICE.md) · [反馈问题](https://github.com/meigyoku/nut65-open/issues)
