"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const local = file => path.join(__dirname, "..", file);
const read = file => fs.readFileSync(local(file), "utf8");
const KC = vm.runInNewContext(read("driver/keycodes.js") + "\nKC", {tr: s=>s});

assert.equal(new Set(KC.items.map(k => k.code)).size, KC.items.length);
for(const [key,label] of Object.entries({
  KC_ENT:"Enter", KC_CAPS:"Caps Lock", KC_LCAP:"Locking Caps", KC_SYSREQ:"SysRq",
  KC_INT6:"Intl6", KC_LANG6:"Lang6", KC_EXSEL:"ExSel", KC_PCMM:"KP ,",
  MAC_SPOT:"Spotlight", MAC_MCTL:"Mission Control"
})) assert.equal(KC.info(KC.parse(key)).label,label);
for (const item of KC.items) {
  assert.equal(KC.info(item.code), item);
  assert.equal(KC.parse(item.name), item.code, item.name);
  assert(item.label && item.title && item.group && typeof item.danger === "boolean");
}
for (const group of ["基础", "功能", "层", "鼠标", "宏", "媒体", "Apple", "键盘", "系统", "灯效", "组合"]) {
  assert(KC.items.some(item => item.group === group), group);
}
assert.equal(KC.items.filter(k => k.group === "宏").length, 32);
assert.equal(KC.items.filter(k => k.code >= 0x7e00 && k.code <= 0x7eff).length, 32);
for (const [key, code, via] of [
  ["XXXXXXX", 0, "KC_NO"], ["_______", 1, "KC_TRNS"], ["KC_ESCAPE", 0x29, "KC_ESC"],
  ["KC_SCRL", 0x47, "KC_SLCK"], ["KC_LCMD", 0xe3, "KC_LGUI"],
  ["KC_WHOM", 0xb5, "KC_WWW_HOME"], ["MS_BTN1", 0xd1, "KC_MS_BTN1"],
  ["QK_BOOT", 0x7c00, "RESET"], ["EE_CLR", 0x7c03, "QK_CLEAR_EEPROM"],
  ["GU_TOGG", 0x700b, "MAGIC_TOGGLE_GUI"], ["NK_TOGG", 0x7013, "MAGIC_TOGGLE_NKRO"],
  ["RGB_VAI", 0x7827, "RGB_VAI"], ["QK_MACRO_31", 0x771f, "MACRO(31)"],
  ["MACRO01", 0x7701, "MACRO(1)"], ["USER00", 0x7e00, "CUSTOM(0)"],
  ["KC_FTOG", 0x7e06, "CUSTOM(6)"], ["AP_FOCU", 0x7e19, "CUSTOM(25)"],
  ["MAC_MCTL", 0x7e1f, "CUSTOM(31)"], ["0xdead", 0xdead, "0xDEAD"],
  ["LCTL(KC_C)", 0x106], ["c ( S( kc_a ) )", 0x304], ["HYPR(KC_SPC)", 0xf2c],
  ["MEH_T(KC_ESC)", 0x2729], ["MT(MOD_RALT | MOD_RSFT, KC_ENTER)", 0x3628],
  ["OSM(MOD_RCTL)", 0x52b1], ["LM(3, MOD_LCTL | MOD_LSFT)", 0x5063],
  ["SPC_FN2", 0x422c, "LT(2,KC_SPC)"], ["LT(3, KC_BSPC)", 0x432a],
  ["MO(1)", 0x5221], ["TO(2)", 0x5202], ["TG(4)", 0x5264], ["DF(0)", 0x5240],
  ["OSL(3)", 0x5283], ["TT(4)", 0x52c4], ["KC_DQT", 0x234], ["KC_GT", 0x237]
]) {
  assert.equal(KC.parse(key), code, key);
  if (via) assert.equal(KC.format(code), via, key);
}
for (const bad of [null, true, {}, [], "", " ", "0x", -1, 1.2, NaN, 65536, "0x10000", "KC_NOPE", "4x",
  "MO()", "MO(32)", "TG(2.2)", "LM(16,MOD_LCTL)", "LT(1,MO(2))", "MT(KC_A,KC_A)",
  "OSM(MOD_LCTL|)", "OSM(MOD_C)", "OSM(__proto__)", "KC_A)", "S(KC_A", "S(KC_A)junk", "LCTL(QK_BOOT)",
  "MACRO(128)", "CUSTOM(-1)", "CUSTOM(256)", "TT(0,1)", "KC_A;alert(1)"]) {
  assert.throws(() => KC.parse(bad), /[一-龥]/, String(bad));
}
for (const key of ["RESET", "EE_CLR", "QK_RBT", "KC_TEST", "BT_TEST", "HS_FREQ", "EX_RATE", "MO(5)", "MACRO(32)"]) {
  assert(KC.info(KC.parse(key)).danger, key);
}
for (const [code, expected] of Object.entries({
  KeyA:4, Digit0:39, Enter:40, Escape:41, Space:44, KeyZ:29, NumpadEnter:88,
  Numpad0:98, ArrowRight:79, F12:69, F13:104, F24:115, AudioVolumeUp:169,
  ControlLeft:224, MetaRight:231, OSLeft:227, ShiftRight:229, AltRight:230, Unidentified:null, Fn:null
})) assert.equal(KC.fromEvent({code, key:"!"}), expected, code);

