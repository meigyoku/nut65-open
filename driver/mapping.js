// Matrix addressing is independent of the position of a key on screen.
const layerNames=["Windows","Windows Fn","Mac","Mac Fn",tr("维护")];
const slotOf=key=>Number(key.dataset.row)*15+Number(key.dataset.col);
const physical=new Map(caps.map(key=>[slotOf(key),key]));
const undoStack=[], redoStack=[];
let slot=16, group=tr("常用"), repairMacros=false, captured=false, pendingModifier=null;
let matrixActive=false, matrixJob=null, matrixTimer, browserActive=false;
const tested=new Set();
const tabFor=id=>tabs.find(item=>item.getAttribute("aria-controls")===id);
const viewingMap=()=>!$("keyPane").hidden;
const currentLayer=()=>Number(layer.value);
const currentCode=()=>slot<90 ? work.map[currentLayer()*90+slot] : work.encoders[currentLayer()*2+slot-90];
const physicalLabel=key=>{
  if (!key) return "";
  const name=key.dataset.name;
  if (name==="Shift") return slotOf(key)===45 ? "LShift":"RShift";
  if (name==="Alt") return slotOf(key)===62 ? "LAlt":"RAlt";
  return name;
};
function slotName(i) {
  if (i>=90) return i===90 ? tr("预留逆时针") : tr("预留顺时针");
  const key=physical.get(i);
  return key ? physicalLabel(key) : tr("虚拟位 ")+Math.floor(i/15)+","+i%15;
}
function slotGroup(code) {
  if (code===1) return "inherit";
  if (!code) return "disabled";
  if (code>=0x7e00 && code<=0x7e04) return "comm";
  const {danger,group}=KC.info(code);
  if (danger) return "warning";
  if (group===tr("灯效") || [5,7,8,11,12,13,16,17,18,19,20,21].includes(code-0x7e00)) return "shine";
  if ([tr("层"),tr("宏"),"Apple",tr("键盘"),tr("系统")].includes(group) || code===0x700b) return "sys";
  return "plain";
}
// Use short legends on the layout while keeping full names in the picker.
const compactLegends = {
  0x2a:"Bksp",0x39:"Caps",0x53:"NumLk",0x58:"KP Ent",0x66:"KB Pwr",
  0x82:"LCaps",0x83:"LNum",0x84:"LScr",0x86:"AS/400",0x8a:"Henk",0x8b:"MHenk",
  0x90:"Han/En",0x92:"Lang3",0x93:"Lang4",0x94:"Lang5",0x99:"AltEr",0x9f:"Sep",
  0xa2:"ClrAgn",0xad:"MStop",0xae:"Play",0xbd:tr("亮度+"),0xbe:tr("亮度−"),0xc1:"MCTL",0xc2:"Launch",
  0x700b:"WinLk",0x7c03:"EE Clr",0x7e06:"FnLk",0x7e0a:"Win/Mac",
  0x7e16:"Spot",0x7e18:"Dict",0x7e19:"Focus",0x7e1f:"MCTL"
};
function faceLabel(code,l) {
  if (KC.retiredNKRO(code)) return baseline.version>=10 ? "×" : "NKRO";
  if (code===0x5221 || code===0x5223) return "Fn";
  if (code===0x5224) return tr("维护");
  if (l===2 || l===3) {
    if (code===0xe2 || code===0xe6) return "Opt";
    if (code===0xe3 || code===0xe7) return "Cmd";
  }
  return compactLegends[code] || KC.info(code).label;
}
function inherited(i,l) {
  // Higher layers are momentary. On the maintenance layer the lower
  // layer depends on which Fn is held, so never pretend there is just one.
  if (l===1 || l===3) {
    const via=work.map[(l-1)*90+i];
    if (via!==1) return faceLabel(via,l);
  }
  return "▽";
}
function setupLayers(count=5,which=1) {
  layer.replaceChildren();
  $("layers").replaceChildren();
  for (let l=0;l<count;l++) {
    const name=layerNames[l] || tr("第 ")+l+tr(" 层");
    layer.add(new Option(name,l));
    const b=document.createElement("button");
    b.dataset.layer=l;
    const idx=document.createElement("small");
    idx.textContent=l;
    b.append(idx,name);
    b.onclick=()=>{if(!busy && currentLayer()!==l) {layer.value=l;layer.onchange();}};
    $("layers").append(b);
  }
  layer.value=Math.min(which,count-1);
  layer.hidden=count<=5;
  $("layers").hidden=count>5;
}
const ruler=document.createElement("canvas").getContext("2d");
ruler.font='600 100px "Helvetica Neue",Arial,sans-serif';
const labelWidths=new Map();
function labelWidth(text) {
  if (!labelWidths.has(text)) labelWidths.set(text,ruler.measureText(text).width/100);
  return labelWidths.get(text);
}
// The style sheet sizes a label from --em. Break it in two only where one line would be too small to read.
function setFace(face,label,units) {
  let em=labelWidth(label), lines=[label];
  if ((6.04*units-1.35)/em<1.15)
    for (const {index} of label.matchAll(/(?<=[ _/+,(])(?=.)/g)) {
      const pair=[label.slice(0,index),label.slice(index)], width=Math.max(...pair.map(labelWidth));
      if (width<em) {em=width;lines=pair;}
    }
  face.replaceChildren(lines[0],...lines.slice(1).flatMap(line=>[document.createElement("br"),line]));
  face.style.setProperty("--em",Math.max(em,.5).toFixed(3));
}
function renderBoard() {
  const mapping=viewingMap() || !$("macroPane").hidden, testing=!$("testPane").hidden;
  const legacy=linked && !mapDevice;
  const l=currentLayer();
  $("board").classList.toggle("inspect",mapping);
  $("board").classList.toggle("testing",testing);
  $("stage").classList.toggle("map-view",mapping);
  $("stage").classList.toggle("compact",["inputPane","sleepPane","testPane"].some(id=>!$(id).hidden));
  $("layerBox").hidden=!mapping;
  stripLEDs.forEach((led,i)=>led.classList.toggle("active-bank",mapping && Math.floor(i/16)===l));
  $("mapCaption").hidden=!mapping;
  $("lightCaption").hidden=mapping||testing;
  $("testingCaption").hidden=!testing;
  $("motion").hidden=mapping||testing;
  $("labels").hidden=mapping||testing;
  document.querySelector(".preview-tools .sep").hidden=mapping||testing;
  for (const button of $("layers").children) {
    button.setAttribute("aria-pressed",Number(button.dataset.layer)===l);
    button.disabled=busy;
  }
  for (const key of caps) {
    const i=slotOf(key), name=key.dataset.name;
    const code=work.map[l*90+i];
    const face=key.firstElementChild;
    const alt=key.lastElementChild;
    const readable=mapping && !legacy;
    const info=readable ? KC.info(code):null;
    const label=readable ? code===1 ? inherited(i,l) : code===0 ? "×" : faceLabel(code,l) :
      name==="Space" ? "" : name;
    setFace(face,label,Number(key.style.getPropertyValue("--w")));
    alt.textContent=readable && code!==1 && code!==stock().map[i] && label!==name ? name : "";
    key.dataset.tone=readable ? slotGroup(code) : "plain";
    key.classList.toggle("remapped",readable && code!==baseline.map[l*90+i]);
    const desc=readable ? physicalLabel(key)+" · "+info.label+" · "+info.title+" ("+info.name+") · "+key.dataset.row+","+key.dataset.col :
      name+" · "+key.dataset.row+", "+key.dataset.col;
    key.title=desc;
    key.setAttribute("aria-label",desc);
    key.setAttribute("aria-pressed",i===slot);
  }
}
function inspect() {
  const l=currentLayer(), legacy=linked && !mapDevice;
  const code=currentCode();
  $("position").textContent=slotName(slot);
  if ($("macroAssign")) $("macroAssign").textContent=tr("分配到 ")+slotName(slot);
  $("matrixIndex").value=slot;
  $("coord").textContent=slot<90 ? Math.floor(slot/15)+" / "+slot%15 : "ENC 0";
  $("keySource").textContent=legacy ? tr("单键只读") : releaseLabel(baseline.version)+" · "+(studioReady() ? tr("键盘配置") : tr("离线草稿"));
  $("fnNote").hidden=legacy || (l!==3 && code!==0x7e06);
  if (!$("fnNote").hidden) {
    const state=studioReady() && saved.status;
    $("fnNote").textContent=baseline.version===4 ?
      tr("此设备共用 Fn Lock。开启后 Mac 主层数字行输出系统功能，Mac Fn 层默认仍为 F1–F12。") :
      (state ? tr("上次读取时 Mac Fn Lock 已")+(state.macLock?tr("开启"):tr("关闭"))+tr("。") : "") +
      tr("Fn + 右 Alt 分别记忆两套系统的锁定状态。Mac 主层默认保留数字，锁定后 Mac Fn 数字行中仍为默认值的键输出 F1–F12，自定义键优先。默认 Fn + 6 在无线下输出 F6。");
  }
  if (legacy) {
    $("binding").textContent=tr("只读");
    $("token").textContent="VIA";
    $("bindingDesc").textContent=tr("当前设备尚未载入匹配的定制键图。点选实体位置可查询单键。");
    $("routeNote").hidden=true;
    return;
  }
  const info=KC.info(code);
  $("binding").textContent=code===1 ? tr("继承 · ")+inherited(slot,l) :
    l===2 && [0xe2,0xe6,0xe3,0xe7].includes(code) ? faceLabel(code,l) : info.label;
  $("bindingDesc").textContent=baseline.version>=9 && [0x7e09,0x7e0e,0x7e0f,0x7e1d].includes(code)
    ? tr("此工厂测试键在 Open 中无操作。") : info.title;
  if (baseline.version>=5 && l===3 && slot>=1 && slot<=12) {
    $("bindingDesc").textContent += code===stock().map[270+slot] ?
      tr("。锁定时输出 F")+slot+tr("。") : tr("。此键使用自定义映射，Fn Lock 不覆盖。");
  }
  if (baseline.version>=12 && l<=1 && slot>=1 && slot<=12) {
    $("bindingDesc").textContent += code===stock().map[90*l+slot] ?
      (l===0 ? tr("。Windows Fn Lock 开启时输出 F")+slot+tr("。") : tr("。Windows Fn Lock 开启时输出对应的应用或媒体键。")) :
      tr("。此键使用自定义映射，Windows Fn Lock 不覆盖。");
  }
  $("code").textContent="0x"+hex(code);
  $("token").textContent=info.name;
  const note=routeWarning(l,slot);
  $("routeNote").textContent=note || (info.danger ? tr("此功能有特殊操作，请先确认用途。") : "");
  $("routeNote").hidden=!$("routeNote").textContent;
  $("inherit").disabled=code===1;
  $("disableKey").disabled=code===0;
  $("resetKey").disabled=code===(slot<90?stock().map[l*90+slot]:stock().encoders[l*2+slot-90]);
  if (Number($("copySource").value)===l || $("copySource").dataset.target!==String(l)) {
    $("copySource").dataset.target=String(l);
    $("copySource").value=l===1?"3":l===3?"1":l===0?"2":"0";
  }
  for(const opt of $("copySource").options) opt.disabled=+opt.value===l;
  for (const b of $("choices").children) if (b.dataset.code)
    b.setAttribute("aria-pressed",Number(b.dataset.code)===code);
}
function routeWarning(l,i) {
  if ((l===0 || l===2) && i===71) return tr("这是默认 Fn 入口。改动前请先保留一个能进入对应 Fn 层的键。");
  if (((l===1 || l===3) && i===57) || (l===4 && i===0))
    return tr("这里是 Fn + 右 Shift + Esc 刷机路径的一部分，改动可能使原组合键失效。");
  return "";
}
function redraw() {
  renderBoard();
  inspect();
  $("undo").disabled=!undoStack.length || busy;
  $("redo").disabled=!redoStack.length || busy;
}
function visit(i) {
  slot=i;
  if (physical.has(i)) selectKey(physical.get(i));
  else {selected?.setAttribute("aria-pressed","false");selected=null;}
  redraw();
}
function replaceKeys(next,nextEnc=work.encoders) {
  if (busy || (linked&&!mapDevice) || (sameArray(next,work.map) && sameArray(nextEnc,work.encoders))) return;
  undoStack.push({map:work.map,encoders:work.encoders});
  if (undoStack.length>100) undoStack.shift();
  redoStack.length=0;
  work.map=next;work.encoders=nextEnc;
  boardDraftPID=selectedPID();
  message("");
  updateAccess();
  redraw();
}
function travel(from,to) {
  if (!from.length || busy || (linked&&!mapDevice)) return;
  to.push({map:work.map,encoders:work.encoders});
  Object.assign(work,from.pop());
  updateAccess();redraw();
}
function assign(code) {
  if (!validWord(code) || KC.retiredNKRO(code) || busy || (linked&&!mapDevice)) return;
  const l=currentLayer();
  if (slot>=90) {
    const next=[...work.encoders];
    next[l*2+slot-90]=code;
    replaceKeys(work.map,next);
  } else {
    const next=[...work.map];
    next[l*90+slot]=code;
    replaceKeys(next);
    if ($("advance").checked && selected) visit(slotOf(caps[(caps.indexOf(selected)+1)%caps.length]));
  }
  $("choiceHelp").textContent=tr("已预览 ")+KC.info(code).name+tr("，应用后生效。");
}
function assignMacro(index) {
  tabFor("keyPane").click();
  chooseGroup(tr("宏"));
  if (Number.isInteger(index) && index>=0 && index<32) assign(0x7700+index);
}
const favorites = [0x7e00,0x7e01,0x7e02,0x7e03,0x7e04,0x7e05,0x7e0a,0x7e0b,
  0x7e08,0x7e0c,0x7e0d,0x7e07,0x700b,0x7e06,0x5221,0x5223,0x5224,
  0x7e16,0x7e17,0x7e18,0x7e19,0x7e1e,0x7e1f];
function chooseGroup(name) {
  $("keySearch").value="";
  group=name;
  showChoices();
}
// Match e.g. "Scroll Lock", "scrolllock" and KC_SCROLL_LOCK as well as Chinese descriptions.
const searchText = value=>value.toLowerCase().replace(/[\s_]/g,"");
// Factory test codes remain decodable for legacy backups.
const available = () => KC.items.filter(it => baseline.version<9 || ![0x7e09,0x7e0e,0x7e0f,0x7e1d].includes(it.code));
const keyIndex = () => available().map(item=>({
  item,
  terms:[item.label,item.name,item.title,KC.format(item.code),"0x"+hex(item.code),
    ...(item.aliases||"").split(" ")].map(searchText)
}));
function showChoices() {
  const q=$("keySearch").value.trim().toLowerCase();
  $("choiceHelp").textContent=tr("悬停查看说明，点击分配到当前键位。");
  for(const b of $("groups").children) b.setAttribute("aria-pressed",!q&&group===b.dataset.group);
  const any=!q&&group==="Any";
  $("anyBox").hidden=!any;
  $("choices").hidden=any;
  $("choices").replaceChildren();
  if (any) { previewAny(); return; }
  const term=searchText(q);
  const matches=q ? keyIndex().filter(({item,terms})=>term ? terms.some(t=>t.includes(term)) : item.label===q)
    .sort((a,b)=>Number(b.terms.includes(term))-Number(a.terms.includes(term))).map(e=>e.item) :
    group===tr("常用") ? favorites.map(c=>KC.info(c)) : available().filter(it=>it.group===group);
  const fragment=document.createDocumentFragment();
  for(const item of matches) {
    const b=document.createElement("button");
    b.dataset.code=item.code;
    b.dataset.tone=slotGroup(item.code);
    b.setAttribute("aria-pressed",item.code===currentCode());
    b.textContent=item.label;
    b.classList.toggle("long-name",item.label.length>8);
    b.title=item.name+" · "+item.title;
    b.onfocus=b.onmouseenter=()=>{$("choiceHelp").textContent=b.title;};
    b.onclick=()=>assign(item.code);
    fragment.append(b);
  }
  if (!matches.length) {
    const b=document.createElement("button");
    b.className="text-btn";
    b.textContent=tr("没有匹配项，转到 Any 键码");
    b.onclick=()=>{$("any").value=$("keySearch").value;chooseGroup("Any");};
    fragment.append(b);
  }
  $("choices").append(fragment);
  $("choices").scrollTop=0;
}
function previewAny() {
  let code=null;
  const val=$("any").value.trim();
  try {
    if (!val) { $("anyHelp").textContent=tr("输入 QMK 表达式或 16 位十六进制键码。"); return null; }
    if (val.length>180) throw Error(tr("表达式过长。"));
    const parsed=KC.parse(val);
    if (KC.retiredNKRO(parsed)) throw Error(tr("此旧键码已停用，请选择其他按键。"));
    code=parsed;
    const info=KC.info(code);
    $("anyHelp").textContent="0x"+hex(code)+" · "+info.title;
  } catch(e) { $("anyHelp").textContent=e.message; }
  finally { $("useAny").disabled=code===null; }
  return code;
}
function captureMode(active) {
  captured=active;
  pendingModifier=null;
  $("capture").setAttribute("aria-pressed",active);
  $("capture").lastChild.textContent=active ? tr("请按键…"):tr("按键录入");
  if (active) $("capture").focus();
}
function setupComposer() {
  for (const item of KC.items.filter(it=>it.code>=4 && it.code<=255)) {
    $("chordKey").add(new Option(item.label+" · "+item.name,item.code));
  }
  $("chordKey").value="6";
  layerNames.forEach((name,i)=>$("chordLayer").add(new Option(name,i)));
  $("chordLayer").value=1;
  function compose() {
    const mode=$("chordType").value;
    const useLayer=mode==="LT" || mode==="LM";
    const useKey=mode!=="LM" && mode!=="OSM";
    const mods=document.querySelector(".chord-mods");
    $("chordKey").parentElement.hidden=!useKey;
    $("chordLayer").parentElement.hidden=!useLayer;
    mods.hidden=mode==="LT";
    const list=[...mods.querySelectorAll("input:checked")].map(m=>$("chordSide").value+m.value);
    const on=list.map(m=>"MOD_"+m).join(" | ");
    const key=KC.info(Number($("chordKey").value)).name;
    const l=$("chordLayer").value;
    const expr={LT:"LT("+l+","+key+")",MT:"MT("+on+","+key+")",LM:"LM("+l+","+on+")",
      OSM:"OSM("+on+")",combo:list.reduceRight((inside,m)=>m+"("+inside+")",key)};
    $("any").value=expr[mode];
    previewAny();
  }
  $("composer").onchange=compose;
  $("composer").ontoggle=()=>{if ($("composer").open) compose();};
}
function setupPicker() {
  setupComposer();
  for(const name of [tr("常用"),tr("基础"),tr("功能"),tr("键盘"),tr("媒体"),tr("鼠标"),tr("层"),tr("组合"),tr("宏"),"Apple",tr("灯效"),tr("系统"),"Any"]) {
    const b=document.createElement("button");
    b.dataset.group=name;
    b.textContent=name;
    b.onclick=()=>chooseGroup(name);
    $("groups").append(b);
  }
  for (let i=0;i<92;i++) $("matrixIndex").add(new Option((i<90&&!physical.has(i)?"· ":"")+slotName(i),i));
  layerNames.forEach((name,i)=>$("copySource").add(new Option(name,i)));
  $("matrixIndex").onchange=()=>visit(+$("matrixIndex").value);
  $("keySearch").oninput=showChoices;
  $("any").oninput=previewAny;
  $("any").onkeydown=e=>{if (e.key==="Enter") {e.preventDefault();$("useAny").click();}};
  $("useAny").onclick=()=>{const code=previewAny(); if (code!==null) assign(code);};
  for(const b of document.querySelectorAll(".examples button")) b.onclick=()=>{$("any").value=b.textContent;previewAny();};
  $("undo").onclick=()=>travel(undoStack,redoStack);
  $("redo").onclick=()=>travel(redoStack,undoStack);
  $("resetKey").onclick=()=>assign(slot<90?stock().map[currentLayer()*90+slot]:stock().encoders[currentLayer()*2+slot-90]);
  $("disableKey").onclick=()=>assign(0);
  $("inherit").onclick=()=>assign(1);
  $("stockKeys").onclick=()=>{
    if (confirm(tr("将五个键层和预留编码器恢复为 ")+releaseLabel(baseline.version)+tr(" 默认草稿？不会清除宏和其他设置。")))
      replaceKeys([...stock().map],[...stock().encoders]);
  };
  $("copyLayer").onclick=()=>{
    const l=currentLayer(), source=Number($("copySource").value);
    if (!confirm(tr("用 ")+layerNames[source]+tr(" 的键图替换 ")+layerNames[l]+tr(" 的草稿？"))) return;
    const next=[...work.map];
    next.splice(l*90,90,...work.map.slice(source*90,source*90+90));
    replaceKeys(next);
  };
  $("resetLayer").onclick=()=>{
    const l=currentLayer();
    const next=[...work.map];
    next.splice(l*90,90,...stock().map.slice(l*90,l*90+90));
    replaceKeys(next);
  };
  $("capture").onclick=()=>captureMode(!captured);
  $("capture").onblur=()=>captureMode(false);
  $("capture").onkeydown=e=>{
    if (!captured || busy || !viewingMap()) return;
    e.preventDefault(); e.stopPropagation();
    if (e.repeat) return;
    const code=KC.fromEvent(e);
    if (e.code==="Escape") {captureMode(false);return;}
    if (code===null) { $("choiceHelp").textContent=tr("未识别该键，请用键库或 Any 输入。"); return; }
    if (code>=224 && code<=231) {pendingModifier=code;return;}
    const mods=(e.ctrlKey?1:0)|(e.shiftKey?2:0)|(e.altKey?4:0)|(e.metaKey?8:0)|
       (pendingModifier>=228?16:0);
    captureMode(false);
    assign(code|(mods<<8));
  };
  $("capture").onkeyup=e=>{
    if (captured && pendingModifier!==null && KC.fromEvent(e)===pendingModifier) {
      const code=pendingModifier;
      captureMode(false);
      assign(code);
    }
  };
  layer.onchange=()=>{
    if (busy) return;
    if (!selected) visit(16);
    redraw();
    if (linked && !mapDevice) run(readKey);
  };
  showChoices();
}

function routePreview() {
  const positions=deltaIndices(baseline.map,work.map);
  const macros=deltaIndices(baseline.macros,work.macros);
  const warnings=new Set();
  const lines=[];
  if (positions.some(i=>i>=271 && i<=282))
    warnings.add(tr("本次将覆盖列表中的 Mac Fn 数字行键位。导入的键码会原样写入，请核对。"));
  for (const [l,c] of [[0,0x5221],[2,0x5223],[1,0x5224],[3,0x5224],[4,0x7c00]]) {
    const present=map=>[...physical.keys()].some(i=>map[l*90+i]===c);
    if (present(baseline.map) && !present(work.map))
      warnings.add(layerNames[l]+tr(" 层最后一个 ")+KC.format(c)+tr(" 将被移除，请确认还有其他入口。"));
  }
  for (const i of positions) {
    const l=Math.floor(i/90), k=i%90;
    const info=KC.info(work.map[i]);
    const note=routeWarning(l,k);
    if (note) warnings.add(note);
    if (info.danger) warnings.add(info.title);
    lines.push(layerNames[l]+" · "+slotName(k)+"　"+KC.info(baseline.map[i]).label+" → "+info.label+" ("+info.name+")");
  }
  for(const i of deltaIndices(baseline.encoders,work.encoders))
    lines.push(layerNames[i>>1]+" · "+slotName(90+(i%2))+" → "+KC.info(work.encoders[i]).name);
  for(const i of macros) {
    lines.push(tr("宏 M")+i+(work.macros[i]?tr(" · 更新内容"):tr(" · 清空内容")));
    for (const title of Macros.risks(work.macros[i])) warnings.add("M"+i+" · "+title);
  }
  if (repairMacros) warnings.add(tr("本次写入将替换原始宏区。"));
  if ((macros.length||repairMacros) && Macros.unbalanced(work.macros)) warnings.add(tr("宏中有未配对的按下或松开动作，可能持续按住按键。"));
  if (work.masterOff!==baseline.masterOff) lines.push(tr("全局 RGB · ")+(work.masterOff?tr("关闭"):tr("开启")));
  const count=fields.filter(k=>saved[k]!==draft[k]).length;
  if (count) lines.push(tr("另有 ")+count+tr(" 项驱动参数将一同保存。"));
  $("reviewSummary").textContent=(selectedPID()===0xe545?"NUT65 CU":tr("NUT65 标准版"))+" "+releaseLabel(baseline.version)+" · "+positions.length+tr(" 个键位，")+macros.length+tr(" 个宏");
  $("reviewList").replaceChildren(...lines.map(line=>{const li=document.createElement("li");li.textContent=line;return li;}));
  $("reviewWarning").hidden=!warnings.size;
  $("reviewWarning").textContent=[...warnings].join(" ");
  $("review").showModal();
}
function applyClick() {
  if ($("apply").disabled) return;
  if (viaDirty()||repairMacros) routePreview();
  else run(()=>transfer("apply"));
}
function stopMatrix() {
  matrixActive=false;
  clearTimeout(matrixTimer);
  $("matrixStart").textContent=tr("开始测试");
  for(const key of caps) key.classList.remove("held");
  $("simultaneous").textContent="";
  $("testingCaption").textContent=tr("点按键盘，逐一检查 67 个物理位置");
}
function markTests(held) {
  for(const key of caps) {
    const i=slotOf(key);
    if (held.has(i)) tested.add(i);
    key.classList.toggle("held",held.has(i));
    key.classList.toggle("tested",tested.has(i));
  }
  $("testCount").textContent=tested.size+" / 67";
  $("simultaneous").textContent=tr("同时按下 ")+held.size;
}
function stopBrowser() {
  browserActive=false;
  $("browserTest").setAttribute("aria-pressed","false");
  $("browserTest").textContent=tr("聚焦此处测试系统键值");
  if (!matrixActive) markTests(new Set());
}
function stopInteractions() {
  stopMatrix();stopBrowser();captureMode(false);Macros.stop();
}
async function pollMatrix() {
  if (!matrixActive || busy || !studioReady() || document.hidden || $("testPane").hidden) return stopMatrix();
  if (matrixJob) return;
  const device=current;
  try {
    matrixJob=Via.matrix(device);
    const rows=await matrixJob;
    if (!matrixActive || current!==device) return;
    markTests(new Set([...physical.keys()].filter(i=>rows[Math.floor(i/15)]&(1<<(i%15)))));
  } catch(e) {
    stopMatrix();
    message(tr("矩阵测试已停止。")+e.message,true);
  } finally {
    matrixJob=null;
    if (matrixActive) matrixTimer=setTimeout(pollMatrix,20);
  }
}
const radioPrompt=$("radioMessage").textContent;
function setupTests() {
  $("readRadio").onclick=()=>run(async()=>{
    const device=current;
    $("radioResult").hidden=true;
    $("radioMessage").classList.remove("error");
    $("radioMessage").textContent=tr("正在读取…");
    try {
      const data=await readRadioSnapshot(device);
      if (device!==current || !studioReady()) return;
      $("radioChannel").textContent=data.channel;
      $("radioLink").textContent=data.link;
      $("radioStatus").textContent=data.status;
      $("radioQueue").textContent=data.queued;
      $("radioCounters").querySelectorAll("dd").forEach((el,i)=>el.textContent=data.counters[i]);
      $("radioMessage").textContent=tr("上次读取 · ")+new Date().toLocaleTimeString(chinese?"zh-CN":"en",{hour12:false});
      $("radioResult").hidden=false;
    } catch(e) {
      if (device!==current) return;
      $("radioMessage").textContent=e.message;
      $("radioMessage").classList.add("error");
    }
  });
  $("matrixStart").onclick=()=>{
    if (matrixActive) return stopMatrix();
    if (!studioReady() || busy) return;
    stopBrowser();
    matrixActive=true;
    $("matrixStart").textContent=tr("停止测试");
    $("testingCaption").textContent=tr("正在读取矩阵 · 当前页面失焦时自动停止");
    pollMatrix();
  };
  $("clearTest").onclick=()=>{ tested.clear();markTests(new Set());$("browserResult").textContent=tr("已清空高亮。"); };
  $("browserTest").onclick=()=>{
    if (browserActive) return stopBrowser();
    stopMatrix();
    browserActive=true;
    $("browserTest").textContent=tr("按键测试中 · Esc 退出");
    $("browserTest").setAttribute("aria-pressed","true");
    $("browserTest").focus();
  };
  $("browserTest").onblur=stopBrowser;
  $("browserTest").onkeydown=e=>{
    if (!browserActive) return;
    e.preventDefault();e.stopPropagation();
    if (e.code==="Escape") return stopBrowser();
    if (e.repeat) return;
    const code=KC.fromEvent(e);
    $("browserResult").textContent=e.code+" · "+(code===null ? tr("系统键") : KC.info(code).name);
    const start=currentLayer()===2 || currentLayer()===3 ? 180:0;
    markTests(new Set([...physical.keys()].filter(i=>work.map[start+i]===code)));
  };
  $("browserTest").onkeyup=e=>{if (browserActive) {e.preventDefault();markTests(new Set());}};
  $("identify").onclick=()=>run(async()=>{
    try {await Via.identify(current);message(tr("已发送三次灯光提示。"));}
    catch(e) {message(e.message,true);}
  });
  $("resetDevice").onclick=()=>{
    if(!studioReady() || busy || !confirm(tr("重置会清除键位、宏、设置和录色图案。完整备份不含录色图案。确认已备份并继续？"))) return;
    if(prompt(tr("请输入 RESET 确认清除当前键盘的设置。"))!=="RESET") return;
    run(async()=>{
      try {
        await Via.factoryReset(current);
        await new Promise(resolve=>setTimeout(resolve,600));
        if (!linked) return;
        await transfer("read");
        if (studioReady()) {
          const reset=sameArray(baseline.map,stock().map) && !baseline.fault && !baseline.macros.some(Boolean);
          message(reset?tr("重置后已核实默认键图和空宏区，请核对其他设置。"):tr("重置后读到非默认配置，请核对。"),!reset);
        }
      } catch(e) {
        await release(true);
        message(tr("重置可能导致键盘重连，请重新读取核对。")+e.message,true);
      }
    });
  };
  window.addEventListener("blur",stopInteractions);
  document.addEventListener("visibilitychange",()=>{if (document.hidden) stopInteractions();});
}
function updateViaAccess(ready) {
  const legacy=linked && !mapDevice;
  const diagnostics=ready && firmwareVersion>=11;
  $("radioDiag").hidden=!diagnostics;
  $("readRadio").disabled=!diagnostics || busy;
  if (!diagnostics) {
    $("radioResult").hidden=true;
    $("radioMessage").textContent=radioPrompt;
    $("radioMessage").classList.remove("error");
  }
  $("matrixStart").disabled=$("identify").disabled=$("resetDevice").disabled=!ready || busy;
  $("keyPane").inert=legacy || busy;
  $("keyPane").classList.toggle("legacy",legacy);
  $("macroNotice").hidden=!macroFault || $("macroPane").hidden;
  $("macroWarning").textContent=macroFault;
  $("repair").textContent=work.macros.some(Boolean)?tr("用保留的草稿修复"):tr("在草稿中清空并修复");
  $("macroPane").inert=legacy || Boolean(macroFault) || busy;
  $("rawMacros").disabled=busy || !baseline.raw;
  $("identity").textContent=ready ? hex(firmwareID(selectedPID(),firmwareVersion)) : "—";
  $("uptime").textContent=ready ? Math.floor(baseline.uptime/60000)+tr(" 分 ")+Math.floor(baseline.uptime/1000)%60+tr(" 秒") : "—";
  $("master").checked=!work.masterOff;
  $("allOff").hidden=!work.masterOff;
  $("useSnapshot").disabled=!ready || busy || !!baseline.fault;
  if ($("useSnapshot").disabled) document.querySelector('[name="snapshot"][value="current"]').checked=true;
  $("quickBackup").textContent=liveExport() ? tr("完整备份"):tr("导出草稿");
  $("fullExport").textContent=$("useSnapshot").checked ? tr("完整备份"):tr("导出完整草稿");
  for(const id of ["fullExport","layoutExport","quickBackup"]) {
    const live=id==="quickBackup" ? liveExport() : $("useSnapshot").checked;
    $(id).disabled=busy || legacy || (!live && (!!macroError || !!macroFault ||
      (id!=="layoutExport" && !!sleepError(draft))));
  }
  $("resetLayer").disabled=legacy||busy;
  $("undo").disabled=legacy||busy||!undoStack.length;
  $("redo").disabled=legacy||busy||!redoStack.length;
  for(const b of $("layers").children) b.disabled=busy;
}
function initMapping() {
  setupLayers();
  setupPicker();
  setupTests();
  visit(16);
  $("master").onchange=()=>{
    if (!$("master").checked) lastOnMain=draft.main;
    work.masterOff=!$("master").checked;
    if (!work.masterOff && !draft.main && baseline.masterOff) {
      $("main").value=lastOnMain ?? defaultSettings.main;
      edit();
    }
    boardDraftPID=selectedPID();
    updateAccess();
  };
  $("rawMacros").onclick=()=>download("NUT65-macro-region.bin",new Blob([baseline.raw]));
  $("repair").onclick=()=>{
    if(!confirm(tr("用当前宏草稿替换无法解析的宏区？点击应用后才会写入。"))) return;
    repairMacros=true;macroFault="";
    Macros.render();updateAccess();
  };
  $("cancelReview").onclick=$("closeReview").onclick=()=>$("review").close();
  $("confirmApply").onclick=()=>{
    $("review").close();
    if (!$("apply").disabled) run(()=>transfer("apply"));
  };
  Macros.init();
  tabFor("keyPane").click();
}
