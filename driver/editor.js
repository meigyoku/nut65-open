const $ = id => document.getElementById(id);
const hex = n => n.toString(16).toUpperCase().padStart(4, "0");
const hid = navigator.hid;
const layer = $("layer");
const connect = $("connect");
const initialHint = $("hint").textContent;
let current = null;
let linked = false;
let selected;
let busy = false;
let revision = 0;
let draftNote = ""; // Says that a lost connection left a draft behind, until it is read back or dropped.

const legends = [
  "Esc 1 2 3 4 5 6 7 8 9 0 - = Backspace Home",
  "Tab Q W E R T Y U I O P [ ] \\ End",
  "Caps A S D F G H J K L ; ' Enter PgUp",
  "Shift Z X C V B N M , . / Shift ↑ PgDn",
  "Ctrl Win Alt Space Alt Fn ← ↓ →"
];
const widths = [
  {13:2}, {0:1.5,13:1.5}, {0:1.75,13:2.25}, {0:2.25,12:1.75},
  {0:1.25,1:1.25,2:1.25,5:6.25,10:1.25,11:1.25}
];

function selectKey(key) {
  selected?.setAttribute("aria-pressed", "false");
  selected = key;
  key.setAttribute("aria-pressed", "true");
  $("position").textContent = key.dataset.name;
  $("coord").textContent = key.dataset.row + " / " + key.dataset.col;
  $("code").textContent = "—";
}

columns.forEach((cols, row) => {
  const line = document.createElement("div");
  line.className = "line";
  let pen = 0;
  const names = legends[row].split(" ");
  cols.forEach((col, i) => {
    const key = document.createElement("button");
    const name = names[i];
    key.className = "key";
    if (name.length > 1) key.classList.add("wide");
    if (["W","A","S","D"].includes(name)) key.classList.add("axis");
    if ((row === 1 && col >= 1 && col <= 5) || (row === 2 && !col) || (row === 4 && col < 2))
      key.classList.add("indicator");
    const units = widths[row][col] || 1;
    if (row === 4 && col === 12) pen += .5;
    key.x = (pen + units / 2) / 16;
    key.y = row / 4;
    pen += units;
    key.style.setProperty("--w", widths[row][col] || 1);
    if (row === 4 && col === 12) key.style.marginLeft = "calc(3.125% + .27cqw)";
    Object.assign(key.dataset, {row, col, name});
    key.title = name + " · " + row + ", " + col;
    key.setAttribute("aria-label", key.title);
    key.setAttribute("aria-pressed", "false");
    const face = document.createElement("span");
    face.textContent = name === "Space" ? "" : name;
    key.append(face, document.createElement("small"));
    key.onclick = () => {
      if (busy || !$("testPane").hidden) return;
      visit(slotOf(key));
      if (reactiveMode() && !$("lightPane").hidden) {
        hits.unshift({x:key.x, y:key.y, time:elapsed});
        hits.length = Math.min(hits.length, 6);
        paint();
      } else if (!viewingMap() && $("macroPane").hidden && !document.body.classList.contains("big")) tabFor("keyPane").click();
      if (linked && !mapDevice) run(readKey);
    };
    line.append(key);

  });
  $("keys").append(line);
});

// Standing advice, shown while message() has no result or error to show.
function hint(text) {
  $("hint").textContent = text;
}

const noteThen = text => draftNote ? draftNote + (chinese ? "" : " ") + text : text;

function refresh() {
  const model = current && modelOf(current);
  $("usb").textContent = model ? hex(model.vendorId) + ":" + hex(model.productId) : "—";
  $("status").textContent = model ? model.label + (studioReady() ? " · "+releaseLabel(firmwareVersion) : "") +
    (linked ? tr(" · 已连接") : tr(" · 已识别")) : tr("未连接");
  $("status").dataset.state = linked ? "ready" : "idle";
  $("action").textContent = busy ? tr("请稍候") : linked ? tr("断开连接") : model ? tr("读取 VIA") : tr("连接键盘");
  layer.disabled = busy;
  languageButton.disabled = busy;
  connect.disabled = !hid || busy;
  updateAccess();
}

