let elapsed = 0;
let frameTime = 0;
function litLEDs(percent) { return Math.round(80 * percent / 100); }
const hits = [];
const tau = Math.PI * 2;
const fract = n => n - Math.floor(n);
const clamp = n => Math.max(0, Math.min(1,n));
const reactiveMode = () => draft.main === 31 || (draft.main >= 33 && draft.main <= 44);
function rgbAt(x,y,mod = false) {
  const m = draft.main;
  if (!m || m === 45 || !draft.val) return "transparent";
  const phase = elapsed * (.025 + draft.speed / 1090);
  const u = x - .5, v = (y - .5) / 3, angle = Math.atan2(v,u) / tau, radius = Math.hypot(u,v);
  const seed = fract(Math.sin(x*823 + y*139 + .123)*2577);
  let hue = draft.hue * 360 / 255, sat = draft.sat / 255, intensity = draft.val / 160;
  const pulse = t => .5 + .5 * Math.cos(t*tau);
  const rainbow = t => {hue += t * 360;};
  if (m === 2 && mod) hue += draft.speed;
  if (m === 3 || m === 4) hue += (m === 3 ? y : x) * draft.speed;
  if (m === 5) intensity *= .015 + .985*pulse(phase*1.5);
  if (m >= 6 && m <= 11) {
    const t = (m < 8 ? x : m < 10 ? angle*2 : radius*2 + angle) - phase;
    if (m%2) intensity *= .03 + .97 * pulse(t)**4;
    else sat *= pulse(t);
  }
  if (m >= 12 && m <= 19) {
    const positions = [0,x,y,x + Math.abs(v),radius*2,Math.hypot(Math.abs(u)-.25,v)*3,angle,angle+radius*2];
    rainbow(positions[m-12] - phase);
  }
  if (m === 20 || m === 21) {
    const dot = (u*Math.cos(tau*phase) + v*Math.sin(tau*phase));
    if (m === 20) intensity *= clamp(1 - Math.abs(dot)*7);
    else rainbow(dot*1.8);
  }
  if (m === 22) rainbow(Math.atan2(v,Math.abs(u)-.25)/tau - phase);
  if (m === 23 || m === 24) {
    const t = phase*2 + seed;
    const color = fract(seed * 313 + Math.floor(t)*.618);
    hue += (m === 23 ? 75 : 360) * color;
    intensity *= .04 + .96*Math.sin(t*Math.PI)**2;
  }
  if (m === 25) hue += 75*pulse(phase);
  if (m === 26) hue += 65*Math.sin(tau*phase);
  if (m === 27) hue += 115*pulse(x-phase);
  if (m === 28 || m === 32) {
    const rain = fract(x*101.47);
    const offset = fract(phase*3 + rain - .75*y);
    intensity *= (1-offset)**(m===32 ? 5 : 9);
    hue = m === 32 ? 143 : rain*360;
  }
  if (m === 29 || m === 30) {
    const t = (m===29 ? x : Math.abs(u)) - phase + y*3.17;
    intensity *= pulse(t*4)**4;
    hue += Math.floor(t*4)*71;
  }
  if (reactiveMode()) {
    const multi = m===31 || m>=36 && m%2===0;
    const taps = hits.length && elapsed-hits[0].time<3 ? hits : [{x:.5,y:.5,time:elapsed - (elapsed % 1.8)}];
    let value = 0;
    for (const hit of multi ? taps : taps.slice(0,1)) {
      const age = (elapsed - hit.time)*(.4+draft.speed/170);
      const dx = Math.abs(x-hit.x), dy = Math.abs(y-hit.y)/3;
      const d = Math.hypot(dx,dy);
      let glow = clamp(1-age*.72);
      if (m<=34) glow *= d < .05 ? 1 : 0;
      else if (m<=36) glow *= clamp(1-3*d);
      else if (m<=40) glow *= clamp(1 - Math.min(dx,dy)*17) * (m<=38 ? 1 : clamp(1-d*2));
      else glow *= clamp(1 - Math.abs(d-age*.52)*11);
      value = Math.max(value,glow);
    }
    intensity *= value;
    if (m===31) hue = 210 - value*210;
    else if ([34,41,42].includes(m)) hue += 310*value;
  }
  if (intensity < .001) return "transparent";
  return "hsla(" + Math.round(hue) + "," + Math.round(sat*100) + "%," + Math.round(100 - 46*sat) + "%," + Math.sqrt(intensity).toFixed(3) + ")";
}
function stripColor(i) {
  if (!draft.mode) return rgbAt(i/79, 1);
  if (draft.mode === 2) {
    const percent = Number($("sample").value);
    return i >= litLEDs(percent) ? "transparent" : percent < 25 ? "#ff2727" : "#2df396";
  }
  const id = draft.effect;
  if (id >= 4) return stripColors[id-4] || "transparent";
  if (id === 3) {
    const pulse = elapsed / 2;
    return "hsl(" + Math.floor(pulse) * 45 + " 95% " + Math.round(Math.abs(Math.sin(Math.PI * pulse)) * 54) + "%)";
  }
  const position = id === 0 ? 79 - i : id === 1 ? i : Math.abs(40 - i) * 1.5;
  return "hsl(" + Math.round((elapsed * 200 + position * 8) * 360 / 255) + " 100% 57%)";
}

