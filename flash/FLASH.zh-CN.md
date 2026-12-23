# 通过 USB 刷写 NUT65 Open v1.2

[English](FLASH.md)

**刷写前请先准备恢复方案。** 刷写工具已通过模拟 USB 测试，两种型号在 macOS 和 Windows 上的实机刷写和恢复仍待验证。请使用恢复方式明确的键盘，备好同型号恢复镜像和备用输入设备。

发布包提供 [AI 辅助指南](https://github.com/meigyoku/nut65-open/blob/v1.2.1/docs/AI-GUIDE.zh-CN.md)、电脑环境诊断和可选的 DFU 接口检查。由你本人启动并确认写入。

## 1. 确认型号并备份

| PCB | 型号参数 | 应用 USB 标识 | `firmware/` 下的镜像 | 预期固件标识 |
| --- | --- | --- | --- | --- |
| 普通版 | `standard` | `342D:E51A` | `NUT65-Standard-E51A.bin` | `4E36010D` |
| CU 版 | `cu` | `342D:E545` | `NUT65-CU-E545.bin` | `4E36020D` |

两版进入 DFU 后均显示 `342D:DFA0`。应用 USB 标识由现有固件提供。**请另行核实实际 PCB 型号。** 如果无法确认硬件版本或型号，请停止操作。

- **进入 DFU 前**，用当前固件配套工具导出键图、宏和设置，妥善保管。[方案商公开实现](https://github.com/hangshengkeji/qmk_firmware/blob/3164abd395cd9396c54d6a7df4a03af3db45b8e2/keyboards/leku/nut65/nut65.c#L987-L992)在进入 DFU 时会使设置失效。首次安装可能会初始化为新版默认值。
- 先取得适合该 PCB 的可靠应用镜像、恢复工具和通过硬件进入引导程序的明确方法。导出的设置和 VIA 定义均不能恢复固件。刷写工具只在内存中保留读数，不保存备份。
- 从可信来源取得**发布包**并完整解压。在含有 `flash.py`、`SHA256SUMS`、`firmware/` 和 `NUT65.html` 的文件夹中打开终端。校验清单用于检查文件完整性，发布包来源仍须单独核实。

## 2. 准备电脑并离线核对镜像

使用 Python 3.11 及以上版本和 [libusb](https://libusb.info/) 1.0.27 及以上版本。无需额外的 Python 包、编译器或外部刷写命令行工具。下方以普通版为例，CU 版在检查和刷写时均将最后一个参数 `standard` 改为 `cu`。只运行对应系统和型号的命令。

### macOS

使用适合本机架构的 [Python](https://www.python.org/downloads/macos/) 和安装在 `/opt/homebrew` 或 `/usr/local` 下的 [Homebrew libusb](https://formulae.brew.sh/formula/libusb)。

```sh
brew install libusb
python3 -I -B flash.py check standard
```

### Windows x64

安装 [64 位 Python](https://www.python.org/downloads/windows/)，将 [MSYS2](https://www.msys2.org/) 安装在 `C:\msys64`。在 **MSYS2 UCRT64** 终端中安装 [libusb 运行库](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-libusb)。

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-libusb
```

刷写工具会查找 `C:\msys64\ucrt64\bin\libusb-1.0.dll`。在解压后的发布包文件夹中打开 **PowerShell**，运行离线检查。

```powershell
py -3 -I -B flash.py check standard
```

Windows 的 DFU 接口需要 [342D:DFA0 对应的 WinUSB 驱动](https://github.com/qmk/qmk_firmware/blob/master/util/drivers.txt)。若缺少驱动，可关闭 [QMK Toolbox](https://github.com/qmk/qmk_toolbox) 的 Auto-Flash，用它安装驱动后退出。请勿更换键盘和接收器的 HID 驱动。

`check` 命令不访问 USB。它会检查所选镜像的 SHA-256、大小、向量表、应用型号和 ARM 镜像中的 v1.2 设备标识。看到 `Offline check passed` 后再继续。

## 3. 进入 DFU 并刷写单把键盘

1. 关闭 Studio、VIA 和其他 USB 工具。拔掉接收器、其他 NUT65 和其他 DFU 设备。用数据线将目标键盘直连电脑，确保供电稳定并防止电脑休眠。
2. 使用支持此操作的定制默认键图时，先按 **Fn + T** 选有线。按住 **Fn**，再按住**右 Shift**，点按 **Esc** 后全部松开。**单独长按 Fn + Esc 会重置设置。** 对于零售固件或改过键的键盘，按现有固件的说明进入 DFU。不要假定按住 Esc 插线一定有效。
3. 在同一终端中运行对应命令。

| 系统 | 实物型号 | 仅用户本人执行 |
| --- | --- | --- |
| macOS | 普通版 | `python3 -I -B flash.py flash standard` |
| macOS | CU 版 | `python3 -I -B flash.py flash cu` |
| Windows PowerShell | 普通版 | `py -3 -I -B flash.py flash standard` |
| Windows PowerShell | CU 版 | `py -3 -I -B flash.py flash cu` |

4. 核对镜像、PCB 及读到的 USB 标识。工具要求只连接一台 WB32 DFU 设备，会校验芯片信息并对比两次完整的原应用读数。全部一致时，普通版输入 **`FLASH E51A`**，CU 版输入 **`FLASH E545`**。输入其他内容会在写入前取消操作。
5. 保持线缆连接。工具从 `0x08000000` 开始，只更新有变化的 256 字节页，保留最后一页中超出镜像范围的数据，并逐页回读核对。随后完整回读两次，连同未改写的区域一起核验，通过后才请求复位。全程不会解除保护、整片擦除或更新接收器和无线模块。
6. 出现 `Reset accepted` 后等待 USB 重新连接。用桌面版 Chrome 或 Edge 打开 `NUT65.html`，连接后将设备信息中的固件版本与表格核对。检查按键与设置后，再决定是否恢复兼容的数据。

## 异常和恢复

- **写入前** — 如遇保护、型号冲突、读取不稳定、缺少恢复资料或镜像来源不明，请停止。核查数据线、DFU 设备数量、驱动和 PCB。不要绕过型号或保护检查。
- **写入或回读时** — 保持供电和 DFU 状态，保存错误信息。排除问题后，只有现有应用的向量表和型号仍可通过检查时，才可用同一份已核验的发布包重试。中断写入可能使其失效。若检查失败，请使用厂家指定的恢复方法和匹配的应用镜像。无法进入 DFU 时请向厂家求助。
- **回读通过后** — 复位报错可能是设备在应答前已断开。先检查 USB 枚举和 Studio。若仍在 DFU，按该 PCB 的说明复位。不要混刷其他型号或直接回刷整片备份。

随包的[刷写工具](flash.py)独立实现了芯片厂商的 [USB 自举协议 V1.0 第 4.2.1 至 4.2.5 节](https://github.com/WestberryTech/wb32-dfu-updater/tree/1.0.0/docs)。[原厂命令行工具](https://github.com/WestberryTech/wb32-dfu-updater/blob/1.0.0/src_common/dfufwdevice.c#L137-L208)可能在倒计时结束后更改读保护。随包工具在收到读保护响应后会停止操作。
