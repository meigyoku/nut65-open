"use strict";
const models = [
  { vendorId: 0x342d, productId: 0xe51a, label: tr("标准版") },
  { vendorId: 0x342d, productId: 0xe545, label: tr("CU 版") }
];
const usage = { usagePage: 0xff60, usage: 0x61 };
const filters = models.map(({vendorId, productId}) => ({vendorId, productId, ...usage}));

// The two factory definitions agree on these 67 positions. Omit the virtual row.
const columns = [
  [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14],
  [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14],
  [0,1,2,3,4,5,6,7,8,9,10,11,13,14],
  [0,2,3,4,5,6,7,8,9,10,11,12,13,14],
  [0,1,2,5,10,11,12,13,14]
];

function modelOf(device) {
  const board = models.find(m => m.vendorId === device.vendorId && m.productId === device.productId);
  return board && device.collections.some(c => c.usagePage === usage.usagePage && c.usage === usage.usage)
    ? board : null;
}

function hasReports(device) {
  const valid = report => report.reportId === 0 &&
    report.items.reduce((size, item) => size + item.reportSize * item.reportCount, 0) === 256;
  return device.collections.some(c => c.usagePage === usage.usagePage && c.usage === usage.usage &&
    c.inputReports.some(valid) && c.outputReports.some(valid));
}

// This entry point stays read-only even on old firmware. VIA editing uses
// separate, device-bound builders after a successful Studio handshake.
function query(device, bytes) {
  const singleKey = bytes.length === 4 && bytes[0] === 0x04 &&
    Number.isInteger(bytes[1]) && bytes[1] >= 0 && bytes[1] < 32 && columns[bytes[2]]?.includes(bytes[3]);
  const info = bytes.length === 1 && (bytes[0] === 0x01 || bytes[0] === 0x11);
  const identity = bytes.length === 2 && bytes[0] === 2 && bytes[1] === 4;
  if (!(singleKey || info || identity) || !modelOf(device) || !hasReports(device) || !device.opened) {
    throw new Error(tr("设备接口或查询参数不匹配，已停止读取。"));
  }
  const packet = new Uint8Array(32);
  packet.set(bytes);
  return exchange(device, packet, bytes);
}

// Requests that change nothing on the keyboard, so a lost one can be sent again.
// Writes are sent once: after a lost reply only a fresh read tells what was stored.
const repeatable = packet => packet[0] === 0xda ? [0,5].includes(packet[6]) :
  [1,2,4,8,0x0c,0x0d,0x0e,0x11,0x12,0x14].includes(packet[0]);

function exchange(device, packet, prefix) {
  return new Promise((resolve, reject) => {
    const attempts = repeatable(packet) ? 3 : 1;
    let sent = 0, timer;
    function send() {
      sent++;
      timer = setTimeout(() => sent < attempts ? send() :
        finish(null, new Error(tr("读取超时。请确认已切换有线模式，并关闭其他键盘驱动。"))), attempts > 1 ? 700 : 1500);
      device.sendReport(0, packet).catch(error => finish(null, error));
    }
    function disconnected(event) {
      if (event.device === device) finish(null, new Error(tr("键盘已断开，请重新接入 USB。")));
    }
    function finish(data, error) {
      clearTimeout(timer);
      device.removeEventListener("inputreport", onReport);
      navigator.hid.removeEventListener("disconnect", disconnected);
      if (error) reject(error);
      else resolve(data);
    }
    function onReport({data, reportId}) {
      if (reportId !== 0 || data.byteLength !== 32) return;
      if (data.getUint32(0)===0xff4e3657) return finish(null,new Error(tr("键盘报告存储写入失败或设置已损坏，已停止保存。请先重新上电再读取。若仍有此提示，v1.2 起可按住 Fn + Esc 5 秒恢复出厂，再导入备份。")));
      if (data.getUint8(0)===0xff) return finish(null,new Error(tr("键盘不支持本次请求，请检查型号与固件版本。")));
      if (!prefix.every((value, i) => value === data.getUint8(i))) return;
      if (sent < 2) return finish(data);
      // The first reply may only have been late. Let its twin pass unheard,
      // or a later identical request could take it for a fresh answer.
      clearTimeout(timer);
      device.removeEventListener("inputreport", onReport);
      setTimeout(finish, 100, data);
    }
    device.addEventListener("inputreport", onReport);
    navigator.hid.addEventListener("disconnect", disconnected);
    send();
  });
}

