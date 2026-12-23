// Each generation shares one keymap across the two boards. Use the last
// successful read as the reset template, even if a draft survives unplugging.
const stocks = {10:{{defaults-v10}}, 4:{{defaults-v4}}, 5:{{defaults}}, 9:{{defaults-v9}}};
stocks[13] = stocks[12] = stocks[11] = stocks[10]; // Same mapping and retired codes.
stocks[8] = stocks[7] = stocks[6] = stocks[5]; // Same persisted layout and factory assignments.
const stock = () => stocks[Math.min(baseline.version, LATEST)];
function normalizeRollover(draft,revision) {
  if (revision<10) return;
  for (const field of ["map","encoders"]) {
    if (!draft[field]?.some(KC.retiredNKRO)) continue;
    draft[field]=draft[field].map(code=>KC.retiredNKRO(code)?0:code);
    draft.retiredNKRO=true;
  }
}
const SLOT_COUNT = 32, MACRO_CAPACITY = 2382;
const sameArray = (a,b) => a.length===b.length && a.every((v,i)=>v===b[i]);
const deltaIndices = (before,after) => after.flatMap((v,i)=>before[i]===v ? [] : [i]);
const word = n => [n>>8, n&255];
const validWord = n => Number.isInteger(n) && n>=0 && n<=65535;
const blankStore = () => ({
  version:LATEST, map:[...stocks[LATEST].map], macros:Array(SLOT_COUNT).fill(""), encoders:[...stocks[LATEST].encoders],
  masterOff:false, layout:0, uptime:0
});
const copyStore = v => ({...v,map:[...v.map],macros:[...v.macros],encoders:[...v.encoders]});
let baseline = blankStore(), work = copyStore(baseline), mapDevice = null;
let macroError = "", macroFault = "", writeStage="";
let boardDraftPID = null;
let keepAllMap = false, keepAllMacros = false, keepAllEncoders = false;
let keepMaster = false;
const studioReady = () => Boolean(linked && saved && settingsDevice===current && mapDevice===current &&
  firmwareVersion===baseline.version);
