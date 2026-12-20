![Nocturne · NUT65 Open V9 RC1](https://raw.githubusercontent.com/meigyoku/nut65-open/v9-rc1/docs/nocturne.png)

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)** · **[打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)** · [Download RC1.1 / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-V9-rc1.1.zip)

## Nocturne · Guided setup

**Already running NUT65 Open V9 RC1? No reflash needed.** This update keeps both firmware images, the updater, Studio and the PDFs byte-for-byte identical. Open the online Studio in desktop Chrome or Edge, or keep the [offline HTML](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65.html).

- **Assistant support** includes a short AGENTS.md in the package and the source archive. Open the extracted folder and use the [starter prompt](https://github.com/meigyoku/nut65-open/blob/v9-rc1.1/docs/AI-GUIDE.md).
- **Read-only checks** cover the host environment and, separately, the DFU interface. The source downloader verifies a fixed version before extraction. It never runs the updater.
- **You control the write.** Confirm the physical PCB, make a private backup and prepare a matching recovery image before DFU. Read the [USB guide](https://github.com/meigyoku/nut65-open/blob/v9-rc1.1/flash/FLASH.md) before updating. The online configurator cannot flash firmware.

| Physical board / 实物 | Application USB | Open V9 ID |
| --- | --- | --- |
| Standard / 普通版 | `342D:E51A` | `4E360109` |
| CU | `342D:E545` | `4E360209` |

Both models share `342D:DFA0` in DFU. Never cross-flash. Both Open builds remain release candidates pending physical update, recovery, wireless and power testing.

## 夜曲 · 在线驱动和 AI 辅助指南

**已安装 Open V9 RC1 的用户无需重刷。** 本次只更新辅助工具与引导。两份固件、刷写器、Studio 和 PDF 均保留原字节。桌面 Chrome 和 Edge 可直接打开中文驱动，仍支持离线版。

- 用户包和源码包均提供 AGENTS.md。在助手中打开解压后的文件夹，使用[中文引导词](https://github.com/meigyoku/nut65-open/blob/v9-rc1.1/docs/AI-GUIDE.zh-CN.md)。
- 诊断工具分开检查电脑环境与 DFU 接口。源码中的下载助手只获取锁定版本，先校验再解压，不会执行刷写。
- 刷写前请先核实实际 PCB、私下备份设置、备好同型号恢复镜像。由你本人按[有线刷写指南](https://github.com/meigyoku/nut65-open/blob/v9-rc1.1/flash/FLASH.zh-CN.md)操作，并完成最终确认。网页不能刷机。

两版 DFU 标识相同，禁止混刷。两款 Open 固件均为候选版，实机升级、恢复、无线和功耗仍待验证。

[English PDF](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-en.pdf) · [中文 PDF](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-zh.pdf) · [Checksums / 校验清单](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/SHA256SUMS) · [Source / 完整源码](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/NUT65-Open-V9-rc1.1-source.zip)