async function release(keep=false) {
  const old = current;
  const wasWriting=busy && writeStage;
  const keepDraft=keep && (dirty || wasWriting || readFailed && mapDevice);
  const oldLayer=currentLayer();
  stopInteractions();
  current = null;
  linked = false;
  firmwareVersion = null;
  if ($("review").open) $("review").close();
  if (keepDraft) {
    boardDraftPID=old?.productId || boardDraftPID || selectedPID();
    if (saved) for(const id of fields) if (saved[id]!==draft[id]) offlineFields.add(id);
    settingsDevice=saved=mapDevice=null;
    readFailed=false;
    draftNote=(wasWriting?tr("写入中断（")+writeStage+tr("），部分设置可能已生效。"):tr("连接中断。"))+tr("已保留本页草稿，请先导出草稿，重连后核对。");
    message(draftNote,true);
  } else forgetSettings();
  setupLayers(5,keepDraft?oldLayer:1);
  visit(keepDraft?slot:16);
  if (!keepDraft) $("code").textContent="—";
  $("protocol").textContent="—";
  if (old?.opened) await old.close().catch(() => {});
}

async function run(task) {
  if (busy) return;
  stopInteractions();
  writeStage="";
  busy = true;
  revision++;
  refresh();
  try {
    if (matrixJob) await matrixJob.catch(()=>{});
    await task();
  } catch (error) {
    if (current) await release(true);
    const reason = error.name === "NotFoundError" ? tr("未选择设备。可重新点击连接键盘。") :
      error.name === "SecurityError" ? tr("浏览器限制了 HID 访问，请使用桌面 Chrome 或 Edge 直接打开本文件。") :
      error instanceof DOMException ? tr("无法访问键盘。请检查 USB 连接与授权，并关闭其他驱动后重试。") : error.message;
    message(noteThen(reason), true);
  } finally {
    busy = false;
    refresh();
  }
}

async function readKey() {
  if (!selected) return;
  const {row, col} = selected.dataset;
  $("code").textContent = "…";
  const data = await query(current, [0x04, Number(layer.value), Number(row), Number(col)]);
  $("code").textContent = "0x" + hex(data.getUint16(4));
}

async function connectBoard() {
  if (linked) {
    await release();
    hint(initialHint);
    return;
  }
  if (!current) {
    const devices = (await hid.requestDevice({filters})).filter(modelOf);
    if (devices.length !== 1) {
      message(noteThen(devices.length ? tr("发现多个接口。请暂时拔下接收器或另一把键盘，再重新连接。") : tr("未选择兼容的键盘，可重新连接。")), Boolean(devices.length || draftNote));
      return;
    }
    current = devices[0];
  }
  const device = current;
  if (dirty && boardDraftPID && boardDraftPID!==device.productId) {
    current=null;
    message(tr("当前草稿属于另一型号，请先导出草稿，再主动切换型号。"),true);
    return;
  }
  updateAccess(); // Match the selected PID before reading any model-specific data.
  if (!hasReports(device)) throw new Error(tr("发现键盘，但报告格式与预期不同。未发送请求。"));
  if (!device.opened) await device.open();
  if (current !== device) { await device.close(); return; }
  const version = (await query(device, [0x01])).getUint16(1);
  if (version !== 12) throw new Error(tr("设备返回 VIA 0x") + hex(version) + tr("，当前仅验证 0x000C 的格式，已停止查询。"));
  const count = (await query(device, [0x11])).getUint8(1);
  if (!count || count > 32) throw new Error(tr("设备返回的层数异常，已停止查询。"));
  const wanted=currentLayer();
  setupLayers(count,0);
  if (!selected) visit(16);
  $("protocol").textContent = "0x" + hex(version);
  await readKey();
  linked = true;
  if (count===5) {
    layer.value=wanted<5?wanted:1;
    await transfer("read");
  } else message(tr("检测到其他固件，仅支持单键查询。"));
  if (!mapDevice) layer.value=0;
  redraw();
  hint(tr("切换层以查看映射。若要打开 VIA，请先断开本页连接。"));
}

async function discover() {
  if (busy || linked) return;
  const scan = ++revision;
  try {
    const known = (await hid.getDevices()).filter(modelOf);
    if (scan !== revision) return;
    current = known.length === 1 ? known[0] : null;
    if (current && dirty && boardDraftPID && current.productId!==boardDraftPID) current=null;
    if (current) {
      hint(tr("已识别授权接口。确认是 USB 有线连接后，点击「读取 VIA」查询键码。"));
      message(draftNote, Boolean(draftNote)); // Plugged back in.
    }
    else if (known.length > 1) hint(tr("检测到多个已授权接口，请点击「连接键盘」选择本次使用的设备。"));
    else hint(initialHint);
  } catch {
    hint(tr("自动识别不可用，请点击「连接键盘」手动授权。"));
  }
  refresh();
}