const mapDirty = () => !sameArray(work.map,baseline.map) || !sameArray(work.encoders,baseline.encoders);
const macrosDirty = () => !sameArray(work.macros,baseline.macros);
const viaDirty = () => mapDirty() || macrosDirty() || work.masterOff!==baseline.masterOff;
function macroState() { return {values:work.macros.slice(),capacity:MACRO_CAPACITY,busy}; }
function macroProblem(text) { macroError=text; updateAccess(); }
function editMacros(values) {
  if (busy || values.length!==SLOT_COUNT) return;
  work.macros=values.slice();
  boardDraftPID=selectedPID();
  updateAccess();
}
function requireLive(device) {
  if (!linked || !device || current!==device || !device.opened || !hasReports(device) || !modelOf(device))
    throw new Error(tr("连接已改变，请重新连接并读取。"));
}
const Via = (() => {
  // Private command builders only. No arbitrary vendor packets from files/UI.
  async function packet(device,bytes) {
    requireLive(device);
    if (!bytes.length || bytes.length>32 || !bytes.every(n=>Number.isInteger(n)&&n>=0&&n<256))
      throw Error(tr("无效的 VIA 数据包。"));
    const frame = new Uint8Array(32);
    frame.set(bytes);
    const data = await exchange(device,frame,bytes);
    requireLive(device);
    return data;
  }
  async function writable(device,bytes) {
    if (!studioReady() || device!==mapDevice || !busy) throw Error(tr("需要先读取匹配的定制键盘。"));
    // VIA writes have no version in their payload. Recheck between chunks.
    await checkFirmware(device);
    writeStage=({5:tr("键位"), 0x13:tr("键位"), 0x15:tr("编码器"), 0x0f:tr("宏"), 10:tr("重置")})[bytes[0]] || tr("灯光");
    return packet(device,bytes);
  }
  async function checkDevice(device) {
    await checkFirmware(device);
    if ((await query(device,[0x11])).getUint8(1)!==5)
      throw Error(tr("键层数量与定制固件不符，已停止操作。"));
  }
  async function readBuffer(device,cmd,size) {
    const result = new Uint8Array(size);
    for(let i=0;i<size;i+=28) {
      const len=Math.min(28,size-i);
      const part=await packet(device,[cmd,...word(i),len]);
      result.set(new Uint8Array(part.buffer,part.byteOffset+4,len),i);
    }
    return result;
  }
  async function readMap(device) {
    const b=await readBuffer(device,0x12,900);
    return Array.from({length:450},(_,i)=>b[2*i]*256+b[2*i+1]);
  }
  async function readMacros(device) {
    const slots=(await packet(device,[0x0c])).getUint8(1);
    const size=(await packet(device,[0x0d])).getUint16(1);
    if (slots!==SLOT_COUNT || size!==MACRO_CAPACITY) throw Error(tr("设备的宏槽或容量与定制固件不匹配。"));
    return readBuffer(device,0x0e,size);
  }
  async function readEncoders(device) {
    const out=[];
    for(let i=0;i<10;++i) out.push((await packet(device,[0x14,i>>1,0,i&1])).getUint16(4));
    return out;
  }
  async function readEffect(device) {
    const effect=(await packet(device,[8,3,2])).getUint8(3);
    if (effect>46) throw Error(tr("无法识别主灯效编号。"));
    return effect;
  }
  const readUptime=async device=>(await packet(device,[2,1])).getUint32(2);
  async function read(device) {
    await checkDevice(device);
    const map=await readMap(device);
    const encoders=await readEncoders(device);
    const raw=await readMacros(device);
    let macros=Array(SLOT_COUNT).fill(""), fault="";
    try {
      if (raw[raw.length-1]) throw Error(tr("上次写入中断。"));
      macros=Macros.decode(raw,SLOT_COUNT);
      if (macros.length!==SLOT_COUNT) throw Error(tr("宏数量不匹配。"));
    } catch(e) {
      fault=tr("宏区无法完整解析，未载入为可编辑宏。")+e.message+tr(" 可先导出原始宏区，再选择修复。");
    }
    const masterOff=(await readEffect(device))===0;
    const layout=(await packet(device,[2,2])).getUint32(2);
    const uptime=await readUptime(device);
    await checkFirmware(device);
    return {version:firmwareVersion,map,encoders,macros,raw,fault,masterOff,layout,uptime};
  }
  async function writeMacros(device,bytes) {
    const end=MACRO_CAPACITY-1;
    const write=(i,chunk)=>writable(device,[0x0f,...word(i),chunk.length,...chunk]);
    // QMK will not play from an incompletely written buffer. Check the
    // sentinel itself before modifying any macro; clear it only after compare.
    await write(end,[255]);
    if ((await packet(device,[0x0e,...word(end),1])).getUint8(4)!==255)
      throw Error(tr("宏区写入保护标志回读失败。"));
    for(let i=0;i<end;i+=28) {
      const chunk=bytes.subarray(i,Math.min(i+28,end));
      if (!sameArray(chunk,baseline.raw.subarray(i,i+chunk.length))) await write(i,chunk);
    }
    const check=await readBuffer(device,0x0e,MACRO_CAPACITY);
    if (check[end]!==255 || !sameArray(check.subarray(0,end),bytes.subarray(0,end)))
      throw Error(tr("宏区回读不一致，已保留中断标记。请重新读取并修复。"));
    await write(end,[0]);
  }
  async function apply(device) {
    if (!studioReady() || macroError || (macroFault && macrosDirty())) throw Error(tr("请先读取配置并检查宏。"));
    const changes=deltaIndices(baseline.map,work.map);
    const enc=deltaIndices(baseline.encoders,work.encoders);
    const changingMacros=macrosDirty() || repairMacros;
    const bytes=new Uint8Array(MACRO_CAPACITY);
    if (changingMacros) bytes.set(Macros.encode(work.macros,MACRO_CAPACITY));
    if (!work.map.every(validWord) || !work.encoders.every(validWord)) throw Error(tr("无效键码。"));
    const settings={...draft};
    checkFields({...settings,socd:Number(settings.socd)});
    // Settings travel in one packet of their own. Unless keys or macros change
    // too, leave those unread. Checking them before and after takes some 260
    // more replies, and a single lost one would stop the whole job.
    const rewrote=Boolean(changes.length || enc.length || changingMacros);
    await checkDevice(device);
    const stale=()=>{throw Error(tr("键盘内容已变化。请先导出草稿，重新读取后再应用。"));};
    if ((rewrote && (!sameArray(await readMap(device),baseline.map) ||
        !sameArray(await readEncoders(device),baseline.encoders) ||
        !sameArray(await readMacros(device),baseline.raw))) ||
        (await readEffect(device))!==(baseline.masterOff ? 0 : saved.main || 46)) stale();
    const latest=await nutRead(device);
    if (fields.some(k=>saved[k]!==latest[k]) || saved.music!==latest.music) stale();
    // Check the cooked matrix before the first write, including the macro sentinel.
    // V7 also checks raw key activity when committing input settings.
    const inputChanged=["down","up","socd"].some(k=>settings[k]!==saved[k]);
    if ((inputChanged || rewrote) && (await matrix(device)).some(Boolean))
      throw new ApplyBlocked(tr("请松开所有按键，再点「应用到键盘」。"));
    // Send the potentially busy command first. No keymap or macro edit has
    // reached the board if it refuses. Lost replies still require a fresh read.
    if (fields.some(k=>settings[k]!==saved[k])) {
      const applied=await nutPacket(device,1,{...settings,socd:Number(settings.socd)});
      if (fields.some(k=>applied[k]!==settings[k] && !(k==="main" && work.masterOff)))
        throw Error(tr("参数回读值与提交值不一致，已停止后续写入。"));
    }
    if (changingMacros) await writeMacros(device,bytes);
    for(const i of enc) await writable(device,[0x15,i>>1,0,i&1,...word(work.encoders[i])]);
    // One 32-byte VIA report fits a four-byte header and 14 complete keys.
    // Keep old firmware on the single-key path. Never rewrite gaps in a draft.
    for (let n=0; n<changes.length;) {
      const i=changes[n++];
      let end=i+1;
      if (baseline.version>=9) {
        while (end-i<14 && changes[n]===end) { ++n; ++end; }
      }
      if (end===i+1) {
        await writable(device,[5,Math.floor(i/90),Math.floor(i%90/15),i%15,...word(work.map[i])]);
      } else {
        await writable(device,[0x13,...word(2*i),2*(end-i),...work.map.slice(i,end).flatMap(word)]);
      }
    }
    // VIA all-off (0) and dark main area (46) both read as N6 mode 0.
    const effect=work.masterOff ? 0 : settings.main || 46;
    const reapplyPower=work.masterOff!==baseline.masterOff ||
      (work.masterOff && ["mode","effect","level","main","hue","sat","val","speed"].some(k=>settings[k]!==saved[k]));
    if (reapplyPower && await readEffect(device)!==effect) {
      await writable(device,[7,3,2,effect]);
      await writable(device,[9,3]);
    }
    if (writeStage) writeStage=tr("最终回读");
    const actual=await nutRead(device);
    const result=rewrote ? await read(device) :
      {...baseline,masterOff:(await readEffect(device))===0,uptime:await readUptime(device)};
    if (fields.some(k=>actual[k]!==((k==="main" && work.masterOff) ? 0:settings[k])) || !sameArray(result.map,work.map) ||
        !sameArray(result.encoders,work.encoders) || result.masterOff!==work.masterOff ||
        !sameArray(result.raw,changingMacros?bytes:baseline.raw))
      throw Error(tr("回读值与提交值不一致。"));
    return {actual,result,rewrote};
  }
  async function identify(device) {
    await checkDevice(device);
    const before=await readEffect(device);
    for (let i=0;i<6;++i) {
      await writable(device,[3,5,i]);
      await new Promise(resolve=>setTimeout(resolve,200));
    }
    if ((await readEffect(device))!==before) throw Error(tr("灯光状态有变化，请重新读取。"));
  }
  async function matrix(device) {
    if (!studioReady()) throw Error(tr("请先连接兼容的键盘再读取矩阵。"));
    const reply = await packet(device,[2,3,0]);
    return Array.from({length:6},(_,i)=>reply.getUint16(3+2*i));
  }
  async function factoryReset(device) {
    await checkDevice(device);
    await writable(device,[10]);
  }
  return {read,apply,identify,matrix,factoryReset};
})();
