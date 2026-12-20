// Run with node tests/macros.cjs. No keyboard / HID access.
const assert = require("node:assert/strict");
const {readFileSync} = require("node:fs");
const {join} = require("node:path");
const source = name => readFileSync(join(__dirname,"..","driver",name+".js"),"utf8");
const {KC,Macros} = Function("const tr=s=>s;"+source("keycodes")+"\n"+source("macros")+"\nreturn {KC,Macros};")();
const {encode,decode,unbalanced} = Macros;
const capacity = 2382;
const slots = Array(32).fill("");
const bytes = (...data) => Uint8Array.from(data);

// VIA v11+ expressions. QMK uses 01 followed by tap/down/up/delay,
// ASCII delay digits terminated by '|', and 00 for each macro slot.
const sample = ["Hi{KC_ENT}","{+KC_LCTL}{KC_C}{-KC_LCTL}","{50}\\{}","{KC_LSFT, KC_A}"];
const wire = bytes(
  72,105,1,1,40,0,
  1,2,224,1,1,6,1,3,224,0,
  1,4,53,48,124,123,125,0,
  1,2,225,1,2,4,1,3,4,1,3,225,0
);
assert.deepEqual(encode(sample,wire.length),wire);
const padded = new Uint8Array(capacity);
padded.set(wire);
const loaded = decode(padded,32);
assert.equal(loaded.length,32);
assert.deepEqual(loaded.slice(0,3),sample.slice(0,3));
assert.equal(loaded[3],"{KC_LSFT,KC_A}");
assert.deepEqual(loaded.slice(4),slots.slice(4));
assert.deepEqual(encode(loaded,capacity),bytes(...wire,...Array(28).fill(0)));
assert.equal(unbalanced(sample),false);
assert.equal(unbalanced(["{+KC_A}","{-KC_A}"]),true);
assert.equal(unbalanced(["{+KC_A}{+KC_B}{-KC_A}{-KC_B}"]),false);
assert.equal(unbalanced(["{+KC_A}{+KC_A}{-KC_A}"]),true);

const valid = ["\t\n ASCII~", "{0}{9999}", "C:\\Path\\{}", "{KC_BSLS}{KC_ESC}", "{+KC_RGUI}{-KC_RGUI}", "{KC_LCTL,KC_LSFT,KC_S}"];
assert.deepEqual(decode(encode(valid,capacity),valid.length),valid);
let keys = 0;
for (let code = 4; code <= 255; code++) {
  if (!KC.format(code).startsWith("KC_")) continue;
  const value = bytes(1,1,code,0);
  assert.deepEqual(encode(decode(value,1),4),value,KC.format(code));
  keys++;
}
assert(keys > 150);
assert.deepEqual(encode(slots,capacity),new Uint8Array(32));
slots[31] = "x".repeat(capacity-32);
assert.equal(encode(slots,capacity).length,capacity);
assert.deepEqual(decode(encode(slots,capacity),32),slots);
assert.throws(()=>encode(slots,capacity-1),/超过容量 1 字节/);
assert.throws(()=>encode(slots.concat(""),capacity),/数量/);
assert.throws(()=>encode([],capacity),/数量/);
assert.throws(()=>encode([null],capacity),/字符串/);
assert.throws(()=>encode([""],NaN),/容量/);
for (const text of ["{","{}","{ }","{{KC_A}}","{+KC_A,KC_B}","{KC_A,}","{KC_A,KC_A}","{KC_A,\nKC_B}",
  "{KC_FAKE}","{KC_GESC}","{KC_NO}","{KC_TRNS}","{MO(1)}","{0x1234}","{10000}","{-1}","{2.5}",
  "中文","🙂","\0","\x01","\x02","\r"]) {
  assert.throws(()=>encode(["",text],capacity),/M1/,JSON.stringify(text));
}
for (const data of [[255],[0,255],[128,0],[1,1,0],[1,3,1,0],[1,2,255,0],[1,0],[1,5,4,0],
  [1,4,124,0],[1,4,97,124,0],[1,4,49,0],[1,4,49,50,51,52,53,124,0]]) {
  assert.throws(()=>decode(bytes(...data),1),/宏/,JSON.stringify(data));
}
assert.throws(()=>decode(bytes(65,0),2),/宏/);
assert.throws(()=>decode(bytes(92,1,1,4,0),1),/反斜杠/);
assert.throws(()=>decode(new Uint8Array(33),33),/数量/);
console.log("VIA 12 macro codec OK ·",keys,"keys, 32 slots, 2382 bytes, bad frames/expressions rejected");
