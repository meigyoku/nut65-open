// SPDX-License-Identifier: GPL-2.0-or-later
// VIA protocol 12 (the-via/app 3f1ddca, src/utils/key-to-byte/v12.ts and
// advanced-keys.ts). key() uses the first name in VIA layouts.
// item() lets the UI prefer a firmware alias. NUT65's quantum/keycodes.h also has keys absent from VIA.
const KC = (() => {
  const names = new Map(), via = new Map(), entries = new Map(), events = new Map();
  const items = [];
  const hex = n => "0x" + n.toString(16).toUpperCase().padStart(4, "0");

  function register(code, keys) {
    const aliases = keys.split(" ");
    for (const alias of aliases) names.set(alias.toUpperCase(), code);
    return aliases[0];
  }
  function item(code, keys, label, title, group, danger = false) {
    const name = register(code, keys);
    const entry = {code, name, label, title, group, danger, aliases:keys};
    items.push(entry);
    entries.set(code, entry);
  }
  function key(code, keys, label, title, group, event = "", danger = false) {
    item(code, keys, label, title, group, danger);
    via.set(code, entries.get(code).name);
    if (event) events.set(event, code);
  }

  key(0x00, "KC_NO XXXXXXX KC_NONE", "None", tr("禁用，不发送按键并屏蔽下层键位"), tr("基础"));
  key(0x01, "KC_TRNS KC_TRANSPARENT _______ KC_TRANS", "Trans", tr("透明，继承下一有效层的同一位置"), tr("基础"));
  [..."ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890"].forEach((ch, i) => {
    const letter = i < 26;
    key(4 + i, "KC_" + ch, ch, (letter ? tr("字母 ") : tr("数字 ")) + ch, tr("基础"), (letter ? "Key" : "Digit") + ch);
  });
  key(0x28, "KC_ENT KC_ENTER", "Enter", tr("回车"), tr("基础"), "Enter");
  key(0x29, "KC_ESC KC_ESCAPE", "Esc", tr("退出"), tr("基础"), "Escape");
  key(0x2a, "KC_BSPC KC_BACKSPACE", "Backspace", tr("退格，向前删除"), tr("基础"), "Backspace");
  key(0x2b, "KC_TAB", "Tab", tr("制表符"), tr("基础"), "Tab");
  key(0x2c, "KC_SPC KC_SPACE", "Space", tr("空格"), tr("基础"), "Space");
  key(0x2d, "KC_MINS KC_MINUS", "-", tr("减号与下划线"), tr("基础"), "Minus");
  key(0x2e, "KC_EQL KC_EQUAL", "=", tr("等号与加号"), tr("基础"), "Equal");
  key(0x2f, "KC_LBRC KC_LEFT_BRACKET", "[", tr("左方括号"), tr("基础"), "BracketLeft");
  key(0x30, "KC_RBRC KC_RIGHT_BRACKET", "]", tr("右方括号"), tr("基础"), "BracketRight");
  key(0x31, "KC_BSLS KC_BACKSLASH", "\\", tr("反斜杠"), tr("基础"), "Backslash");
  key(0x32, "KC_NUHS KC_NONUS_HASH", "#", tr("非美式井号键"), tr("基础"));
  key(0x33, "KC_SCLN KC_SEMICOLON", ";", tr("分号"), tr("基础"), "Semicolon");
  key(0x34, "KC_QUOT KC_QUOTE", "'", tr("单引号"), tr("基础"), "Quote");
  key(0x35, "KC_GRV KC_GRAVE", "`", tr("反引号与波浪号"), tr("基础"), "Backquote");
  key(0x36, "KC_COMM KC_COMMA", ",", tr("逗号"), tr("基础"), "Comma");
  key(0x37, "KC_DOT", ".", tr("句号"), tr("基础"), "Period");
  key(0x38, "KC_SLSH KC_SLASH", "/", tr("正斜杠"), tr("基础"), "Slash");
  key(0x39, "KC_CAPS KC_CAPS_LOCK KC_CAPSLOCK", "Caps Lock", tr("大写锁定"), tr("基础"), "CapsLock");
  key(0xe0, "KC_LCTL KC_LEFT_CTRL KC_LCTRL", "LCtrl", tr("左 Ctrl / Control"), tr("基础"), "ControlLeft");
  key(0xe1, "KC_LSFT KC_LEFT_SHIFT", "LShift", tr("左 Shift"), tr("基础"), "ShiftLeft");
  key(0xe2, "KC_LALT KC_LEFT_ALT KC_LOPT", "LAlt", tr("左 Alt / Option"), tr("基础"), "AltLeft");
  key(0xe3, "KC_LGUI KC_LEFT_GUI KC_LCMD KC_LWIN", "LWin", tr("左 Windows / Command"), tr("基础"), "MetaLeft");
  key(0xe4, "KC_RCTL KC_RIGHT_CTRL KC_RCTRL", "RCtrl", tr("右 Ctrl / Control"), tr("基础"), "ControlRight");
  key(0xe5, "KC_RSFT KC_RIGHT_SHIFT", "RShift", tr("右 Shift"), tr("基础"), "ShiftRight");
  key(0xe6, "KC_RALT KC_RIGHT_ALT KC_ROPT KC_ALGR", "RAlt", tr("右 Alt / Option"), tr("基础"), "AltRight");
  key(0xe7, "KC_RGUI KC_RIGHT_GUI KC_RCMD KC_RWIN", "RWin", tr("右 Windows / Command"), tr("基础"), "MetaRight");
  key(0x4f, "KC_RGHT KC_RIGHT", "→", tr("向右"), tr("基础"), "ArrowRight");
  key(0x50, "KC_LEFT", "←", tr("向左"), tr("基础"), "ArrowLeft");
  key(0x51, "KC_DOWN", "↓", tr("向下"), tr("基础"), "ArrowDown");
  key(0x52, "KC_UP", "↑", tr("向上"), tr("基础"), "ArrowUp");

  for (let i = 1; i <= 24; i++) {
    key((i <= 12 ? 0x39 : 0x5b) + i, "KC_F" + i, "F" + i, tr("功能键 F") + i, tr("功能"), "F" + i);
  }
  key(0x46, "KC_PSCR KC_PRINT_SCREEN", "PrtSc", tr("打印屏幕 / 截屏"), tr("功能"), "PrintScreen");
  key(0x47, "KC_SLCK KC_SCROLL_LOCK KC_SCRL KC_BRMD KC_SCROLLLOCK", "ScrLk", tr("滚动锁定（Scroll Lock）"), tr("功能"), "ScrollLock");
  key(0x48, "KC_PAUS KC_PAUSE KC_BRK KC_BRMU", "Pause", tr("暂停 / 中断"), tr("功能"), "Pause");
  key(0x49, "KC_INS KC_INSERT", "Ins", tr("插入"), tr("功能"), "Insert");
  key(0x4a, "KC_HOME", "Home", tr("行首"), tr("功能"), "Home");
  key(0x4b, "KC_PGUP KC_PAGE_UP", "PgUp", tr("向上翻页"), tr("功能"), "PageUp");
  key(0x4c, "KC_DEL KC_DELETE", "Del", tr("向后删除"), tr("功能"), "Delete");
  key(0x4d, "KC_END", "End", tr("行尾"), tr("功能"), "End");
  key(0x4e, "KC_PGDN KC_PAGE_DOWN", "PgDn", tr("向下翻页"), tr("功能"), "PageDown");
  key(0x53, "KC_NLCK KC_NUM_LOCK KC_NUM KC_NUMLOCK", "Num Lock", tr("数字锁定"), tr("功能"), "NumLock");
  key(0x54, "KC_PSLS KC_KP_SLASH", "KP /", tr("小键盘除号"), tr("功能"), "NumpadDivide");
  key(0x55, "KC_PAST KC_KP_ASTERISK", "KP *", tr("小键盘乘号"), tr("功能"), "NumpadMultiply");
  key(0x56, "KC_PMNS KC_KP_MINUS", "KP −", tr("小键盘减号"), tr("功能"), "NumpadSubtract");
  key(0x57, "KC_PPLS KC_KP_PLUS", "KP +", tr("小键盘加号"), tr("功能"), "NumpadAdd");
  key(0x58, "KC_PENT KC_KP_ENTER", "KP Enter", tr("小键盘回车"), tr("功能"), "NumpadEnter");
  key(0x59, "KC_P1 KC_KP_1", "KP 1", tr("小键盘 1"), tr("功能"), "Numpad1");
  key(0x5a, "KC_P2 KC_KP_2", "KP 2", tr("小键盘 2"), tr("功能"), "Numpad2");
  key(0x5b, "KC_P3 KC_KP_3", "KP 3", tr("小键盘 3"), tr("功能"), "Numpad3");
  key(0x5c, "KC_P4 KC_KP_4", "KP 4", tr("小键盘 4"), tr("功能"), "Numpad4");
  key(0x5d, "KC_P5 KC_KP_5", "KP 5", tr("小键盘 5"), tr("功能"), "Numpad5");
  key(0x5e, "KC_P6 KC_KP_6", "KP 6", tr("小键盘 6"), tr("功能"), "Numpad6");
  key(0x5f, "KC_P7 KC_KP_7", "KP 7", tr("小键盘 7"), tr("功能"), "Numpad7");
  key(0x60, "KC_P8 KC_KP_8", "KP 8", tr("小键盘 8"), tr("功能"), "Numpad8");
  key(0x61, "KC_P9 KC_KP_9", "KP 9", tr("小键盘 9"), tr("功能"), "Numpad9");
  key(0x62, "KC_P0 KC_KP_0", "KP 0", tr("小键盘 0"), tr("功能"), "Numpad0");
  key(0x63, "KC_PDOT KC_KP_DOT", "KP .", tr("小键盘小数点"), tr("功能"), "NumpadDecimal");
  key(0x64, "KC_NUBS KC_NONUS_BACKSLASH", "ISO \\", tr("非美式反斜杠"), tr("功能"), "IntlBackslash");
  key(0x65, "KC_APP KC_APPLICATION", "App", tr("应用程序菜单（Application）"), tr("功能"), "ContextMenu");
  key(0x66, "KC_POWER KC_KB_POWER", "KB Power", tr("键盘电源键，可能关机"), tr("系统"), "Power", true);
  key(0x67, "KC_PEQL KC_KP_EQUAL", "KP =", tr("小键盘等号"), tr("功能"), "NumpadEqual");
  key(0x74, "KC_EXECUTE KC_EXEC", "Execute", tr("执行"), tr("功能"));
  key(0x75, "KC_HELP", "Help", tr("帮助"), tr("功能"), "Help");
  key(0x76, "KC_MENU", "Menu", tr("菜单"), tr("功能"));
  key(0x77, "KC_SELECT KC_SLCT", "Select", tr("选择"), tr("功能"));
  key(0x78, "KC_STOP", "Stop", tr("停止"), tr("功能"), "Stop");
  key(0x79, "KC_AGAIN KC_AGIN", "Again", tr("重复上一步操作"), tr("功能"), "Again");
  key(0x7a, "KC_UNDO", "Undo", tr("撤销"), tr("功能"), "Undo");
  key(0x7b, "KC_CUT", "Cut", tr("剪切。直接映射为 Ctrl + X，v1.2 起 Mac 模式用 ⌘ + X。宏中保留独立键码"), tr("功能"), "Cut");
  key(0x7c, "KC_COPY", "Copy", tr("复制。直接映射为 Ctrl + C，v1.2 起 Mac 模式用 ⌘ + C。宏中保留独立键码"), tr("功能"), "Copy");
  key(0x7d, "KC_PASTE KC_PSTE", "Paste", tr("粘贴。直接映射为 Ctrl + V，v1.2 起 Mac 模式用 ⌘ + V。宏中保留独立键码"), tr("功能"), "Paste");
  key(0x7e, "KC_FIND", "Find", tr("查找。直接映射为 Ctrl + F，v1.2 起 Mac 模式用 ⌘ + F。宏中保留独立键码"), tr("功能"), "Find");
  item(0x7f, "KC_KB_MUTE", "KB Mute", tr("键盘页静音"), tr("媒体"));
  item(0x80, "KC_KB_VOLUME_UP", "KB Vol +", tr("键盘页音量增加"), tr("媒体"));
  item(0x81, "KC_KB_VOLUME_DOWN", "KB Vol −", tr("键盘页音量减小"), tr("媒体"));
  key(0x82, "KC_LCAP KC_LOCKING_CAPS_LOCK", "Locking Caps", tr("机械大写锁定"), tr("功能"));
  key(0x83, "KC_LNUM KC_LOCKING_NUM_LOCK", "Locking Num", tr("机械数字锁定"), tr("功能"));
  key(0x84, "KC_LSCR KC_LOCKING_SCROLL_LOCK", "Locking Scroll", tr("机械滚动锁定"), tr("功能"));
  key(0x85, "KC_PCMM KC_KP_COMMA", "KP ,", tr("小键盘逗号"), tr("功能"), "NumpadComma");
  key(0x86, "KC_KP_EQUAL_AS400", "AS/400 =", tr("AS/400 小键盘等号"), tr("功能"));
  key(0x87, "KC_RO KC_INTERNATIONAL_1 KC_INT1", "Ro", tr("日文 ろ 键（Intl1）"), tr("功能"), "IntlRo");
  key(0x88, "KC_KANA KC_INTERNATIONAL_2 KC_INT2", "Kana", tr("日文片假名 / 平假名切换"), tr("功能"), "KanaMode");
  key(0x89, "KC_JYEN KC_INTERNATIONAL_3 KC_INT3", "¥", tr("日元符号"), tr("功能"), "IntlYen");
  key(0x8a, "KC_HENK KC_INTERNATIONAL_4 KC_INT4", "Henkan", tr("日文转换（変換）"), tr("功能"), "Convert");
  key(0x8b, "KC_MHEN KC_INTERNATIONAL_5 KC_INT5", "Muhenkan", tr("日文无转换（無変換）"), tr("功能"), "NonConvert");
  key(0x8c, "KC_INT6 KC_INTERNATIONAL_6", "Intl6", tr("国际键 6"), tr("功能"));
  key(0x8d, "KC_INT7 KC_INTERNATIONAL_7", "Intl7", tr("国际键 7"), tr("功能"));
  key(0x8e, "KC_INT8 KC_INTERNATIONAL_8", "Intl8", tr("国际键 8"), tr("功能"));
  key(0x8f, "KC_INT9 KC_INTERNATIONAL_9", "Intl9", tr("国际键 9"), tr("功能"));
  key(0x90, "KC_HAEN KC_LANGUAGE_1 KC_LNG1 KC_LANG1", "Han/Yeong", tr("韩文 / 英文切换（Hangul）"), tr("功能"), "Lang1");
  key(0x91, "KC_HANJ KC_LANGUAGE_2 KC_LNG2 KC_LANG2", "Hanja", tr("韩文汉字转换"), tr("功能"), "Lang2");
  key(0x92, "KC_LANG3 KC_LANGUAGE_3 KC_LNG3", "Katakana", tr("日文片假名"), tr("功能"), "Lang3");
  key(0x93, "KC_LANG4 KC_LANGUAGE_4 KC_LNG4", "Hiragana", tr("日文平假名"), tr("功能"), "Lang4");
  key(0x94, "KC_LANG5 KC_LANGUAGE_5 KC_LNG5", "Zenkaku", tr("日文全角 / 半角切换"), tr("功能"), "Lang5");
  key(0x95, "KC_LANG6 KC_LANGUAGE_6 KC_LNG6", "Lang6", tr("语言键 6"), tr("功能"));
  key(0x96, "KC_LANG7 KC_LANGUAGE_7 KC_LNG7", "Lang7", tr("语言键 7"), tr("功能"));
  key(0x97, "KC_LANG8 KC_LANGUAGE_8 KC_LNG8", "Lang8", tr("语言键 8"), tr("功能"));
  key(0x98, "KC_LANG9 KC_LANGUAGE_9 KC_LNG9", "Lang9", tr("语言键 9"), tr("功能"));
  key(0x99, "KC_ERAS KC_ALTERNATE_ERASE", "Alt Erase", tr("备用擦除"), tr("功能"));
  key(0x9a, "KC_SYSREQ KC_SYSTEM_REQUEST KC_SYRQ", "SysRq", tr("系统请求"), tr("功能"));
  key(0x9b, "KC_CANCEL KC_CNCL", "Cancel", tr("取消"), tr("功能"));
  key(0x9c, "KC_CLR KC_CLEAR", "Clear", tr("清除"), tr("功能"), "NumpadClear");
  key(0x9d, "KC_PRIOR KC_PRIR", "Prior", tr("上一项"), tr("功能"));
  item(0x9e, "KC_RETURN KC_RETN", "Return", tr("Return 键，与常用 Enter 键的键码不同"), tr("功能"));
  item(0x9f, "KC_SEPARATOR KC_SEPR", "Separator", tr("分隔符"), tr("功能"));
  key(0xa0, "KC_OUT", "Out", tr("输出"), tr("功能"));
  key(0xa1, "KC_OPER", "Oper", tr("操作"), tr("功能"));
  key(0xa2, "KC_CLEAR_AGAIN KC_CLAG", "Clear Again", tr("再次清除"), tr("功能"));
  key(0xa3, "KC_CRSEL KC_CRSL", "CrSel", tr("光标选择（CrSel）"), tr("功能"));
  key(0xa4, "KC_EXSEL KC_EXSL", "ExSel", tr("扩展选择（ExSel）"), tr("功能"));

  key(0xa5, "KC_PWR KC_SYSTEM_POWER", "Power", tr("请求系统关机"), tr("系统"), "", true);
  key(0xa6, "KC_SLEP KC_SYSTEM_SLEEP", "Sleep", tr("请求系统睡眠"), tr("系统"), "Sleep", true);
  key(0xa7, "KC_WAKE KC_SYSTEM_WAKE", "Wake", tr("请求唤醒系统"), tr("系统"), "WakeUp");
  key(0xa8, "KC_MUTE KC_AUDIO_MUTE", "Mute", tr("切换静音"), tr("媒体"), "AudioVolumeMute");
  key(0xa9, "KC_VOLU KC_AUDIO_VOL_UP", "Vol +", tr("提高音量"), tr("媒体"), "AudioVolumeUp");
  key(0xaa, "KC_VOLD KC_AUDIO_VOL_DOWN", "Vol −", tr("降低音量"), tr("媒体"), "AudioVolumeDown");
  key(0xab, "KC_MNXT KC_MEDIA_NEXT_TRACK", "Next", tr("下一首"), tr("媒体"), "MediaTrackNext");
  key(0xac, "KC_MPRV KC_MEDIA_PREV_TRACK", "Prev", tr("上一首"), tr("媒体"), "MediaTrackPrevious");
  key(0xad, "KC_MSTP KC_MEDIA_STOP", "Media Stop", tr("停止播放"), tr("媒体"), "MediaStop");
  key(0xae, "KC_MPLY KC_MEDIA_PLAY_PAUSE", "Play/Pause", tr("播放 / 暂停"), tr("媒体"), "MediaPlayPause");
  key(0xaf, "KC_MSEL KC_MEDIA_SELECT", "Media", tr("打开媒体播放器"), tr("媒体"), "MediaSelect");
  key(0xb0, "KC_EJCT KC_MEDIA_EJECT", "Eject", tr("弹出介质"), tr("媒体"), "Eject");
  key(0xb1, "KC_MAIL", "Mail", tr("打开邮件"), tr("媒体"), "LaunchMail");
  key(0xb2, "KC_CALC KC_CALCULATOR", "Calc", tr("打开计算器"), tr("媒体"), "LaunchApp2");
  key(0xb3, "KC_MYCM KC_MY_COMPUTER", "My PC", tr("我的电脑"), tr("媒体"), "LaunchApp1");
  key(0xb4, "KC_WWW_SEARCH KC_WSCH", "Search", tr("浏览器搜索"), tr("媒体"), "BrowserSearch");
  key(0xb5, "KC_WWW_HOME KC_WHOM", "Web Home", tr("浏览器主页"), tr("媒体"), "BrowserHome");
  key(0xb6, "KC_WWW_BACK KC_WBAK", "Back", tr("浏览器后退"), tr("媒体"), "BrowserBack");
  key(0xb7, "KC_WWW_FORWARD KC_WFWD", "Forward", tr("浏览器前进"), tr("媒体"), "BrowserForward");
  key(0xb8, "KC_WWW_STOP KC_WSTP", "Web Stop", tr("浏览器停止加载"), tr("媒体"), "BrowserStop");
  key(0xb9, "KC_WWW_REFRESH KC_WREF", "Refresh", tr("浏览器刷新"), tr("媒体"), "BrowserRefresh");
  key(0xba, "KC_WWW_FAVORITES KC_WFAV", "Favorites", tr("浏览器收藏夹"), tr("媒体"), "BrowserFavorites");
  key(0xbb, "KC_MFFD KC_MEDIA_FAST_FORWARD", "Fast Fwd", tr("媒体快进"), tr("媒体"), "MediaFastForward");
  key(0xbc, "KC_MRWD KC_MEDIA_REWIND", "Rewind", tr("媒体快退"), tr("媒体"), "MediaRewind");
  key(0xbd, "KC_BRIU KC_BRIGHTNESS_UP", "Bright +", tr("提高屏幕亮度"), tr("媒体"), "BrightnessUp");
  key(0xbe, "KC_BRID KC_BRIGHTNESS_DOWN", "Bright −", tr("降低屏幕亮度"), tr("媒体"), "BrightnessDown");
  item(0xbf, "KC_CONTROL_PANEL KC_CPNL", "Control Panel", tr("控制面板"), tr("媒体"));
  item(0xc0, "KC_ASSISTANT KC_ASST", "Assistant", tr("系统助手"), tr("媒体"));
  key(0xc1, "KC_MCTL KC_MISSION_CONTROL", "MCTL (QMK)", tr("QMK 调度中心（Mission Control）"), "Apple");
  key(0xc2, "KC_LPAD KC_LAUNCHPAD", "Launchpad", tr("打开启动台"), "Apple");
  key(0xcd, "KC_MS_UP QK_MOUSE_CURSOR_UP MS_UP KC_MS_U", "Mouse ↑", tr("鼠标上移"), tr("鼠标"));
  key(0xce, "KC_MS_DOWN QK_MOUSE_CURSOR_DOWN MS_DOWN KC_MS_D", "Mouse ↓", tr("鼠标下移"), tr("鼠标"));
  key(0xcf, "KC_MS_LEFT QK_MOUSE_CURSOR_LEFT MS_LEFT KC_MS_L", "Mouse ←", tr("鼠标左移"), tr("鼠标"));
  key(0xd0, "KC_MS_RIGHT QK_MOUSE_CURSOR_RIGHT MS_RGHT KC_MS_R", "Mouse →", tr("鼠标右移"), tr("鼠标"));
  key(0xd1, "KC_MS_BTN1 QK_MOUSE_BUTTON_1 MS_BTN1 KC_BTN1", "Btn1", tr("鼠标左键"), tr("鼠标"));
  key(0xd2, "KC_MS_BTN2 QK_MOUSE_BUTTON_2 MS_BTN2 KC_BTN2", "Btn2", tr("鼠标右键"), tr("鼠标"));
  key(0xd3, "KC_MS_BTN3 QK_MOUSE_BUTTON_3 MS_BTN3 KC_BTN3", "Btn3", tr("鼠标中键"), tr("鼠标"));
  key(0xd4, "KC_MS_BTN4 QK_MOUSE_BUTTON_4 MS_BTN4 KC_BTN4", "Btn4", tr("鼠标按键 4"), tr("鼠标"));
  key(0xd5, "KC_MS_BTN5 QK_MOUSE_BUTTON_5 MS_BTN5 KC_BTN5", "Btn5", tr("鼠标按键 5"), tr("鼠标"));
  key(0xd6, "KC_MS_BTN6 QK_MOUSE_BUTTON_6 MS_BTN6 KC_BTN6", "Btn6", tr("鼠标按键 6"), tr("鼠标"));
  key(0xd7, "KC_MS_BTN7 QK_MOUSE_BUTTON_7 MS_BTN7 KC_BTN7", "Btn7", tr("鼠标按键 7"), tr("鼠标"));
  key(0xd8, "KC_MS_BTN8 QK_MOUSE_BUTTON_8 MS_BTN8 KC_BTN8", "Btn8", tr("鼠标按键 8"), tr("鼠标"));
  key(0xd9, "KC_MS_WH_UP QK_MOUSE_WHEEL_UP MS_WHLU KC_WH_U", "Wheel ↑", tr("滚轮向上"), tr("鼠标"));
  key(0xda, "KC_MS_WH_DOWN QK_MOUSE_WHEEL_DOWN MS_WHLD KC_WH_D", "Wheel ↓", tr("滚轮向下"), tr("鼠标"));
  key(0xdb, "KC_MS_WH_LEFT QK_MOUSE_WHEEL_LEFT MS_WHLL KC_WH_L", "Wheel ←", tr("滚轮向左"), tr("鼠标"));
  key(0xdc, "KC_MS_WH_RIGHT QK_MOUSE_WHEEL_RIGHT MS_WHLR KC_WH_R", "Wheel →", tr("滚轮向右"), tr("鼠标"));
  key(0xdd, "KC_MS_ACCEL0 QK_MOUSE_ACCELERATION_0 MS_ACL0 KC_ACL0", "Accel 0", tr("鼠标速度档 0"), tr("鼠标"));
  key(0xde, "KC_MS_ACCEL1 QK_MOUSE_ACCELERATION_1 MS_ACL1 KC_ACL1", "Accel 1", tr("鼠标速度档 1"), tr("鼠标"));
  key(0xdf, "KC_MS_ACCEL2 QK_MOUSE_ACCELERATION_2 MS_ACL2 KC_ACL2", "Accel 2", tr("鼠标速度档 2"), tr("鼠标"));

  key(0x7820, "RGB_TOG QK_UNDERGLOW_TOGGLE UG_TOGG", "RGB Tog", tr("v1.2 起切换全部 RGB 灯光，音乐律动独立。旧版仅切换内部标志"), tr("灯效"));
  key(0x7821, "RGB_MOD QK_UNDERGLOW_MODE_NEXT UG_NEXT", "Mode +", tr("下一个主灯效果，录制时取消录制"), tr("灯效"));
  key(0x7822, "RGB_RMOD QK_UNDERGLOW_MODE_PREVIOUS UG_PREV", "Mode −", tr("上一个主灯效果"), tr("灯效"));
  key(0x7823, "RGB_HUI QK_UNDERGLOW_HUE_UP UG_HUEU", "Hue +", tr("切换主灯颜色"), tr("灯效"));
  key(0x7824, "RGB_HUD QK_UNDERGLOW_HUE_DOWN UG_HUED", "Hue −", tr("降低色相"), tr("灯效"));
  key(0x7825, "RGB_SAI QK_UNDERGLOW_SATURATION_UP UG_SATU", "Sat +", tr("增加饱和度"), tr("灯效"));
  key(0x7826, "RGB_SAD QK_UNDERGLOW_SATURATION_DOWN UG_SATD", "Sat −", tr("降低饱和度"), tr("灯效"));
  key(0x7827, "RGB_VAI QK_UNDERGLOW_VALUE_UP UG_VALU", "RGB +", tr("增加主灯亮度"), tr("灯效"));
  key(0x7828, "RGB_VAD QK_UNDERGLOW_VALUE_DOWN UG_VALD", "RGB −", tr("降低主灯亮度"), tr("灯效"));
  key(0x7829, "RGB_SPI QK_UNDERGLOW_SPEED_UP UG_SPDU", "Speed +", tr("加快灯效"), tr("灯效"));
  key(0x782a, "RGB_SPD QK_UNDERGLOW_SPEED_DOWN UG_SPDD", "Speed −", tr("减慢灯效"), tr("灯效"));
  key(0x782b, "RGB_M_P RGB_MODE_PLAIN", "Solid", tr("单色常亮"), tr("灯效"));
  key(0x782c, "RGB_M_B RGB_MODE_BREATHE", "Breathe", tr("呼吸灯"), tr("灯效"));
  key(0x782d, "RGB_M_R RGB_MODE_RAINBOW", "Rainbow", tr("横向彩虹"), tr("灯效"));
  key(0x782e, "RGB_M_SW RGB_MODE_SWIRL", "Swirl", tr("彩虹风车"), tr("灯效"));
  item(0x7000, "CL_SWAP QK_MAGIC_SWAP_CONTROL_CAPS_LOCK", "CL_SWAP", tr("交换 Ctrl 和大写锁定"), tr("系统"));
  item(0x7001, "CL_NORM QK_MAGIC_UNSWAP_CONTROL_CAPS_LOCK", "CL_NORM", tr("恢复 Ctrl 和大写锁定"), tr("系统"));
  item(0x7002, "CL_TOGG QK_MAGIC_TOGGLE_CONTROL_CAPS_LOCK", "CL_TOGG", tr("切换 Ctrl 和大写锁定互换"), tr("系统"));
  item(0x7003, "CL_CAPS QK_MAGIC_CAPS_LOCK_AS_CONTROL_OFF", "CL_CAPS", tr("恢复大写锁定键"), tr("系统"));
  item(0x7004, "CL_CTRL QK_MAGIC_CAPS_LOCK_AS_CONTROL_ON", "CL_CTRL", tr("大写锁定键用作 Ctrl"), tr("系统"));
  item(0x7005, "AG_LSWP MAGIC_SWAP_LALT_LGUI QK_MAGIC_SWAP_LALT_LGUI", "AG_LSWP", tr("交换左 Alt 和左 Win"), tr("系统"));
  via.set(0x7005, "MAGIC_SWAP_LALT_LGUI");
  item(0x7006, "AG_LNRM MAGIC_UNSWAP_LALT_LGUI QK_MAGIC_UNSWAP_LALT_LGUI", "AG_LNRM", tr("恢复左 Alt 和左 Win"), tr("系统"));
  via.set(0x7006, "MAGIC_UNSWAP_LALT_LGUI");
  item(0x7007, "AG_RSWP MAGIC_SWAP_RALT_RGUI QK_MAGIC_SWAP_RALT_RGUI", "AG_RSWP", tr("交换右 Alt 和右 Win"), tr("系统"));
  via.set(0x7007, "MAGIC_SWAP_RALT_RGUI");
  item(0x7008, "AG_RNRM MAGIC_UNSWAP_RALT_RGUI QK_MAGIC_UNSWAP_RALT_RGUI", "AG_RNRM", tr("恢复右 Alt 和右 Win"), tr("系统"));
  via.set(0x7008, "MAGIC_UNSWAP_RALT_RGUI");
  item(0x7009, "GU_ON MAGIC_GUI_ON QK_MAGIC_GUI_ON", "GUI On", tr("启用 Win / GUI 键"), tr("系统"));
  via.set(0x7009, "MAGIC_GUI_ON");
  item(0x700a, "GU_OFF MAGIC_GUI_OFF QK_MAGIC_GUI_OFF", "GUI Off", tr("禁用 Win / GUI 键"), tr("系统"));
  via.set(0x700a, "MAGIC_GUI_OFF");
  item(0x700b, "GU_TOGG MAGIC_TOGGLE_GUI QK_MAGIC_TOGGLE_GUI", "Win Lock", tr("切换 Win / GUI 键锁定"), tr("系统"));
  via.set(0x700b, "MAGIC_TOGGLE_GUI");
  item(0x700c, "GE_SWAP QK_MAGIC_SWAP_GRAVE_ESC", "GE_SWAP", tr("交换反引号和 Esc"), tr("系统"));
  item(0x700d, "GE_NORM QK_MAGIC_UNSWAP_GRAVE_ESC", "GE_NORM", tr("恢复反引号和 Esc"), tr("系统"));
  item(0x700e, "BS_SWAP QK_MAGIC_SWAP_BACKSLASH_BACKSPACE", "BS_SWAP", tr("交换反斜杠和退格"), tr("系统"));
  item(0x700f, "BS_NORM QK_MAGIC_UNSWAP_BACKSLASH_BACKSPACE", "BS_NORM", tr("恢复反斜杠和退格"), tr("系统"));
  item(0x7010, "BS_TOGG QK_MAGIC_TOGGLE_BACKSLASH_BACKSPACE", "BS_TOGG", tr("切换反斜杠和退格互换"), tr("系统"));
  // Decode existing VIA layouts without offering the retired actions.
  const retiredNKRO = code => code >= 0x7011 && code <= 0x7013;
  register(0x7011, "NK_ON QK_MAGIC_NKRO_ON MAGIC_NKRO_ON");
  register(0x7012, "NK_OFF QK_MAGIC_NKRO_OFF MAGIC_NKRO_OFF");
  register(0x7013, "NK_TOGG MAGIC_TOGGLE_NKRO QK_MAGIC_TOGGLE_NKRO");
  via.set(0x7013, "MAGIC_TOGGLE_NKRO");
  item(0x7014, "AG_SWAP MAGIC_SWAP_ALT_GUI QK_MAGIC_SWAP_ALT_GUI", "AG_SWAP", tr("交换 Alt 和 Win"), tr("系统"));
  via.set(0x7014, "MAGIC_SWAP_ALT_GUI");
  item(0x7015, "AG_NORM MAGIC_UNSWAP_ALT_GUI QK_MAGIC_UNSWAP_ALT_GUI", "AG_NORM", tr("恢复 Alt 和 Win"), tr("系统"));
  via.set(0x7015, "MAGIC_UNSWAP_ALT_GUI");
  item(0x7016, "AG_TOGG MAGIC_TOGGLE_ALT_GUI QK_MAGIC_TOGGLE_ALT_GUI", "AG_TOGG", tr("切换 Alt 和 Win 互换"), tr("系统"));
  via.set(0x7016, "MAGIC_TOGGLE_ALT_GUI");
  item(0x7017, "CG_LSWP MAGIC_SWAP_LCTL_LGUI QK_MAGIC_SWAP_LCTL_LGUI", "CG_LSWP", tr("交换左 Ctrl 和左 Win"), tr("系统"));
  via.set(0x7017, "MAGIC_SWAP_LCTL_LGUI");
  item(0x7018, "CG_LNRM MAGIC_UNSWAP_LCTL_LGUI QK_MAGIC_UNSWAP_LCTL_LGUI", "CG_LNRM", tr("恢复左 Ctrl 和左 Win"), tr("系统"));
  via.set(0x7018, "MAGIC_UNSWAP_LCTL_LGUI");
  item(0x7019, "CG_RSWP MAGIC_SWAP_RCTL_RGUI QK_MAGIC_SWAP_RCTL_RGUI", "CG_RSWP", tr("交换右 Ctrl 和右 Win"), tr("系统"));
  via.set(0x7019, "MAGIC_SWAP_RCTL_RGUI");
  item(0x701a, "CG_RNRM MAGIC_UNSWAP_RCTL_RGUI QK_MAGIC_UNSWAP_RCTL_RGUI", "CG_RNRM", tr("恢复右 Ctrl 和右 Win"), tr("系统"));
  via.set(0x701a, "MAGIC_UNSWAP_RCTL_RGUI");
  item(0x701b, "CG_SWAP MAGIC_SWAP_CTL_GUI QK_MAGIC_SWAP_CTL_GUI", "CG_SWAP", tr("交换 Ctrl 和 Win"), tr("系统"));
  via.set(0x701b, "MAGIC_SWAP_CTL_GUI");
  item(0x701c, "CG_NORM MAGIC_UNSWAP_CTL_GUI QK_MAGIC_UNSWAP_CTL_GUI", "CG_NORM", tr("恢复 Ctrl 和 Win"), tr("系统"));
  via.set(0x701c, "MAGIC_UNSWAP_CTL_GUI");
  item(0x701d, "CG_TOGG MAGIC_TOGGLE_CTL_GUI QK_MAGIC_TOGGLE_CTL_GUI", "CG_TOGG", tr("切换 Ctrl 和 Win 互换"), tr("系统"));
  via.set(0x701d, "MAGIC_TOGGLE_CTL_GUI");
  item(0x7020, "EC_SWAP QK_MAGIC_SWAP_ESCAPE_CAPS_LOCK", "EC_SWAP", tr("交换 Esc 和大写锁定"), tr("系统"));
  item(0x7021, "EC_NORM QK_MAGIC_UNSWAP_ESCAPE_CAPS_LOCK", "EC_NORM", tr("恢复 Esc 和大写锁定"), tr("系统"));
  item(0x7022, "EC_TOGG QK_MAGIC_TOGGLE_ESCAPE_CAPS_LOCK", "EC_TOGG", tr("切换 Esc 和大写锁定互换"), tr("系统"));
  item(0x7c00, "QK_BOOT RESET QK_BOOTLOADER BOOTLOADER", "DFU", tr("按下立即进入 DFU 刷机模式，键盘会断开"), tr("系统"), true);
  via.set(0x7c00, "RESET");
  item(0x7c01, "QK_RBT QK_REBOOT", "Reboot", tr("按下立即重启键盘"), tr("系统"), true);
  item(0x7c02, "DB_TOGG DEBUG QK_DEBUG_TOGGLE", "Debug", tr("切换 QMK 调试开关，固件未启用控制台"), tr("系统"));
  via.set(0x7c02, "DEBUG");
  item(0x7c03, "EE_CLR QK_CLEAR_EEPROM EEP_RST EEPROM_RESET", "EE Clear", tr("按住超过 5 秒重置设置，请先备份键位和宏"), tr("系统"), true);
  via.set(0x7c03, "QK_CLEAR_EEPROM");
  item(0x7c16, "QK_GESC KC_GESC QK_GRAVE_ESCAPE", "Esc/`", tr("默认 Esc，配合 Shift 输出反引号键"), tr("功能"));
  via.set(0x7c16, "KC_GESC");
  key(0x7c18, "KC_LCPO QK_SPACE_CADET_LEFT_CTRL_PARENTHESIS_OPEN SC_LCPO", "Ctrl(", tr("点按左括号，按住左 Ctrl"), tr("组合"));
  key(0x7c19, "KC_RCPC QK_SPACE_CADET_RIGHT_CTRL_PARENTHESIS_CLOSE SC_RCPC", "Ctrl)", tr("点按右括号，按住右 Ctrl"), tr("组合"));
  key(0x7c1a, "KC_LSPO QK_SPACE_CADET_LEFT_SHIFT_PARENTHESIS_OPEN SC_LSPO", "⇧(", tr("点按左括号，按住左 Shift"), tr("组合"));
  key(0x7c1b, "KC_RSPC QK_SPACE_CADET_RIGHT_SHIFT_PARENTHESIS_CLOSE SC_RSPC", "⇧)", tr("点按右括号，按住右 Shift"), tr("组合"));
  key(0x7c1c, "KC_LAPO QK_SPACE_CADET_LEFT_ALT_PARENTHESIS_OPEN SC_LAPO", "Alt(", tr("点按左括号，按住左 Alt"), tr("组合"));
  key(0x7c1d, "KC_RAPC QK_SPACE_CADET_RIGHT_ALT_PARENTHESIS_CLOSE SC_RAPC", "Alt)", tr("点按右括号，按住右 Alt"), tr("组合"));
  key(0x7c1e, "KC_SFTENT QK_SPACE_CADET_RIGHT_SHIFT_ENTER SC_SENT", "⇧↵", tr("点按回车，按住右 Shift"), tr("组合"));
  item(0x7c5a, "OS_ON QK_ONE_SHOT_ON", "OS On", tr("启用单次修饰键"), tr("系统"));
  item(0x7c5b, "OS_OFF QK_ONE_SHOT_OFF", "OS Off", tr("禁用单次修饰键"), tr("系统"));
  item(0x7c5c, "OS_TOGG QK_ONE_SHOT_TOGGLE", "OS Toggle", tr("切换单次修饰键"), tr("系统"));
  key(0x7c77, "FN_MO13 QK_TRI_LAYER_LOWER TL_LOWR", "Fn1+", tr("按住启用层 1，与 Fn2+ 同按启用层 3"), tr("层"));
  key(0x7c78, "FN_MO23 QK_TRI_LAYER_UPPER TL_UPPR", "Fn2+", tr("按住启用层 2，与 Fn1+ 同按启用层 3"), tr("层"));

  // Keys found in VIA files for optional QMK features not built here.
  // Keep their layout spelling for import/export without offering them.
  function optional(start, list) {
    list.split(" ").forEach((name, i) => via.set(start + i, register(start + i, name)));
  }
  optional(0x701e, "MAGIC_EE_HANDS_LEFT MAGIC_EE_HANDS_RIGHT");
  optional(0x7100, "MI_ON MI_OFF MI_TOG");
  optional(0x7110, "MI_C MI_Cs MI_D MI_Ds MI_E MI_F MI_Fs MI_G MI_Gs MI_A MI_As MI_B");
  optional(0x7120, "MI_C_1 MI_Cs_1 MI_D_1 MI_Ds_1 MI_E_1 MI_F_1 MI_Fs_1 MI_G_1 MI_Gs_1 MI_A_1 MI_As_1 MI_B_1");
  optional(0x7130, "MI_C_2 MI_Cs_2 MI_D_2 MI_Ds_2 MI_E_2 MI_F_2 MI_Fs_2 MI_G_2 MI_Gs_2 MI_A_2 MI_As_2 MI_B_2");
  optional(0x7140, "MI_C_3 MI_Cs_3 MI_D_3 MI_Ds_3 MI_E_3 MI_F_3 MI_Fs_3 MI_G_3 MI_Gs_3 MI_A_3 MI_As_3 MI_B_3");
  optional(0x7150, "MI_C_4 MI_Cs_4 MI_D_4 MI_Ds_4 MI_E_4 MI_F_4 MI_Fs_4 MI_G_4 MI_Gs_4 MI_A_4 MI_As_4 MI_B_4");
  optional(0x7160, "MI_C_5 MI_Cs_5 MI_D_5 MI_Ds_5 MI_E_5 MI_F_5 MI_Fs_5 MI_G_5 MI_Gs_5 MI_A_5 MI_As_5 MI_B_5");
  optional(0x7170, "MI_OCT_N2 MI_OCT_N1 MI_OCT_0 MI_OCT_1 MI_OCT_2 MI_OCT_3 MI_OCT_4 MI_OCT_5 MI_OCT_6 MI_OCT_7 MI_OCTD MI_OCTU");
  optional(0x7180, "MI_TRNS_N6 MI_TRNS_N5 MI_TRNS_N4 MI_TRNS_N3 MI_TRNS_N2 MI_TRNS_N1 MI_TRNS_0 MI_TRNS_1 MI_TRNS_2 MI_TRNS_3 MI_TRNS_4 MI_TRNS_5 MI_TRNS_6 MI_TRNSD MI_TRNSU");
  optional(0x7190, "MI_VEL_0 MI_VEL_1 MI_VEL_2 MI_VEL_3 MI_VEL_4 MI_VEL_5 MI_VEL_6 MI_VEL_7 MI_VEL_8 MI_VEL_9 MI_VEL_10 MI_VELD MI_VELU");
  optional(0x71a0, "MI_CH1 MI_CH2 MI_CH3 MI_CH4 MI_CH5 MI_CH6 MI_CH7 MI_CH8 MI_CH9 MI_CH10 MI_CH11 MI_CH12 MI_CH13 MI_CH14 MI_CH15 MI_CH16");
  optional(0x71b0, "MI_CHD MI_CHU");
  optional(0x71c0, "MI_ALLOFF MI_SUST MI_PORT MI_SOST MI_SOFT MI_LEG MI_MOD MI_MODSD MI_MODSU MI_BENDD MI_BENDU");
  optional(0x7480, "AU_ON AU_OFF AU_TOG");
  optional(0x748a, "CLICKY_TOGGLE CLICKY_ENABLE CLICKY_DISABLE CLICKY_UP CLICKY_DOWN CLICKY_RESET MU_ON MU_OFF MU_TOG MU_MOD");
  optional(0x7800, "BL_ON BL_OFF BL_TOGG BL_DEC BL_INC BL_STEP BL_BRTG");
  optional(0x782f, "RGB_M_SN RGB_M_K RGB_M_X RGB_M_G RGB_MODE_RGBTEST");
  optional(0x7840, "RM_ON RM_OFF RM_TOGG RM_NEXT RM_PREV RM_HUEU RM_HUED RM_SATU RM_SATD RM_VALU RM_VALD RM_SPDU RM_SPDD");
  optional(0x7c10, "KC_ASDN KC_ASUP KC_ASRP KC_ASON KC_ASOFF KC_ASTG");
  optional(0x7c17, "VLK_TOG");
  optional(0x7c20, "OUT_AUTO OUT_USB");
  optional(0x7c40, "HPT_ON HPT_OFF HPT_TOG HPT_RST HPT_FBK HPT_BUZ HPT_MODI HPT_MODD HPT_CONT HPT_CONI HPT_COND HPT_DWLI HPT_DWLD");
  optional(0x7c50, "CMB_ON CMB_OFF CMB_TOG DYN_REC_START1 DYN_REC_START2 DYN_REC_STOP DYN_MACRO_PLAY1 DYN_MACRO_PLAY2");

  // Both board definitions use this exact enum order, starting at QK_KB_0.
  function board(i, keys, label, title, group = tr("键盘"), danger = false) {
    const reserved = [9,14,15,29].includes(i);
    item(0x7e00 + i, keys + (reserved ? " NC"+i : ""), label, title, group, danger);
  }
  board(0, "KC_BT1 BT1", "BT1", tr("切到蓝牙 1，按住 3 秒配对"));
  board(1, "KC_BT2 BT2", "BT2", tr("切到蓝牙 2，按住 3 秒配对"));
  board(2, "KC_BT3 BT3", "BT3", tr("切到蓝牙 3，按住 3 秒配对"));
  board(3, "KC_2G4 2.4G", "2.4G", tr("切到 2.4 GHz 接收器，按住 3 秒配对"));
  board(4, "KC_USB USB", "USB", tr("手动选择有线连接"));
  board(5, "HS_BATQ IM_BATQ BATQ", tr("电量"), tr("按住查询电池电量"));
  board(6, "KC_FTOG L_TOG", "Fn Lock", tr("Windows 锁定后数字行输出 F1–F12，v1.2 起只影响默认数字行和对应 Fn 键位。Mac 和 Windows 分别记忆"));
  board(7, "LED_TOG", "LED", tr("切换左 Ctrl 充电指示灯"), tr("灯效"));
  board(8, "BAR_FX", tr("灯带+"), tr("切到独立灯带，再按切换效果"), tr("灯效"));
  board(9, "KC_TEST KC_TESTW", tr("测灯"), tr("厂测灯色，空格换色，按其他键退出"), tr("系统"), true);
  board(10, "SYS_CUT", "Win/Mac", tr("按住 3 秒切换 Windows / Mac 系统模式"));
  board(11, "RL_MOD", tr("灯带"), tr("切换灯带模式，律动中按下会关闭律动"), tr("灯效"));
  board(12, "MUS_CUT", tr("律动"), tr("开启音乐律动或切换律动效果"), tr("灯效"));
  board(13, "MUS_STA", tr("校准"), tr("启动拾音板校准"), tr("灯效"));
  board(14, "HS_FREQ FREQU_T", "Hz Test", tr("按住超过 10 秒切换频率测试，期间其他按键可能失效"), tr("系统"), true);
  board(15, "BT_TEST", "BT Test", tr("蓝牙免密配对测试，仅供厂测"), tr("系统"), true);
  board(16, "RL_VAI", "Bar +", tr("增加灯带亮度"), tr("灯效"));
  board(17, "RL_VAD", "Bar −", tr("降低灯带亮度"), tr("灯效"));
  board(18, "RP_END", tr("录色操作"), tr("在录色图案中开始录制，再按保存"), tr("灯效"));
  board(19, "RP_P0", tr("图案1"), tr("切换到录色图案 1"), tr("灯效"));
  board(20, "RP_P1", tr("图案2"), tr("切换到录色图案 2"), tr("灯效"));
  board(21, "RP_P2", tr("图案3"), tr("切换到录色图案 3"), tr("灯效"));
  board(22, "MAC_SPOT AP_SPOT SPOT SPOTLIGHT", "Spotlight", tr("Spotlight 聚焦搜索"), "Apple");
  board(23, "MAC_GLOBE AP_GLOB GLOBE", "Globe", tr("地球仪，切换键盘布局"), "Apple");
  board(24, "MAC_DICT AP_DICT DICT DICTATION", "Dictation", tr("开始或停止听写"), "Apple");
  board(25, "MAC_FOCUS AP_FOCU DND", "Focus (USB)", tr("勿扰 / 专注模式，仅 USB 有线有效"), "Apple");
  board(26, "HS_RWCK", "Alt+Tab", tr("切换窗口 Alt + Tab"), tr("组合"));
  board(27, "HS_YYIN", "⌘H", tr("隐藏应用 Command + H"), "Apple");
  board(28, "HS_DESK", "⌘D", tr("发送 Command + D"), "Apple");
  board(29, "EX_RATE", tr("厂测"), tr("回报率厂测，有线模式下按住会自动移动鼠标指针"), tr("系统"), true);
  board(30, "MAC_SIRI AP_SIRI SIRI", "Siri", tr("唤起 Siri 语音命令"), "Apple");
  board(31, "MAC_MCTL AP_MCTL MCTL", "Mission Control", tr("调度中心（Mission Control）"), "Apple");

  for (let i = 0; i < 32; i++) {
    const id = String(i).padStart(2, "0");
    item(0x7700 + i, "MACRO(" + i + ") MACRO" + id + " QK_MACRO_" + i + " MC_" + i, "M" + i, tr("播放 VIA 宏 ") + i, tr("宏"));
    register(0x7e00 + i, "USER" + id + " QK_KB_" + i);
    register(0x7e40 + i, "QK_USER_" + i);
  }

  // Shifted US-layout keycodes and old VIA aliases.
  function symbol(base, keys, label) {
    item(0x200 | base, keys, label, tr("美式键盘符号 ") + label + " (Shift + " + entries.get(base).label + ")", tr("组合"));
  }
  symbol(0x35, "KC_TILD KC_TILDE", "~");
  symbol(0x1e, "KC_EXLM KC_EXCLAIM", "!");
  symbol(0x1f, "KC_AT", "@");
  symbol(0x20, "KC_HASH", "#");
  symbol(0x21, "KC_DLR KC_DOLLAR", "$");
  symbol(0x22, "KC_PERC KC_PERCENT", "%");
  symbol(0x23, "KC_CIRC KC_CIRCUMFLEX", "^");
  symbol(0x24, "KC_AMPR KC_AMPERSAND", "&");
  symbol(0x25, "KC_ASTR KC_ASTERISK", "*");
  symbol(0x26, "KC_LPRN KC_LEFT_PAREN", "(");
  symbol(0x27, "KC_RPRN KC_RIGHT_PAREN", ")");
  symbol(0x2d, "KC_UNDS KC_UNDERSCORE", "_");
  symbol(0x2e, "KC_PLUS", "+");
  symbol(0x2f, "KC_LCBR KC_LEFT_CURLY_BRACE", "{");
  symbol(0x30, "KC_RCBR KC_RIGHT_CURLY_BRACE", "}");
  symbol(0x31, "KC_PIPE", "|");
  symbol(0x33, "KC_COLN KC_COLON", ":");
  symbol(0x34, "KC_DQUO KC_DOUBLE_QUOTE KC_DQT", '"');
  symbol(0x36, "KC_LABK KC_LEFT_ANGLE_BRACKET KC_LT", "<");
  symbol(0x37, "KC_RABK KC_RIGHT_ANGLE_BRACKET KC_GT", ">");
  symbol(0x38, "KC_QUES KC_QUESTION", "?");
  item(0x700, "KC_MEH", "Meh", tr("同时按下 Ctrl、Shift、Alt"), tr("组合"));
  item(0xf00, "KC_HYPR", "Hyper", tr("同时按下 Ctrl、Shift、Alt、Win"), tr("组合"));

  const layers = new Map([
    ["MO", 0x5220], ["TG", 0x5260], ["TO", 0x5200], ["DF", 0x5240],
    ["OSL", 0x5280], ["TT", 0x52c0]
  ]);
  const layerNames = new Map([...layers].map(([name, code]) => [code, name]));
  const mods = new Map(Object.entries({
    LCTL:1, LSFT:2, LALT:4, LGUI:8, RCTL:17, RSFT:18, RALT:20, RGUI:24,
    C:1, S:2, A:4, G:8, LOPT:4, LCMD:8, LWIN:8, ALGR:20, ROPT:20, RCMD:24, RWIN:24,
    SCMD:10, SWIN:10, SGUI:10, LSG:10, LAG:12, RSG:26, RAG:28, LCA:5, LSA:6,
    SAGR:22, RSA:22, RCS:19, LCAG:13, MEH:7, HYPR:15
  }));
  const taps = new Map([...mods].map(([name, mask]) => [name + "_T", mask]));
  for (const [name, mask] of Object.entries({
    CTL_T:1, SFT_T:2, ALT_T:4, OPT_T:4, GUI_T:8, CMD_T:8, WIN_T:8, C_S_T:3, RCAG_T:29, ALL_T:15
  })) taps.set(name, mask);

  function checked(n, max = 65535) {
    if (!Number.isInteger(n) || n < 0 || n > max) throw new Error(tr("键码或参数必须是 0 到 ") + max + tr(" 的整数。"));
    return n;
  }
  function index(s, max) {
    if (!/^\d+$/.test(s)) throw new Error(tr("请输入有效的层号或编号。"));
    return checked(Number(s), max);
  }
  function mask(s) {
    let value = 0;
    for (const mod of s.split("|")) {
      const bits = /^MOD_([LR](CTL|SFT|ALT|GUI)|HYPR|MEH)$/.test(mod) && mods.get(mod.slice(4));
      if (!bits) throw new Error(tr("修饰键格式应为 MOD_LCTL 或 MOD_LCTL | MOD_LSFT 等。"));
      value |= bits;
    }
    return value;
  }

  function parse(text) {
    if (typeof text === "number") return checked(text);
    if (typeof text !== "string" || !text.trim() || text.length > 256) throw new Error(tr("请填写有效的键码。"));
    const source = text.trim().toUpperCase().replace(/\s*([(),|])\s*/g, "$1");
    return expression(source);
  }
  function expression(s) {
    if (names.has(s)) return names.get(s);
    if (/^(?:0X[\dA-F]+|\d+)$/.test(s)) return checked(Number(s));
    const call = /^(\w+)\((.*)\)$/.exec(s);
    if (!call) throw new Error(tr("无法识别键码，请检查名称或使用 0x0000 至 0xFFFF。"));
    const [, fn, arg] = call;
    if (layers.has(fn)) return layers.get(fn) | index(arg, 31);
    if (fn === "MACRO") return 0x7700 | index(arg, 127);
    if (fn === "CUSTOM") return 0x7e00 | index(arg, 255);
    if (fn === "OSM") return 0x52a0 | mask(arg);
    if (mods.has(fn)) return (mods.get(fn) << 8) | checked(expression(arg), 0x1fff);
    if (taps.has(fn)) return 0x2000 | (taps.get(fn) << 8) | checked(expression(arg), 255);
    const [a, b, extra] = arg.split(",");
    if (a && b && extra === undefined) {
      if (fn === "LM") return 0x5000 | (index(a, 15) << 5) | mask(b);
      if (fn === "LT") return 0x4000 | (index(a, 15) << 8) | checked(expression(b), 255);
      if (fn === "MT") return 0x2000 | (mask(a) << 8) | checked(expression(b), 255);
    }
    throw new Error(tr("不支持的按键表达式，请检查函数名、括号和参数。"));
  }

  // The fifth bit selects the right-hand set for all four modifiers.
  function modNames(bits) {
    const side = bits & 16 ? "R" : "L";
    return ["CTL", "SFT", "ALT", "GUI"].flatMap((part, i) => bits & (1 << i) ? [side + part] : []);
  }
  function format(code) {
    checked(code);
    if (via.has(code)) return via.get(code);
    if (code >= 0x7700 && code <= 0x777f) return "MACRO(" + (code & 127) + ")";
    if (code >= 0x7e00 && code <= 0x7eff) return "CUSTOM(" + (code & 255) + ")";
    const layer = layerNames.get(code & 0xffe0);
    if (layer) return layer + "(" + (code & 31) + ")";
    const base = via.get(code & 255);
    if (code >= 0x4000 && code <= 0x4fff && base) return "LT(" + ((code >> 8) & 15) + "," + base + ")";
    const parts = modNames(code < 0x4000 ? code >> 8 : code);
    if (parts.length) {
      if (code < 0x2000 && base) return parts.reduceRight((s, name) => name + "(" + s + ")", base);
      const mask = parts.map(name => "MOD_" + name).join(" | ");
      if (code < 0x4000 && base) return "MT(" + mask + "," + base + ")";
      if (code >= 0x5000 && code <= 0x51ff) return "LM(" + ((code >> 5) & 15) + "," + mask + ")";
      if (code >= 0x52a0 && code <= 0x52bf) return "OSM(" + mask + ")";
    }
    return hex(code);
  }

  function info(code) {
    if (entries.has(code)) return entries.get(code);
    const name = format(code);
    const describe = (label, title, group, danger = false) => ({code, name, label, title, group, danger});
    const layer = layerNames.get(code & 0xffe0);
    const base = entries.get(code & 255);
    const parts = modNames(code < 0x4000 ? code >> 8 : code);
    const mod = parts.map(k => entries.get(names.get("KC_" + k)).label).join("+");
    const onLayer = (n, label, title, danger=false) => n < 5
      ? describe(label, title, tr("层"),danger)
      : describe(label, tr("此固件只有层 0–4，目标层 ") + n + tr(" 不可用"), tr("层"), true);
    if (layer) {
      const n = code & 31;
      const action = {
        MO:tr("按住启用层 "), TG:tr("切换层 "), TO:tr("切换到层 "), DF:tr("将默认层临时设为 "),
        OSL:tr("下一键使用层 "), TT:tr("按住或连续点按切换层 ")
      };
      let title = action[layer] + n;
      if (layer === "TO" && (n === 0 || n === 2)) title = tr("切换并保存 ") + (n ? "Mac" : "Win") + tr(" 默认层 ") + n;
      return onLayer(n, layer === "MO" ? "Fn" + n : layer + n, title);
    }
    if (code >= 0x4000 && code <= 0x4fff && base) {
      const n = (code >> 8) & 15;
      return onLayer(n, base.label + "/" + n, tr("点按") + base.title + tr("，按住启用层 ") + n,base.danger);
    }
    if (mod && code >= 0x5000 && code <= 0x51ff) {
      const n = (code >> 5) & 15;
      return onLayer(n, "L" + n + "+" + mod, tr("按住启用层 ") + n + tr(" 和 ") + mod);
    }
    if (mod && code >= 0x52a0 && code <= 0x52bf) {
      const short = code===0x52a7 ? "Meh" : code===0x52af ? "Hyper" : mod;
      return describe("OSM " + short, tr("下一键使用 ") + mod, tr("组合"));
    }
    if (mod && base && code < 0x4000) {
      if (code >= 0x2000) return describe(base.label + "/" + mod, tr("点按") + base.title + tr("，按住 ") + mod, tr("组合"), base.danger);
      return describe(mod + "+" + base.label, tr("同时按下两键 ") + mod + tr(" 和 ") + base.label, tr("组合"), base.danger);
    }
    if (via.has(code)) return describe(name, tr("VIA 可保存此键码，定制固件未启用对应功能"), tr("系统"));
    if (name.startsWith("MACRO(")) return describe(name, tr("此固件只有宏 0–31"), tr("宏"), true);
    if (name.startsWith("CUSTOM(")) return describe(name, tr("此固件只有自定义键 0–31"), tr("键盘"), true);
    return describe(name, tr("未知键码，保留原数值"), tr("系统"));
  }

  function preset(code) {
    const entry = info(code);
    items.push(entry);
    entries.set(code, entry);
  }
  for (const start of layers.values()) {
    for (let i = 0; i < 5; i++) preset(start + i);
  }
  for (let i = 1; i < 5; i++) {
    const code = 0x402c | (i << 8);
    register(code, "SPC_FN" + i);
    preset(code);
  }
  for (const bits of [1, 2, 4, 8, 17, 18, 20, 24, 7, 15]) preset(0x52a0 | bits);
  for (const combo of ["LCTL_T(KC_ESC)", "LSFT_T(KC_ENT)", "LCTL(KC_C)", "LCTL(KC_V)", "LCTL(KC_X)",
    "LCTL(KC_Z)", "LCTL(KC_Y)", "LCTL(KC_A)", "LCTL(KC_S)", "LCTL(KC_F)", "LALT(KC_TAB)",
    "LGUI(KC_C)", "LGUI(KC_V)", "LGUI(KC_X)", "LGUI(KC_Z)", "LGUI(KC_A)", "LGUI(KC_S)"]) {
    preset(parse(combo));
  }
  events.set("OSLeft", 0xe3);
  events.set("OSRight", 0xe7);
  function fromEvent(event) {
    return events.get(event?.code) ?? null;
  }
  return {items, info, parse, format, fromEvent, retiredNKRO};
})();
