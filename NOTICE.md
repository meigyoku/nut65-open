# Source and notices

NUT65 Open V9 RC1 is an independent modification for two Weikav keyboards. It is unaffiliated with Weikav, LEKU, Hangsheng, Westberry, QMK, VIA and the upstream maintainers. Product names identify hardware compatibility. No warranty is provided.

The NUT65 Open additions are licensed under GPL-2.0-or-later. See [LICENSE](LICENSE). The combined ARM builds are distributed under [GPL version 3](LICENSE-GPL-3.0) with the original notices and any applicable exceptions retained. The upstream files in the source archive retain their own licenses. Distribute the matching **NUT65-Open-V9-rc1.1-source.zip** alongside the release zip. It includes the original source files used by the build, patches, build scripts, Studio, tests, manual sources and USB updater. No proprietary receiver firmware or retail recovery image is supplied.

## Attribution

- [Hangsheng NUT65 and QMK](https://github.com/hangshengkeji/qmk_firmware/tree/3164abd395cd9396c54d6a7df4a03af3db45b8e2) supplies the keyboard, matrix, wireless transport and build system, including work by sdk66, JoyLee and QMK contributors. The linked ChibiOS runtime and supporting code carry additional notices in their original files.
- [Colorfulshadow Nut65CU](https://github.com/Colorfulshadow/Nut65CU/tree/a3a02cc1e2014f47d1000695c89820a33a68f4b5) supplies the CU hardware map and names, the shared fixes patch and the comparison implementation. See also [MoonZhe Nut65](https://github.com/MoonZhe/Nut65) for the earlier community work credited upstream.
- The configurator implements VIA protocol 12. Names and layout exchange follow the [VIA application](https://github.com/the-via/app/tree/3f1ddca4ebf6b37033f001529787269798a4fa9d/src/utils/key-to-byte). The two custom definitions are generated from the public board definition. Retail definitions are available from [Weikav](https://weikav.com/waikv-software/).
- The Python updater implements the [Westberry USB boot protocol](https://github.com/WestberryTech/wb32-dfu-updater/tree/1.0.0/docs) using a separately installed [libusb](https://libusb.info/). It ships without a vendor executable or driver.

V9 changes the board defaults, disables factory actions, makes battery display explicit, changes LED power management, adds bilingual Studio and guides, and batches keymap updates. See the source archive for the complete changes relative to the two upstream commits and instructions for reproducing the build.