function paint() {
  $("board").classList.toggle("no-rgb",work.masterOff);
  if (viewingMap() || !$("macroPane").hidden || !$("testPane").hidden) return;
  const cu = $("variant").value === "cu";
  for (const key of caps) {
    key.style.setProperty("--lamp", cu ? "transparent" : rgbAt(key.x, key.y, key.classList.contains("wide")));
  }
  $("strip").style.opacity = draft.mode === 0 ? 1 : Math.sqrt([8,17,30,42,55][draft.level] / 55);
  const colors = stripLEDs.map((led,i) => {
    const color = stripColor(i);
    led.style.setProperty("--led",color);
    return color;
  });
  const gradient = colors => "linear-gradient(90deg," + colors.join(",") + ")";
  $("ribbon").style.background = gradient(colors);
  $("swatch").style.background = draft.main && draft.main!==45 ?
    gradient(Array.from({length:9},(_,i) => rgbAt(i/8,.5))) : "#3b4051";
}

let frame;
function animate(now) {
  const moving = (draft.main >= 5 && draft.main < 45 && draft.val > 0) ||
    (draft.mode === 1 && draft.effect <= 3);
  if (moving && !viewingMap() && $("macroPane").hidden && $("testPane").hidden && now - frameTime >= 50 && !document.hidden && !$("center").open) {
    elapsed += Math.min(100, now - frameTime) / 1000;
    frameTime = now;
    paint();
  }
  frame = requestAnimationFrame(animate);
}
function setMotion(stop) {
  paused = stop;
  cancelAnimationFrame(frame);
  if (!paused) frame = requestAnimationFrame(animate);
  $("motion").classList.toggle("paused", paused);
  $("motion").title = paused ? tr("继续灯效") : tr("暂停灯效");
  $("motion").setAttribute("aria-label", $("motion").title);
}
$("motion").onclick = () => setMotion(!paused);
motionPref.onchange = event => setMotion(event.matches);
for (let i=0; i<58; i++) {
  const bar = $("wave").appendChild(document.createElement("i"));
  bar.style.height = 5 + 62 * (.52 + .48*Math.cos(i*.37)) * (.35 + .65*Math.sin(i*21.02)**2) + "%";
}
initMapping();
setEditor(defaultSettings);
setMotion(paused);

if (hid) {
  connect.onclick=()=>{
    if (linked && dirty && !confirm(tr("断开连接将放弃未应用的草稿。确认断开？"))) return;
    run(connectBoard);
  };

  hid.addEventListener("connect", event => { if (modelOf(event.device)) discover(); });
  hid.addEventListener("disconnect", async event => {
    if (event.device !== current) {
      if (!current) discover();
      return;
    }
    revision++;
    await release(true);
    refresh();
    message(draftNote || tr("键盘已断开。重新接入 USB 后可以继续。"), Boolean(draftNote));
  });
  discover();
} else {
  message(tr("当前浏览器不支持 WebHID。请用桌面 Chrome 或 Edge 打开本文件。"), true);
  $("status").textContent = tr("仅预览");
}
