// VIA 12 uses VIA's v11 macro format and QMK dynamic_keymap_macro_send().
const Macros = (() => {
  const TAP = 1, DOWN = 2, UP = 3, DELAY = 4;
  const prefix = ["", "", "+", "-"];
  // The V4 US send-string table also defines Backspace, Tab, Enter, Esc and Delete.
  const printable = code => (code >= 32 && code <= 127) || [8,9,10,27].includes(code);
  function basic(code) {
    return Number.isInteger(code) && code >= 4 && code <= 255 && KC.format(code).startsWith("KC_");
  }
  function parseKey(name) {
    const token = name.trim().toUpperCase();
    if (/^KC_[A-Z0-9_]+$/.test(token)) {
      let code;
      try { code = KC.parse(token); } catch { /* show a macro-specific hint below */ }
      if (basic(code)) return code;
    }
    throw new Error(tr("只支持 VIA 基础键码，请检查「") + token.slice(0,32) + tr("」。"));
  }
  function compile(text, bytes, analyze, risks) {
    if (typeof text !== "string") throw new Error(tr("宏须为字符串。"));
    const held = new Set();
    let warning = false;
    function key(action, code) {
      bytes.push(1, action, code);
      if (risks && KC.info(code).danger) risks.add(KC.info(code).title);
      if (!analyze) return;
      if (action === UP) {
        if (!held.delete(code)) warning = true;
      } else {
        if (held.has(code)) warning = true;
        if (action === DOWN) held.add(code);
      }
    }
    for (let i = 0; i < text.length; i++) {
      // Only a backslash immediately before an opening brace is an escape.
      if (text[i] === "\\" && text[i+1] === "{") {
        bytes.push(123);
        i++;
      } else if (text[i] !== "{") {
        const ch = text.charCodeAt(i);
        if (!printable(ch)) throw new Error(tr("第 ") + (i+1) + tr(" 个字符无法发送。请使用英文、数字、半角符号、换行或制表符。"));
        bytes.push(ch);
      } else {
        const end = text.indexOf("}",i+1);
        if (end < 0) throw new Error(tr("请补上 }，输入左花括号请写 \\{。"));
        const body = text.slice(i+1,end);
        if (/[\r\n]/.test(body)) throw new Error(tr("请将同一组花括号内的按键写在一行。"));
        if (/^\d+$/.test(body)) {
          if (body.length > 4) throw new Error(tr("延时须为 0–9999 毫秒。"));
          bytes.push(1, DELAY, ...Array.from(body, c => c.charCodeAt(0)), 124);
        } else {
          const action = body[0] === "+" ? DOWN : body[0] === "-" ? UP : TAP;
          const names = body.slice(action === TAP ? 0 : 1).split(",");
          if (names.some(n => !n.trim())) throw new Error(tr("花括号内请填写键码或延时，逗号两侧都要有键码。"));
          if (action !== TAP && names.length > 1) throw new Error(tr("按下或松开每次只接受一个键码。"));
          const codes = names.map(parseKey);
          if (codes.length === 1) key(action,codes[0]);
          else {
            if (new Set(codes).size !== codes.length) throw new Error(tr("组合键中有重复按键。"));
            for (const code of codes) key(DOWN,code);
            for (const code of codes.reverse()) key(UP,code);
          }
        }
        i = end;
      }
    }
    bytes.push(0);
    return warning || held.size > 0;
  }
  function encode(values, capacity) {
    if (!Array.isArray(values) || !values.length || values.length > 32) throw new Error(tr("宏数量无效。"));
    if (!Number.isInteger(capacity) || capacity < 1 || capacity > 65535) throw new Error(tr("宏存储容量无效。"));
    const bytes = [];
    for (let i = 0; i < values.length; i++) {
      try { compile(values[i],bytes,false); }
      catch (e) { throw new Error("M" + i + " · " + e.message); }
    }
    if (bytes.length > capacity) throw new Error(tr("宏需要 ") + bytes.length + tr(" 字节，超过容量 ") + (bytes.length-capacity) + tr(" 字节。"));
    return Uint8Array.from(bytes);
  }
  const unbalanced = values => values.some(value => compile(value,[],true));
  function risks(text) {
    const out=new Set();
    compile(text,[],false,out);
    return [...out];
  }
  // Fold symmetric down/up runs into VIA chords only when the byte stream
  // stays identical. A single down/up pair must not turn into a 3-byte tap.
  function chordAt(bytes, start) {
    const keys = [];
    let pos = start;
    while (bytes[pos] === 1 && bytes[pos+1] === DOWN) {
      const key = bytes[pos+2];
      if (!basic(key) || keys.includes(key)) return null;
      keys.push(key);
      pos += 3;
    }
    if (keys.length < 2) return null;
    for (let k = keys.length - 1; k >= 0; k--, pos += 3) {
      if (bytes[pos] !== 1 || bytes[pos+1] !== UP || bytes[pos+2] !== keys[k]) return null;
    }
    return {text:"{" + keys.map(code => KC.format(code)).join(",") + "}",end:pos};
  }
  function decode(bytes, count) {
    if (!(bytes instanceof Uint8Array) || !Number.isInteger(count) || count < 1 || count > 32 || bytes.length < count)
      throw new Error(tr("宏数据长度或数量无效。"));
    if (bytes[bytes.length-1] !== 0) throw new Error(tr("宏区末尾标记异常，上次写入可能未完成。"));
    const values = [];
    let i = 0;
    while (values.length < count) {
      let value = "";
      const fail = () => { throw new Error("M" + values.length + tr(" · 第 ") + i + tr(" 字节附近的宏数据无效。")); };
      while (bytes[i] !== 0) {
        const byte = bytes[i++];
        if (byte !== 1) {
          if (!printable(byte)) fail();
          value += byte === 123 ? "\\{" : String.fromCharCode(byte);
          continue;
        }
        if (value.endsWith("\\")) throw new Error("M" + values.length + tr(" 的反斜杠后紧跟按键动作，无法无损还原为 VIA 文本。"));
        const type = bytes[i++];
        if (type === DELAY) {
          let digits = "";
          while (bytes[i] >= 48 && bytes[i] <= 57 && digits.length < 4) digits += String.fromCharCode(bytes[i++]);
          if (!digits || bytes[i++] !== 124) fail();
          value += "{" + digits + "}";
        } else {
          if (type === DOWN) {
            const chord = chordAt(bytes,i-2);
            if (chord) {
              value += chord.text;
              i = chord.end;
              continue;
            }
          }
          const code = bytes[i++];
          if (![TAP,DOWN,UP].includes(type) || !basic(code)) fail();
          value += "{" + prefix[type] + KC.format(code) + "}";
        }
      }
      i++;
      values.push(value);
    }
    return values;
  }

  let slot = 0, values = [], recording = null;
  const history = [];
  const el = id => document.getElementById("macro" + id);
  function refresh(commit) {
    const {capacity} = macroState();
    let problem = "", used;
    try { used = encode(values,capacity).length; }
    catch (error) { problem = error.message; }
    const warn = !problem && unbalanced([values[slot]]);
    el("Problem").textContent = problem || (warn ? tr("按下和松开未配对。若无其他宏松开按键，可能会持续按住。") : "");
    el("Problem").classList.toggle("error", !!problem);
    el("Text").setAttribute("aria-invalid", !!problem);
    el("Budget").textContent = (used ?? "—") + " / " + capacity + tr(" 字节");
    el("Meter").max = capacity;
    el("Meter").value = used ?? 0;
    el("Title").textContent = tr("编辑 M") + slot;
    el("Undo").disabled = !history.length;
    el("Clear").disabled = !values[slot];
    el("ClearAll").disabled = !values.some(Boolean);
    el("Assign").disabled = !!problem;
    el("Record").disabled = !!problem;
    for (const button of el("Slots").children) {
      const id = +button.dataset.slot;
      button.setAttribute("aria-pressed",id === slot);
      button.classList.toggle("filled",!!values[id]);
      button.title = "M" + id + (values[id] ? tr(" · 已编辑") : tr(" · 空"));
      button.disabled = !!problem && id !== slot;
    }
    if (commit && !problem) editMacros(values.slice());
    macroProblem(problem);
  }
  function change(next) {
    if (macroState().busy || next.every((v,i) => values[i] === v)) return;
    history.push({slot,values});
    if (history.length > 64) history.shift();
    values = next;
    if (el("Text").value !== values[slot]) el("Text").value = values[slot];
    refresh(true);
  }
  function insert(str,focus = true) {
    const text = el("Text");
    // Prevent a trailing backslash from turning an inserted action into text.
    let start = text.selectionStart;
    while (start && text.value[start-1] === "\\") start--;
    const escaped = "{KC_BSLS}".repeat(text.selectionStart-start);
    text.setRangeText(escaped + str,start,text.selectionEnd,"end");
    text.oninput();
    if (focus) text.focus();
  }
  function select(index) {
    if (!Number.isInteger(index) || index < 0 || index >= values.length || macroState().busy) return;
    stop();
    if (el("Text").getAttribute("aria-invalid") === "true") { el("Text").focus(); return; }
    slot = index;
    el("Text").value = values[slot];
    refresh(false);
  }
  function render() {
    if (!el("Text")) return;
    recording = null;
    showRecord();
    history.length = 0;
    values = macroState().values.slice();
    if (slot >= values.length) slot = 0;
    el("Text").value = values[slot];
    refresh(false);
  }

  function showRecord() {
    el("Record").setAttribute("aria-pressed",!!recording);
    el("Record").textContent = recording ? tr("停止录制") : tr("录制按键");
    el("Trace").hidden = !recording;
    el("Trace").textContent = recording ? tr("请在此按键，Esc 或移开焦点结束。勿输入密码。") : "";
  }
  function stop() {
    if (!recording) return;
    const {text,held} = recording;
    recording = null;
    showRecord();
    if (!text || macroState().busy) return;
    const release = [...held].reverse().map(key => "{-" + key + "}").join("");
    insert(text + release,false);
  }
  function recordKey(event) {
    if (!recording) return;
    if (el("Pane").hidden || document.hidden || document.activeElement !== el("Record") || macroState().busy) return stop();
    event.preventDefault();
    event.stopPropagation();
    if (event.code === "Escape") return stop();
    if (event.repeat || event.isComposing) return;
    const code = KC.fromEvent(event);
    if (!basic(code)) {
      el("Trace").textContent = tr("无法录制这个按键，请使用下方的键码选择器。");
      return;
    }
    const name = KC.format(code);
    const down = event.type === "keydown";
    const r = recording;
    if (down === r.held.has(name)) return;
    if (el("Time").checked && r.text) {
      const elapsed = Math.round(event.timeStamp - r.last);
      if (elapsed > 0) r.text += "{" + Math.min(elapsed,9999) + "}";
    }
    r.last = event.timeStamp;
    const press = "{+" + name + "}";
    if (down) {
      r.held.add(name);
      r.text += press;
    } else {
      r.held.delete(name);
      r.text = r.text.endsWith(press) ? r.text.slice(0,-press.length) + "{" + name + "}" : r.text + "{-" + name + "}";
    }
    el("Trace").textContent = tr("Esc 结束 · ") + r.text.slice(-80);
    if (r.text.length > macroState().capacity * 8) stop();
  }

  function init() {
    el("Pane").innerHTML = `
      <section class="panel">
        <h2><svg class="ico"><use href="#i-map"/></svg>宏列表<span id="macroBudget"></span></h2>
        <progress id="macroMeter" aria-label="宏存储用量"></progress>
        <div id="macroSlots" aria-label="选择宏"></div>
        <div class="row macro-foot"><span>亮点表示已有内容</span><button class="text-btn" id="macroClearAll">清空全部</button></div>
      </section>
      <section class="panel">
        <div class="macro-bar">
          <h2><svg class="ico"><use href="#i-key"/></svg><b id="macroTitle"></b></h2>
          <button id="macroUndo" class="ghost">撤销</button><button id="macroClear" class="ghost">清空当前</button>
          <button id="macroAssign">分配到选中键</button>
        </div>
        <textarea id="macroText" rows="4" aria-label="VIA 宏表达式" aria-describedby="macroProblem"
          autocapitalize="off" autocomplete="off" autocorrect="off" spellcheck="false"
          placeholder="输入英文、数字或符号，也可以录制按键。例如 Hello{KC_ENT}"></textarea>
        <p id="macroProblem" role="status"></p>
        <div class="macro-bar">
          <button id="macroRecord" aria-pressed="false">录制按键</button>
          <label title="录制相邻按键事件间隔，单次最长 9999 毫秒"><input type="checkbox" id="macroTime">记录间隔</label>
          <div class="macro-delay"><label><input type="number" id="macroDelay" min="0" max="9999" step="1" value="100" aria-label="延时毫秒">ms</label>
          <button id="macroWait">插入延时</button></div>
        </div>
        <div id="macroTrace" hidden></div>
        <div class="macro-bar">
          <select id="macroAction" aria-label="按键动作">
            <option value="tap">点按</option><option value="down">按下</option>
            <option value="up">松开</option><option value="combo">组合键</option>
          </select>
          <select id="macroKey" aria-label="键码"></select><button id="macroAdd">插入按键</button>
        </div>
        <div id="macroMods" class="macro-bar" hidden>
          <label><input type="checkbox" value="KC_LCTL" checked>Ctrl</label>
          <label><input type="checkbox" value="KC_LSFT">Shift</label>
          <label><input type="checkbox" value="KC_LALT">Alt</label>
          <label><input type="checkbox" value="KC_LGUI">Win / ⌘</label>
        </div>
        <details><summary>VIA 语法与录制说明</summary>
          <p>点按 {KC_A}，组合 {KC_LCTL,KC_C}，按住 100 毫秒 {+KC_A}{100}{-KC_A}。延时范围 0–9999 毫秒。输入左花括号写 \\{，输出反斜杠可用 {KC_BSLS}。</p>
          <p>文字按美式键盘布局发送。仅在录制按钮亮起且有焦点时收集按键，Esc 或切换焦点结束，自动补全松开动作。部分系统快捷键无法录制。每个宏占用 1 字节结束标记。</p>
        </details>
      </section>`;
    translateMarkup(el("Pane"));
    const count = macroState().values.length;
    for (let i = 0; i < count; i++) {
      const button = document.createElement("button");
      button.textContent = "M" + i;
      button.dataset.slot = i;
      button.onclick = () => select(i);
      el("Slots").append(button);
    }
    const seen = new Set();
    for (const {code,label} of KC.items) {
      if (seen.has(code) || !basic(code)) continue;
      seen.add(code);
      el("Key").add(new Option(label + " · " + KC.format(code),KC.format(code)));
    }
    el("Key").value = "KC_A";
    el("Text").oninput = () => {
      const next = values.slice();
      next[slot] = el("Text").value;
      change(next);
    };
    el("Action").onchange = () => { el("Mods").hidden = el("Action").value !== "combo"; };
    el("Add").onclick = () => {
      const action = el("Action").value;
      const key = el("Key").value;
      const mods = [...el("Mods").querySelectorAll(":checked")].map(input => input.value);
      const chord = action === "combo" ? mods.filter(mod => mod !== key) : [];
      if (action === "combo" && !chord.length) {
        el("Mods").querySelector("input").focus();
        el("Trace").hidden = false;
        el("Trace").textContent = tr("请勾选至少一个与目标键不同的修饰键。");
        return;
      }
      el("Trace").hidden = true;
      const sign = action === "down" ? "+" : action === "up" ? "-" : "";
      insert("{" + sign + [...chord,key].join(",") + "}");
    };
    el("Wait").onclick = () => {
      const delay = el("Delay");
      if (delay.reportValidity()) insert("{" + delay.valueAsNumber + "}");
    };
    el("Delay").required = true;
    el("Assign").onclick = () => assignMacro(slot);
    el("Undo").onclick = () => {
      const previous = history.pop();
      if (!previous) return;
      ({slot,values} = previous);
      el("Text").value = values[slot];
      refresh(true);
    };
    el("Clear").onclick = () => {
      if (confirm(tr("清空 M") + slot + tr(" 的内容？已分配的键位将保留。")))
        change(values.map((v,i) => i === slot ? "" : v));
    };
    el("ClearAll").onclick = () => {
      if (confirm(tr("清空全部宏的内容？已分配的键位将保留。"))) change(values.map(() => ""));
    };
    const record = el("Record");
    record.onclick = () => {
      if (recording) return stop();
      if (macroState().busy || el("Pane").hidden || document.hidden) return;
      record.focus();
      recording = {text:"",held:new Set(),last:0};
      showRecord();
    };
    record.onkeydown = record.onkeyup = recordKey;
    record.onblur = stop;
    window.addEventListener("blur",stop);
    document.addEventListener("visibilitychange",stop);
    render();
  }
  return {init,render,select,stop,encode,decode,unbalanced,risks};
})();