"use strict";
// Only our own firmware advertises the model-specific N6 version via standard VIA.
const controls = ["down", "up", "socd", "mode", "effect", "level", "main", "hue", "sat", "val", "speed"];
const maxima = [80, 80, 1, 2, 12, 4, 45, 255, 255, 160, 255];
const sleepFields = ["rfLight", "rfDeep", "btLight", "btDeep"];
const fields = [...controls, ...sleepFields];
const lightSeconds = [0,5,10,15,30,45,60,90,120,180,240];
const deepOff = 254;
const deepMinutes = [deepOff,1,2,3,5,10,15,20,30];
let sequence = 0;
let firmwareVersion = null;

function sleepError(values) {
  for (const [name, light, deep] of [["2.4 GHz", values.rfLight, values.rfDeep], [tr("蓝牙"), values.btLight, values.btDeep]]) {
    if (!lightSeconds.includes(light) || !deepMinutes.includes(deep))
      return name + tr(" 休眠时间不受支持，请检查固件版本并重新读取。");
    if (deep !== deepOff && light >= deep * 60)
      return name + tr(" 深睡须晚于浅睡。请在「休眠」中缩短浅睡时间或延长深睡时间。");
  }
  return "";
}

function checkFields(values, fromDevice = false) {
  if (controls.some((k,i) => !Number.isInteger(values[k]) || values[k] < 0 || values[k] > maxima[i]))
    throw new Error(tr("参数超出范围，已停止操作。请重新读取设置。"));
  const error = sleepError(values);
  if (error) throw new Error(fromDevice ? tr("键盘返回的休眠设置无效，请检查固件版本并重新读取。") : error);
}

// Firmware newer than LATEST is treated like LATEST, so it must keep the packet
// layout, key codes and factory keymap. Firmware that changes any of them sets
// settings reply byte 31, which nutPacket() refuses before anything is written.
const LATEST = 13;

// The product release label is independent of the byte used by VIA and N65.
const releaseLabel = revision => revision === 13 ? "v1.2" : revision === 10 ? "v1.1" : revision === 9 ? "v1.0" : "V" + revision;

function firmwareID(pid, version) {
  return (pid === 0xe545 ? 0x4e360200 : 0x4e360100) + version;
}

async function checkFirmware(device) {
  requireLive(device);
  const id = (await query(device, [2, 4])).getUint32(2);
  requireLive(device);
  const version = id & 255;
  if (device.productId !== selectedPID() || version < 4 || id !== firmwareID(device.productId, version))
    throw new Error(tr("请确认型号和 NUT65 Open 固件。当前仅支持 VIA 键位检查。"));
  if (firmwareVersion !== null && firmwareVersion !== version)
    throw new Error(tr("固件版本已变化，已停止操作。请先导出草稿，再断开并重新连接。"));
  firmwareVersion = version;
}

const nutRead = device => nutPacket(device, 0);

// Only an explicit busy reply or a local preflight can guarantee no write.
class ApplyBlocked extends Error {}

