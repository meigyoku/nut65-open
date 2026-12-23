// V4 and every later revision share the same 15 editable fields and backup schema. Device
// telemetry never travels in profiles, and imported keycodes stay literal.
const bundled = JSON.parse($("assets").textContent);
const profileType = "NUT65-Studio/V4";
const selectedPID = () => $("variant").value === "cu" ? 0xe545 : 0xe51a;
function settingsOnly(values) {
  return Object.fromEntries(fields.map(k => [k, values[k]]));
}
function profile(values) {
  const settings = settingsOnly(values);
  checkFields({...settings, socd:Number(settings.socd)});
  return {format:profileType, vendorId:0x342d, productId:selectedPID(), settings};
}
function exactKeys(data, allowed) {
  return data && typeof data === "object" && !Array.isArray(data) &&
    Object.keys(data).length === allowed.length && allowed.every(k => Object.hasOwn(data,k));
}
function readProfile(text) {
  let file;
  try { file = JSON.parse(text); } catch { throw new Error(tr("无法解析文件，请选择有效的 JSON 配置。")); }
  if (!exactKeys(file, ["format","vendorId","productId","settings"]) || file.format !== profileType ||
      file.vendorId !== 0x342d || !models.some(m => m.productId === file.productId))
    throw new Error(tr("请选择本驱动导出的参数配置。请检查型号和文件类型。"));
  if (file.productId !== selectedPID()) throw new Error(tr("配置与当前型号不符，请检查标准版与 CU 版。"));
  const values = file.settings;
  if (!exactKeys(values, fields) || typeof values.socd !== "boolean") throw new Error(tr("配置字段不完整或类型无效。"));
  checkFields({...values,socd:Number(values.socd)});
  return values;
}
function download(name, blob) {
  const a = document.createElement("a");
  const url = URL.createObjectURL(blob);
  a.download = name;
  a.href = url;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 30000);
}
function getAsset(name) {
  const raw = atob(bundled[name]);
  const bytes = Uint8Array.from(raw, c => c.charCodeAt(0));
  return new Blob([bytes],{type:name.endsWith(".pdf") ? "application/pdf" : "application/json"});
}
// Export what the keyboard reported whenever it is known. A draft is never
// called a backup: the button, the file name and the notice all say so.
const liveExport = () => studioReady() && !baseline.fault;
function exportName(fromDevice, extension) {
  const now = new Date();
  const local = new Date(now - now.getTimezoneOffset()*60000).toISOString(); // 2026-12-24T08:30:00.000Z
  const time = local.slice(0,19).replace(/[-:]/g,"").replace("T","-");
  return modelTag() + (fromDevice ? "" : "-draft") + "-" + releaseLabel(baseline.version) + "-" + time + extension;
}
function exported(fromDevice) {
  fileNotice(fromDevice ? dirty ? tr("已导出键盘里的设置，不含未应用的改动。") : tr("已导出键盘里的设置。") :
    studioReady() ? tr("已导出本页草稿，不是键盘里的设置。") : tr("已导出本页草稿，不是键盘里的设置。要备份键盘，请先连接并读取。"));
}
function saveProfile(fromDevice) {
  if (busy || (fromDevice && (!saved || settingsDevice !== current || !linked))) return;
  const file = profile(fromDevice ? saved : draft);
  download(exportName(fromDevice,".params.json"), new Blob([JSON.stringify(file,null,2)+"\n"], {type:"application/json"}));
  exported(fromDevice);
}
function fileNotice(text, error) {
  $("fileMsg").textContent = text;
  $("fileMsg").classList.toggle("error",Boolean(error));
  if (!$("center").open) message(text,error);
}
const fullType="NUT65-Studio/Full-V4";
const productKey=()=>0x342d0000+selectedPID();
const modelTag=()=>selectedPID()===0xe545?"NUT65CU":"NUT65";
function exportLayout(full, fromDevice=false) {
  if (busy || (!fromDevice && (macroError || macroFault)) || (linked&&!mapDevice) ||
      (fromDevice && (!studioReady() || baseline.fault))) return;
  try {
    const data=fromDevice?baseline:work;
    const macros=Macros.decode(Macros.encode(data.macros,MACRO_CAPACITY),SLOT_COUNT);
    let result;
    if (full) {
      result={...profile(fromDevice?saved:draft),format:fullType,map:data.map,encoders:data.encoders,macros,masterOff:data.masterOff};
    } else {
      const layers=Array.from({length:5},(_,i)=>data.map.slice(i*90,(i+1)*90).map(n=>KC.format(n)));
      const encoders=sameArray(data.encoders,stock().encoders) ? [] :
        [Array.from({length:5},(_,i)=>data.encoders.slice(i*2,i*2+2).map(n=>KC.format(n)))];
      if ([...layers.flat(),...encoders.flat(2)].some(t=>/^0x/i.test(t)) &&
          !confirm(tr("包含 VIA 字典外的键码。官方 VIA 可能无法载入这些位置，建议同时保存完整备份。继续导出布局？"))) return;
      result={name:modelTag()+" Custom",vendorProductId:productKey(),macros,layers,encoders};
    }
    download(exportName(fromDevice,full?".studio.json":".layout.json"),new Blob([JSON.stringify(result,null,2)+"\n"],{type:"application/json"}));
    exported(fromDevice);
  } catch(e) { fileNotice(e.message,true); }
}
function parseBundle(text) {
  let obj;
  try { obj=JSON.parse(text); } catch { throw Error(tr("JSON 无法解析。")); }
  const invalid=()=>{throw Error(tr("文件格式或容量不符。请选择本型号的 Studio 备份或 VIA 布局。"));};
  const words=(items,count)=>Array.isArray(items)&&items.length===count&&items.every(validWord);
  if (!obj || typeof obj!=="object" || Array.isArray(obj)) invalid();
  if (obj.format===profileType) return {settings:readProfile(text)};
  let result={};
  if (obj.format===fullType) {
    if (!exactKeys(obj,["format","vendorId","productId","settings","map","encoders","macros","masterOff"]) ||
        !words(obj.map,450) || !words(obj.encoders,10) || typeof obj.masterOff!=="boolean" || !Array.isArray(obj.macros)) invalid();
    const settings=readProfile(JSON.stringify({format:profileType,vendorId:obj.vendorId,productId:obj.productId,settings:obj.settings}));
    result={settings,map:obj.map,encoders:obj.encoders,masterOff:obj.masterOff};
  } else {
    if (obj.format!==undefined || obj.vendorProductId!==productKey() || !Array.isArray(obj.layers) ||
      obj.layers.length!==5 || !obj.layers.every(l=>Array.isArray(l)&&l.length===90)) invalid();
    function value(t) {
      if (typeof t!=="string" || !t.trim() || t.length>180) invalid();
      const n=KC.parse(t);
      if (!validWord(n)) invalid();
      return n;
    }
    result.map=obj.layers.flat().map(value);
    const enc=obj.encoders;
    if (enc!==undefined) {
      if (!Array.isArray(enc) || enc.length>1) invalid();
      if (enc.length) {
        if (!Array.isArray(enc[0]) || enc[0].length!==5 ||
            !enc[0].every(l=>Array.isArray(l)&&l.length===2)) invalid();
        result.encoders=enc[0].flat().map(value);
      }
    }
  }
  if (obj.macros!==undefined) {
    if (!Array.isArray(obj.macros) || obj.macros.length!==SLOT_COUNT ||
        !obj.macros.every(s=>typeof s==="string")) invalid();
    Macros.encode(obj.macros,MACRO_CAPACITY);
    result.macros=obj.macros;
  }
  // Preserve the original bytes offline, until we know the actual target.
  if (mapDevice) normalizeRollover(result,baseline.version);
  return result;
}
async function importProfile(file) {
  if (!file || busy) return;
  const stamp=revision;
  try {
    if (!file.size || file.size>65536) throw Error(tr("文件为空或超过 64 KiB。"));
    const data=parseBundle(await file.text());
    if (stamp!==revision || busy) throw Error(tr("设备状态已改变，请重新导入。"));
    if (linked&&!mapDevice) throw Error(tr("请先读取匹配的定制键盘，或断开后离线编辑。"));
    if (data.macros && macroFault) throw Error(tr("请先处理当前宏区的读取错误。"));
    if (data.map) {
      work.map=data.map.slice();keepAllMap=true;
      if (data.encoders) { work.encoders=data.encoders.slice(); keepAllEncoders=true; }
      if (data.macros) {work.macros=data.macros.slice();keepAllMacros=true;Macros.render();}
      if (data.masterOff!==undefined) {work.masterOff=data.masterOff;keepMaster=true;}
      boardDraftPID=selectedPID();
      undoStack.length=redoStack.length=0;
    }
    if (data.settings) {
      pendingProfile=saved ? null:selectedPID();
      boardDraftPID=selectedPID();
      setEditor({...draft,...data.settings});
    }
    updateAccess();redraw();
    if ($("center").open) $("center").close();
    fileNotice((data.map ? tr("键图") : tr("配置"))+tr("已载入预览，尚未写入键盘。")+(data.retiredNKRO?" "+tr("旧版全键无冲控制键已在草稿中设为禁用。"):""));
  } catch (e) { fileNotice(e.message,true); }
}
$("fullExport").onclick=()=>exportLayout(true,$("useSnapshot").checked);
$("quickBackup").onclick=()=>exportLayout(true,liveExport());
$("layoutExport").onclick=()=>exportLayout(false,$("useSnapshot").checked);
$("backupSource").onchange=()=>updateViaAccess(studioReady());
$("downloads").onclick = () => {
  stopInteractions();
  document.querySelector('[name="snapshot"][value="'+(liveExport() ? "saved":"current")+'"]').checked=true;
  updateViaAccess(studioReady());
  $("fileMsg").textContent = "";
  $("center").showModal();
};
$("closeCenter").onclick = () => $("center").close();
$("center").onclick = e => {
  if (e.target !== $("center")) return;
  const r = $("center").getBoundingClientRect();
  if (e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom) $("center").close();
};
$("importDraft").onclick = $("import").onclick = () => $("fileInput").click();
$("fileInput").onchange = () => {
  const file = $("fileInput").files[0];
  $("fileInput").value = "";
  importProfile(file);
};
$("saveDevice").onclick = () => saveProfile(true);
$("saveDraft").onclick = () => saveProfile(false);
$("export").onclick = () => saveProfile(liveExport());
for (const button of document.querySelectorAll("[data-asset]"))
  button.onclick = () => download(button.dataset.asset, getAsset(button.dataset.asset));
$("help").onclick = () => document.getElementById(chinese ? "manualZh" : "manualEn").click();
for (const a of document.querySelectorAll(".via")) a.onclick = e => {
  if (!linked && !busy) return;
  e.preventDefault();
  fileNotice(tr("请先在本页断开键盘连接，再打开 VIA。"),true);
};
