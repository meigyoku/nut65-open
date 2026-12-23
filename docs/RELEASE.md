![Nocturne · NUT65 Open](https://raw.githubusercontent.com/meigyoku/nut65-open/v1.2.1/docs/nocturne.png)

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)**　·　**[打开中文驱动](https://meigyoku.github.io/nut65-open/#zh-CN)**　·　**[Download v1.2.1 / 下载完整包](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1.zip)**

## Studio update · NUT65 Open v1.2.1

**Only Studio changed. The firmware is the same as v1.2, byte for byte.** Already on v1.2? Do not flash again. Open Studio online or download the new offline copy. Typing and power use are unaffected.

- **Backups you can trust** · With a keyboard connected, **Full backup** now saves what is stored on the keyboard. It used to save the draft on the page, including edits you had not applied. Without a keyboard the button reads **Export draft** and the file name says `draft`. File names include the firmware version, date and time. Backups from earlier versions still import.
- **Messages you can see** · Results and errors now stay at the top while you scroll. Connection errors used to appear in the footer, often out of view.
- **No more misplaced clicks** · The first edit after connecting shifted the page by about 35 pixels, so a second click could assign the wrong key. The page now stays still.
- **Fewer interrupted reads** · A lost reply is requested again, up to three attempts. Writes are still sent once and verified. Applying only lighting, input or sleep settings no longer reads every key and macro.
- **Drafts are protected** · Studio asks before you close or reload a page with edits you have not applied.
- **Easier to read** · Larger key labels, and a smaller keyboard preview in Input, Sleep and Test.

**Tested with** simulated keyboards in desktop Chrome, in English and Chinese. This Studio version has not been tried with a physical keyboard. If anything looks wrong, [Studio v1.2](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65.html) still works with the same firmware.

**Coming from v1.0 or v1.1?** Read what changed in the [v1.2 firmware](https://github.com/meigyoku/nut65-open/releases/tag/v1.2), then follow the [USB installation guide](https://github.com/meigyoku/nut65-open/blob/v1.2.1/flash/FLASH.md) or the [guided setup](https://github.com/meigyoku/nut65-open/blob/v1.2.1/docs/AI-GUIDE.md).

| Board / 型号 | Image inside the package / 包内镜像 | USB | Firmware ID |
| --- | --- | --- | --- |
| Standard / 普通版 | `NUT65-Standard-E51A.bin` | `342D:E51A` | `4E36010D` |
| CU | `NUT65-CU-E545.bin` | `342D:E545` | `4E36020D` |

**Before flashing**, verify the physical PCB, save your settings and prepare a matching recovery image. Both bootloaders show `342D:DFA0`. Never cross-flash. Physical installation, recovery, wireless performance and power draw still need verification on both models.

## 驱动更新 · NUT65 Open v1.2.1

**这次只更新网页驱动，固件与 v1.2 逐字节相同。** 已经在用 v1.2 的键盘不需要重新刷写，直接打开在线驱动，或下载新的离线网页即可。输入表现和功耗不受影响。

- **备份更可靠** · 连着键盘时，「完整备份」现在保存键盘里的实际设置。以前保存的是页面草稿，会混入还没应用的改动。没连键盘时，按钮显示「导出草稿」，文件名带 `draft`。文件名会写明固件版本、日期和时间。以前的备份仍可导入。
- **提示看得见** · 结果和出错提示固定在顶部，滚动时也能看到。以前连接出错的提示在页面底部，经常在屏幕外。
- **不再误点** · 以前连接后第一次改动时，页面会上移约 35 像素，再点一下可能选错按键。现在页面不会移动。
- **读取更稳** · 没收到回应时自动重新请求，最多 3 次。写入仍只发送一次并回读核对。只改灯光、输入或休眠设置时，不再重读全部键位和宏。
- **草稿有提醒** · 有改动还没应用时，关闭或刷新网页会先询问。
- **更易读** · 键帽文字更大，「输入」「休眠」「测试」页的键盘预览更小。

**测试范围** · 在桌面 Chrome 中用模拟键盘测试了中英文界面，这一版驱动尚未用实体键盘试过。如有异常，[v1.2 的离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.2/NUT65.html)仍可用于同一固件。

**还在用 v1.0 或 v1.1？** 请先看 [v1.2 固件的更新内容](https://github.com/meigyoku/nut65-open/releases/tag/v1.2)，再按[有线刷写指南](https://github.com/meigyoku/nut65-open/blob/v1.2.1/flash/FLASH.zh-CN.md)或 [AI 辅助指南](https://github.com/meigyoku/nut65-open/blob/v1.2.1/docs/AI-GUIDE.zh-CN.md)操作。

**进入 DFU 前**，按上表确认实际 PCB，备份配置并准备同型号恢复镜像。两款键盘的 DFU 标识相同，禁止混刷。两版的实机安装、恢复、无线表现和功耗仍待验证。

---

[Offline Studio / 离线驱动](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65.html) · [English manual](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-en.pdf) · [中文手册](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-zh.pdf) · [Source with dependencies / 完整源码](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1-source.zip) · [SHA-256](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/SHA256SUMS)