async function nutPacket(device, op, values) {
  await checkFirmware(device);
  if (op && !studioReady()) throw new Error(tr("需要先读取设置。"));
  const packet = new Uint8Array(32);
  const model = device.productId === 0xe545 ? 2 : 1;
  const header = [0xda, 78, 54, 53, firmwareVersion, model, op, ++sequence & 255];
  packet.set(header);
  if (op === 1) {
    packet.set(controls.map(k => values[k]), 10);
    // Bytes 21 and 22 are read-only battery and music status.
    packet.set(sleepFields.map(k => values[k]), 23);
  }
  const previousStage = writeStage;
  if (op === 1) writeStage = tr("参数");
  const reply = await exchange(device, packet, [...header, 0xac]);
  requireLive(device);
  if (op === 1 && reply.getUint8(9) === 2) {
    writeStage = previousStage;
    throw new ApplyBlocked(tr("键盘正在处理输入或录色。请松开所有按键、结束录色后再点「应用到键盘」。"));
  }
  if (reply.getUint8(9) === 2) throw new Error(tr("请松开方向键 W/A/S/D，结束灯光录制或等待音乐切换完成，再重新读取。"));
  if (reply.getUint8(9)) throw new Error(tr("键盘拒绝了本次参数。"));
  const result = {};
  controls.forEach((k,i) => result[k] = reply.getUint8(10 + i));
  sleepFields.forEach((k,i) => result[k] = reply.getUint8(23 + i));
  checkFields(result, true);
  result.socd = Boolean(result.socd);
  result.battery = reply.getUint8(21);
  result.music = Boolean(reply.getUint8(22));
  if (firmwareVersion >= 5) {
    const flags = reply.getUint8(27);
    if (flags & 0xc0 || reply.getUint16(29) || reply.getUint8(31))
      throw new Error(tr("固件使用了此页面不认识的新协议，已停止操作。请更新 Studio。"));
    const age = reply.getUint8(28);
    if (age === 255 || result.battery > 100) result.battery = 255;
    result.status = {
      plugged: Boolean(flags & 1), full: (flags & 3) === 3,
      fresh: Boolean(flags & 4) && result.battery <= 100, age,
      macLock: Boolean(flags & 8), winLock: Boolean(flags & 16), mac: Boolean(flags & 32)
    };
  }
  return result;
}

async function nutApply(device, settings) {
  const values = {...settings, socd:Number(settings.socd)};
  checkFields(values);
  const latest = await nutRead(device);
  if (!saved || fields.some(k => latest[k] !== saved[k]) || latest.music !== saved.music)
    throw new Error(tr("键盘设置已变化，请重新读取后再编辑。"));
  await nutPacket(device, 1, values);
  const actual = await nutRead(device);
  if (fields.some(k => settings[k] !== actual[k])) throw new Error(tr("回读值与提交值不一致，请重新读取。"));
  return actual;
}

async function nutMusic(device, action) {
  const op = {next:2, calibrate:3, off:4}[action];
  if (!Number.isInteger(op)) throw new Error(tr("未知的音乐操作。"));
  await nutRead(device);
  return nutPacket(device, op);
}

// Diagnostic reads use a distinct payload. Never poll on page load or while typing.
async function readRadioSnapshot(device) {
  if (!studioReady() || firmwareVersion<11 || device!==mapDevice)
    throw Error(tr("无线诊断需要 NUT65 Open v1.2 或更新的固件。"));
  await checkFirmware(device);
  const model=device.productId===0xe545 ? 2:1;
  const header=[0xda,78,54,53,firmwareVersion,model,5,++sequence & 255];
  const packet=new Uint8Array(32);
  packet.set(header);
  const reply=await exchange(device,packet,[...header,0xac]);
  requireLive(device);
  const channel=["USB",tr("蓝牙 1"),tr("蓝牙 2"),tr("蓝牙 3"),null,null,"2.4 GHz"][reply.getUint8(10)];
  const link=[tr("未知"),tr("配对中"),tr("已连接"),tr("已断开"),tr("已拒绝")][reply.getUint8(11)];
  const queued=reply.getUint8(12);
  const status=[tr("无恢复任务"),tr("选择通道或配对中"),tr("恢复中"),tr("恢复中 · 重选通道")][reply.getUint8(13)];
  if (reply.getUint8(9) || !channel || !link || !status || queued>200)
    throw Error(tr("无法识别无线诊断数据，请核对固件版本并重试。"));
  return {channel,link,status,queued,
    counters:Array.from({length:9},(_,i)=>reply.getUint16(14+i*2,true))};
}