// Preview changes are local. The VIA handshake alone never enables writes.
const defaultSettings = {down:40, up:40, socd:false, mode:0, effect:0, level:4, main:13,
  hue:0, sat:255, val:96, speed:135, battery:255, music:false, rfLight:30, rfDeep:10, btLight:15, btDeep:15};
const numeric = fields.filter(k => k !== "socd");
const mainEffects = [
  tr("仅关闭主键灯"),tr("纯色常亮"),tr("字母与功能键"),tr("纵向渐变"),tr("横向渐变"),tr("单色呼吸"),tr("光带 · 饱和度"),tr("光带 · 亮度"),
  tr("风车 · 饱和度"),tr("风车 · 亮度"),tr("螺旋 · 饱和度"),tr("螺旋 · 亮度"),tr("全区渐变"),tr("横向彩虹"),tr("纵向彩虹"),
  tr("彩虹箭纹"),tr("向心彩虹"),tr("双向心彩虹"),tr("风车彩虹"),tr("螺旋彩虹"),tr("双向光束"),tr("彩虹光束"),tr("双风车彩虹"),
  tr("雨滴"),tr("彩色雨滴"),tr("色相呼吸"),tr("色相摆动"),tr("色相波浪"),tr("像素雨"),tr("像素流"),tr("像素分形"),tr("打字热力图"),
  tr("数字雨"),tr("单键点亮"),tr("按键变色"),tr("扩散"),tr("多点扩散"),tr("十字"),tr("多点十字"),tr("星芒"),tr("多点星芒"),
  tr("彩色涟漪"),tr("多点彩色涟漪"),tr("单色涟漪"),tr("多点单色涟漪"),tr("已录制的颜色")
];
const stripEffects = [tr("彩虹流动 · 左"),tr("彩虹流动 · 右"),tr("中心彩虹"),tr("霓虹呼吸"),tr("红色"),tr("橙色"),tr("黄色"),tr("绿色"),tr("青色"),tr("蓝色"),tr("紫色"),tr("白色"),tr("关闭")];
const stripColors = ["#ff2020","#ff7716","#ffdc22","#1deb72","#13dcdf","#4072ff","#cd35f0","#ffffff"];
const stripLEDs = Array.from({length:80}, () => $("strip").appendChild(document.createElement("i")));
const caps = [...document.querySelectorAll(".key")];
const motionPref = matchMedia("(prefers-reduced-motion: reduce)");
let paused = motionPref.matches;
let saved = null;
let settingsDevice = null;
let draft = {...defaultSettings};
let dirty = false;
let pendingProfile = null;
let readFailed = false;
let lastOnMain = null;
const offlineFields = new Set();

for (const [label,start,end] of [[tr("常用与渐变"),0,6],[tr("动态光带"),6,12],[tr("彩虹与光束"),12,23],[tr("雨滴与像素"),23,33],[tr("按键响应"),33,45],[tr("录色"),45,46]]) {
  const group = document.createElement("optgroup");
  group.label = label;
  for (let i=start; i<end; i++) group.append(new Option(mainEffects[i],i));
  $("main").append(group);
}
stripEffects.forEach((name, i) => $("effect").add(new Option(name, i)));
for (const id of sleepFields) {
  const light = id.endsWith("Light");
  for (const value of light ? lightSeconds : deepMinutes) {
    $(id).add(new Option(value === 0 || value === deepOff ? tr("关闭") : value + (light ? tr(" 秒") : tr(" 分钟")), value));
  }
}
const tabs = [...$("sections").children];
for (const tab of tabs) tab.onclick = () => {
  stopInteractions();
  for (const item of tabs) {
    item.setAttribute("aria-pressed", item===tab);
    $(item.getAttribute("aria-controls")).hidden=item!==tab;
  }
  updateAccess();
  redraw();
};

function message(text, error = false) {
  $("message").textContent = text;
  $("message").classList.toggle("error", error);
}