const newest=JSON.parse(read("driver/defaults-v10.json"));
for (const k of ["NK_ON","NK_OFF","NK_TOGG","MAGIC_TOGGLE_NKRO","QK_MAGIC_NKRO_OFF","0x7012"]) {
  assert(KC.retiredNKRO(KC.parse(k)));
}
assert(!KC.items.some(k=>KC.retiredNKRO(k.code)));
assert(![...newest.map,...newest.encoders].some(KC.retiredNKRO));
assert.deepEqual([newest.map[142],newest.map[322],newest.map[52],newest.map[232]],[0,0,17,17]);

const defaults = JSON.parse(read("driver/defaults.json"));
const previous = JSON.parse(read("driver/defaults-v4.json"));
const fnRow = names => names.split(" ").map(name => KC.parse(name));
const oldRow = fnRow("KC_F1 KC_F2 KC_F3 KC_F4 KC_F5 KC_F6 KC_F7 KC_F8 KC_F9 KC_F10 KC_F11 KC_F12");
const macRow = fnRow("KC_BRID KC_BRIU MAC_MCTL MAC_SPOT MAC_DICT MAC_FOCUS KC_MPRV KC_MPLY KC_MNXT KC_MUTE KC_VOLD KC_VOLU");
assert.equal(previous.map.length,450);
assert.deepEqual(previous.map.slice(91,103),oldRow);
assert.deepEqual(previous.map.slice(271,283),oldRow);
assert.deepEqual(defaults,{...previous,map:[...previous.map.slice(0,271),...macRow,...previous.map.slice(283)]});
for (const code of [...previous.map, ...defaults.map, ...defaults.encoders]) {
  assert(!KC.format(code).startsWith("0x"), "Default key should have a VIA name " + code);
  assert(KC.retiredNKRO(code) || KC.items.includes(KC.info(code)), "Missing default key " + code);
}

for (const model of ["nut65", "nut65cu"]) {
  const keys = JSON.parse(read("via/" + model + "-custom.json")).customKeycodes;
  assert.equal(keys.length, 32);
  keys.forEach(({shortName}, i) => assert.equal(KC.parse(shortName), 0x7e00 + i, shortName));
  const board = "build/qmk/keyboards/leku/" + model + "/keyboard.json";
  if (fs.existsSync(local(board))) {
    JSON.parse(read(board)).keycodes.forEach(({key, aliases = []}, i) => {
      assert.equal(KC.info(0x7e00 + i).name, key);
      for (const alias of aliases) assert.equal(KC.parse(alias), 0x7e00 + i, alias);
    });
  }
}

// Optionally compare with a local checkout of the official VIA 12 dictionary.
if (fs.existsSync(local("build/via-research/v12.ts"))) {
  const source = read("build/via-research/v12.ts");
  const dict = new Map([...source.matchAll(/^\s*([a-zA-Z]\w*): (0x[0-9a-fA-F]+),/gm)].map(([, k, v]) => [k, Number(v)]));
  assert(dict.size > 450);
  for (const [key, code] of dict) {
    assert.equal(KC.parse(key), code, key);
    assert.equal(dict.get(KC.format(code)), code, key);
  }
  if (fs.existsSync(local("build/via-research/deprecated-keycodes.ts"))) {
    const aliases = read("build/via-research/deprecated-keycodes.ts");
    for (const [, alias, canonical] of aliases.matchAll(/^\s*(\w+): '([^']+)',/gm)) {
      assert.equal(KC.parse(alias), KC.parse(canonical), alias);
    }
  }
  console.log("VIA 12 dictionary matched", dict.size, "names");
}
for (let code = 0; code <= 65535; code++) {
  assert.equal(KC.parse(KC.format(code)), code);
  assert.equal(KC.parse(KC.info(code).name), code);
}
console.log("Keycode tests passed,", KC.items.length, "selectable keys and 65536 round trips");