function showDeviceStatus(ready) {
  const status = ready && saved.status;
  const known = ready && saved.battery <= 100;
  const battery = known ? saved.battery + "%" : tr("无读数");
  const old = status && known && !status.fresh;
  const charge = !status ? "—" : !status.plugged ? tr("未插线") :
    status.full ? tr("已插线 · 满电信号") : tr("已插线 · 未见满电信号");
  const age = !status || !known ? "—" : (status.age===254 ? "≥ 254" : status.age) + tr(" 秒");
  if (ready) $("editState").textContent += " · " + (old ? tr("旧电量 ") : tr("电量 ")) + battery;
  $("batteryRead").textContent = ready ? battery + (old ? tr(" · 已过期") : "") : "—";
  $("sampleAge").textContent = age;
  $("chargeStatus").textContent = charge;
  $("systemStatus").textContent = status ? (status.mac ? "Mac" : "Windows") : "—";
  $("lockStatus").textContent = status ? "Mac " + (status.macLock ? tr("开") : tr("关")) +
    " · Win " + (status.winLock ? tr("开") : tr("关")) : "—";
  $("powerSummary").hidden = !ready;
  $("powerSummary").textContent = ready ? tr("上次读取电量 ") + $("batteryRead").textContent +
    (status ? " · " + charge : "") + tr("。仅供参考。") : "";
  $("editState").title = $("powerSummary").textContent;
}

function updateAccess() {
  const ready = studioReady();
  dirty=Boolean((saved ? fields.some(k=>draft[k]!==saved[k]) : offlineFields.size || pendingProfile!==null) ||
    viaDirty() || macroError || repairMacros);
  const canWrite = ready && !busy;
  $("editor").disabled = busy;
  $("variant").disabled = Boolean(current) || busy;
  if (current) {
    $("variant").value = current.productId === 0xe545 ? "cu" : "std";
    if ((pendingProfile && pendingProfile!==current.productId) || (boardDraftPID && boardDraftPID!==current.productId)) {
      forgetSettings();
      message(tr("识别到另一型号，已撤下原来的导入预览。请导入匹配的文件。"),true);
    }
  }
  $("load").disabled = !linked || busy;
  const problem = sleepError(draft);
  $("sleepProblem").textContent = problem;
  $("sleepProblem").hidden = !problem;
  $("message").hidden = Boolean(problem) && !$("message").classList.contains("error");
  $("apply").disabled = !canWrite || !dirty || Boolean(problem||macroError);
  updateViaAccess(ready);
  $("loadText").textContent = ready ? tr("重新读取") : tr("读取配置");
  $("editState").textContent = ready ? (dirty ? tr("待应用") : tr("已同步")) : linked ? tr("仅查询") : dirty ? tr("离线草稿"):tr("离线预览");
  showDeviceStatus(ready);
  $("editState").classList.toggle("dirty", dirty);
  $("musicState").textContent = ready ? (saved.music ? tr("已开启") : tr("未开启")) : tr("需连接");
  $("saveDraft").disabled = Boolean(problem) || busy;
  $("export").disabled = busy || (Boolean(problem) && !liveExport());
  $("export").textContent = liveExport() ? tr("导出参数") : tr("导出草稿参数");
  $("import").disabled = $("importDraft").disabled = busy;
  $("saveDevice").disabled = !canWrite;
  $("source").textContent = ready ? tr("草稿含页面上未应用的改动。键盘参数是上次读取的值。") : tr("草稿来自页面预览。连接并读取后可保存键盘参数。");
  for (const el of document.querySelectorAll(".via")) {
    el.setAttribute("aria-disabled", String(linked || busy));
    el.title = linked ? tr("请先断开键盘连接") : tr("在新标签页打开 VIA");
  }
  $("musicNext").textContent = saved?.music ? tr("下一效果") : tr("开启律动");
  for (const button of document.querySelectorAll(".music button")) {
    button.disabled = !canWrite || dirty || (button.id === "musicOff" && !saved?.music);
  }
  showBoard();
}

function showBoard() {
  const cu = $("variant").value === "cu";
  $("board").classList.toggle("cu", cu);
  $("board").classList.toggle("socd", draft.socd);
  $("cuNote").hidden = !cu;
  $("mainCount").textContent = cu ? "8 LED" : "71 LED";
  $("fileModel").textContent = cu ? "NUT65 CU" : "NUT65";
  for (const button of document.querySelectorAll("[data-model]")) {
    button.setAttribute("aria-pressed",button.dataset.model === $("variant").value);
    button.disabled = $("variant").disabled;
  }
  for (const button of document.querySelectorAll("[data-mode]"))
    button.setAttribute("aria-pressed",Number(button.dataset.mode) === draft.mode);
  $("previewInfo").textContent = cu ? tr("CU 版 · 8 个指示灯位") : tr("主键区 · ") + ($("main").selectedOptions[0]?.text || "RGB");
  const pct = Number($("sample").value);
  const preview = draft.battery !== pct;
  const count = litLEDs(pct);
  const summary = draft.mode === 2 ? (preview ? tr("模拟 ") : tr("电量 ")) + pct + "% · " + count + "/80" :
    draft.mode === 1 ? stripEffects[draft.effect] : tr("RGB 联动");
  $("stripInfo").textContent = work.masterOff ? tr("全局 RGB 已关闭") : saved?.music ? tr("拾音中 · 仅预览常规灯效") : tr("灯带 · ") + summary;
  paint();
}

function setEditor(values) {
  draft = {...values};
  $("main").querySelector("[data-extra]")?.remove();
  if (!mainEffects[draft.main]) {
    const extra = new Option(tr("当前模式 · ") + draft.main, draft.main);
    extra.dataset.extra = "true";
    $("main").add(extra);
  }
  for (const id of numeric) $(id).value = (id === "down" || id === "up") ? draft[id] / 10 : draft[id];
  $("socd").checked = draft.socd;
  $("sample").value = draft.battery <= 100 ? draft.battery : 65;
  edit();
}

function edit() {
  for (const id of numeric) draft[id] = (id === "down" || id === "up")
    ? Math.round(Number($(id).value) * 10) : Number($(id).value);
  draft.socd = $("socd").checked;

  const display = {down:(draft.down/10).toFixed(1)+" ms", up:(draft.up/10).toFixed(1)+" ms",
    level:(draft.level+1)+" / 5", hue:Math.round(draft.hue*360/255)+"°"};
  for (const input of $("editor").querySelectorAll("input[type=range]")) {
    if (!$(input.id+"Out")) continue;
    const pct = Math.round(input.valueAsNumber * 100 / Number(input.max));
    input.style.setProperty("--fill", pct + "%");
    const value = display[input.id] ?? pct + "%";
    $(input.id + "Out").textContent = value;
    input.setAttribute("aria-valuetext", value);
  }
  $("palette").hidden = !draft.main;
  $("hueControl").hidden = (draft.main >= 12 && draft.main <= 19) || [21,22,24,31,32,45].includes(draft.main);
  $("speed").disabled = draft.main < 2 || draft.main === 45;
  $("val").disabled = !draft.main;
  $("stripBrightness").hidden = draft.mode === 0;
  $("effectNote").textContent = draft.main === 45 ? tr("录色图案保存在键盘内，页面无法还原。") :
    reactiveMode() ? tr("点击上方键位模拟触发，实物以键盘响应为准。") : tr("预览模拟光色和运动，实际亮度以键盘为准。");
  $("independent").hidden = draft.mode !== 1;
  $("charge").hidden = draft.mode !== 2;
  $("syncNote").hidden = draft.mode !== 0;
  if (saved) message("");
  updateAccess();
}

function forgetSettings() {
  draftNote="";
  lastOnMain=null;
  settingsDevice=saved=mapDevice=null;
  boardDraftPID=pendingProfile=null;
  offlineFields.clear();
  keepAllMap=keepAllMacros=keepAllEncoders=keepMaster=repairMacros=readFailed=false;
  baseline=blankStore(); work=copyStore(baseline);
  macroFault=macroError="";
  undoStack.length=redoStack.length=0;
  tested.clear();
  for (const key of caps) key.classList.remove("held","tested");
  $("testCount").textContent="0 / 67";
  Macros.render();
  setEditor(defaultSettings);
  message("");
}

function acceptRead(device,received,result,preserve) {
  const fresh=copyStore(result);
  const settings={...received};
  if (preserve) {
    for (const k of pendingProfile ? fields:offlineFields) settings[k]=draft[k];
    for (const [prop,full] of [["map",keepAllMap],["encoders",keepAllEncoders],["macros",keepAllMacros]]) {
      if (prop==="macros" && result.fault) {fresh.macros=work.macros.slice();continue;}
      if (full) fresh[prop]=work[prop].slice();
      else for (const i of deltaIndices(baseline[prop],work[prop])) fresh[prop][i]=work[prop][i];
    }
    if (keepMaster || work.masterOff!==baseline.masterOff) fresh.masterOff=work.masterOff;
    normalizeRollover(fresh,result.version);
  }
  baseline=result;work=fresh;macroFault=result.fault;macroError="";
  pendingProfile=boardDraftPID=null;
  draftNote="";
  keepAllMap=keepAllMacros=keepAllEncoders=keepMaster=repairMacros=readFailed=false;
  offlineFields.clear();
  saved=received;
  settingsDevice=mapDevice=device;
  undoStack.length=redoStack.length=0;
  Macros.render();
  setEditor(settings);
  redraw();
}

async function transfer(action) {
  const device=current;
  if (!linked || !device || (action!=="read" && !studioReady())) return;
  writeStage="";
  message(action==="read"?tr("正在读取键图、宏和设置…"):tr("正在与键盘通信…"));
  try {
    if (action==="read" || action==="apply") {
      const preserve=action==="read" && !mapDevice && !readFailed;
      const {actual,result,rewrote}=action==="apply" ? await Via.apply(device) :
        {actual:await nutRead(device), result:await Via.read(device)};
      if (current!==device || !linked) return;
      acceptRead(device,actual,result,preserve);
      message(macroFault || (work.retiredNKRO && tr("旧版全键无冲控制键已在草稿中设为禁用。")) || (action==="apply" ?
        rewrote ? tr("已写入，键图、宏和设置回读一致。") : tr("已写入，设置回读一致。") :
        dirty ? tr("已读取键盘原值，保留离线草稿。请核对后再应用。") : tr("已读取 5 个键层、32 个宏和设备配置。")),!!macroFault);
    } else {
      const result=await nutMusic(device,action);
      if (current!==device || !linked) return;
      saved=result;setEditor(result);
      message(action==="calibrate"?tr("已发送音乐校准指令。"):tr("已发送音乐控制指令。"));
    }
  } catch (error) {
    if (current!==device) return;
    if (action==="apply" && error instanceof ApplyBlocked && !writeStage) {
      message(tr("尚未写入，草稿已保留。")+error.message,true);
      return;
    }
    if (saved) for (const id of fields) if (saved[id]!==draft[id]) offlineFields.add(id);
    settingsDevice=saved=null;
    readFailed=true;
    message((writeStage ? tr("在「")+writeStage+tr("」阶段中断，可能已有部分改动生效。请先导出草稿，再重新读取核对。"):"")+error.message,true);
  }
}

$("load").onclick=()=>{
  if ((!dirty && !readFailed) || !mapDevice || confirm(tr("重新读取将替换本页草稿。确定继续？"))) run(()=>transfer("read"));
};
$("apply").onclick=()=>applyClick();
for (const button of document.querySelectorAll(".music button")) {
  button.onclick = () => run(() => transfer(button.dataset.action));
}
$("defaults").onclick = () => {
  if (!studioReady()) {offlineFields.add("down");offlineFields.add("up");boardDraftPID=selectedPID();}
  $("down").value = $("up").value = 4;
  edit();
};
$("editor").oninput = e=>{
  const id=e.target.id;
  if (!fields.includes(id) && id!=="sample") return;
  if (!studioReady() && id!=="sample") {offlineFields.add(id);boardDraftPID=selectedPID();}
  if (id==="main") { work.masterOff=false; boardDraftPID=selectedPID(); }
  edit();
};
$("variant").onchange = () => {
  if (dirty || pendingProfile || boardDraftPID) forgetSettings();
  updateAccess();redraw();
};
for (const button of document.querySelectorAll("[data-model]")) button.onclick = () => {
  if ($("variant").disabled || $("variant").value === button.dataset.model) return;
  if (dirty && !confirm(tr("切换型号会放弃当前草稿。确认切换？"))) return;
  $("variant").value = button.dataset.model;
  $("variant").onchange();
  message("");
};
for (const button of document.querySelectorAll("[data-mode]")) button.onclick = () => {
  if (!studioReady()) {offlineFields.add("mode"); boardDraftPID=selectedPID();}
  $("mode").value = button.dataset.mode;
  edit();
};
$("labels").onclick = () => $("labels").setAttribute("aria-pressed", !($("board").classList.toggle("blank")));
$("focus").onclick = () => {
  const big = document.body.classList.toggle("big");
  $("focus").setAttribute("aria-pressed", big);
  $("focus").title = big ? tr("退出放大预览") : tr("放大预览");
  $("focus").setAttribute("aria-label", $("focus").title);
  document.querySelector("#focus use").setAttribute("href", big ? "#i-close" : "#i-fit");
  document.querySelector("header").inert = document.querySelector(".command").inert = document.querySelector(".controls").inert = big;
};
document.addEventListener("keydown", e => {
  if (e.key === "Escape" && document.body.classList.contains("big")) $("focus").click();
});
// Closing or reloading would lose the draft, or cut a write short.
window.addEventListener("beforeunload", e => { if (dirty || (busy && writeStage)) e.preventDefault(); });
