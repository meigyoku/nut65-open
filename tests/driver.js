// Injected by check.py into a temporary copy. Never ask for a physical HID device.
const mock = new EventTarget();
Object.defineProperty(navigator, "hid", {value: mock});
mock.known = [];
mock.choice = [];
mock.getDevices = async () => mock.known;
mock.requestDevice = async options => {
  mock.options = options;
  return mock.choice;
};
function emit(target, name, fields) {
  target.dispatchEvent(Object.assign(new Event(name), fields));
}
function check(ok, message) {
  if (!ok) throw new Error(message);
}

function keyboard(productId, revision = 4) {
  const device = new EventTarget();
  const report = {reportId: 0, items: [{reportCount: 32, reportSize: 8}]};
  const encoderDefaults = [0xa9, 0xaa, 1, 1, 1, 1, 1, 1, 1, 1]; // CCW, CW per layer
  const settings = [40,40,0,0,0,4,13,0,255,96,135,25,0,30,10,15,15];
  return Object.assign(device, {
    vendorId: 0x342d, productId, opened: false, calls: [], version: 12, layers: 5,
    model: 0, revision, commands: [], values: [...settings], flags: 5, age: 0,
    map: [...(stocks[revision] || stocks[LATEST]).map], macros: new Uint8Array(2382), macroSize: 2382, encoders: [...encoderDefaults],
    rows: Array(6).fill(0), effect: 13, layout: 0, uptime: 123456, colors: new Uint8Array(720),
    viaWrites: [], rejectCmd: null, ignoreKeyWrite: false, ignoreMacroWrite: false,
    collections: [{usagePage: 0xff60, usage: 0x61, inputReports: [report], outputReports: [report]}],
    async open() { this.opened = true; },
    async close() { this.opened = false; },
    async sendReport(id, packet) {
      check(this.opened && id === 0 && packet.length === 32, "report format");
      const [cmd, a, b, c] = packet;
      this.calls.push([...packet.slice(0, 4)]);
      const result = new DataView(packet.slice().buffer);
      if ([3,5,6,7,9,10,0x0f,0x10,0x13,0x15].includes(cmd)) this.viaWrites.push([...packet]);
      if (cmd === this.storageFaultCmd) result.setUint32(0, 0xff4e3657);
      else if (cmd === this.rejectCmd) result.setUint8(0, 0xff);
      else if (cmd === 1) result.setUint16(1, this.version);
      else if (cmd === 2 && a === 1) result.setUint32(2, this.uptime);
      else if (cmd === 2 && a === 2) result.setUint32(2, this.layout);
      else if (cmd === 2 && a === 3) {
        this.rows.slice(b).forEach((row, i) => result.setUint16(3 + i * 2, row));
      }
      else if (cmd === 2 && a === 4) result.setUint32(2, this.model ? (this.family ?? 0x4e360000) + 256 * this.model + this.revision : 0);
      else if (cmd === 3 && a === 2) this.layout = result.getUint32(2) & 255;
      else if (cmd === 3 && a === 5) {
        if (this.effect) this.previousEffect = this.effect;
        this.effect = this.effect ? 0 : this.previousEffect || 13;
      }
      else if (cmd === 4 || cmd === 5) {
        check(a < 5 && b < 6 && c < 15, "key address");
        const index = a * 90 + b * 15 + c;
        if (cmd === 4) result.setUint16(4, this.map[index]);
        else if (!this.ignoreKeyWrite) this.map[index] = result.getUint16(4);
      }
      else if (cmd === 6 || cmd === 10) {
        if (!this.ignoreKeyWrite) {
          this.map = [...(stocks[this.revision] || stocks[LATEST]).map];
          this.encoders = [...encoderDefaults];
        }
        if (cmd === 10) {
          this.layout = 0;
          this.values = [...settings];
          this.effect = settings[6];
          if (!this.ignoreMacroWrite) this.macros.fill(0);
        }
      }
      else if ((cmd === 7 || cmd === 8) && a === 3) {
        if (cmd === 8) {
          if (b === 1) result.setUint8(3, Math.floor(this.values[9] * 255 / 160));
          else if (b === 2) result.setUint8(3, this.effect);
          else if (b === 3) result.setUint8(3, this.values[10]);
          else if (b === 4) result.setUint16(3, this.values[7] * 256 + this.values[8]);
        } else {
          if (b === 1) this.values[9] = Math.floor(c * 160 / 256);
          else if (b === 2) this.effect = c;
          else if (b === 3) this.values[10] = c;
          else if (b === 4) this.values.splice(7, 2, c, packet[4]);
        }
      }
      else if (cmd === 9 && a === 3) { /* RGB save echoes the request. */ }
      else if ((cmd === 7 || cmd === 8) && a === 0) {
        if (b === 1) {
          if (cmd === 8) result.setUint8(3, this.legacySleep ?? 7);
          else if (c <= 7) this.legacySleep = c;
        } else if (b === 2) {
          if (cmd === 8) result.setUint8(3, 4);
          else if (c < 4) this.effect = 45;
        } else if (b === 3 || b === 4) {
          const start = b === 3 ? (90*c + 15*packet[4] + packet[5])*2 : result.getUint16(3);
          const size = b === 3 ? 2 : packet[5];
          check(size <= 26 && start + size <= this.colors.length, "recorded colors bounds");
          if (cmd === 8) new Uint8Array(result.buffer).set(this.colors.slice(start, start + size), 6);
          else this.colors.set(packet.slice(6, 6 + size), start);
        } else result.setUint8(0, 0xff);
      }
      else if (cmd === 0x0c) result.setUint8(1, 32);
      else if (cmd === 0x0d) result.setUint16(1, this.macroSize);
      else if (cmd === 0x0e || cmd === 0x0f) {
        const offset = result.getUint16(1);
        check(c <= 28 && offset + c <= this.macroSize, "macro bounds");
        if (cmd === 0x0e) new Uint8Array(result.buffer).set(this.macros.slice(offset, offset + c), 4);
        else if (!this.ignoreMacroWrite) this.macros.set(packet.slice(4, 4 + c), offset);
      }
      else if (cmd === 0x10) {
        if (!this.ignoreMacroWrite) this.macros.fill(0);
      }
      else if (cmd === 0x11) result.setUint8(1, this.layers);
      else if (cmd === 0x12 || cmd === 0x13) {
        const offset = result.getUint16(1);
        check(c <= 28 && offset + c <= 900, "keymap bounds");
        for (let i = 0; i < c; ++i) {
          const index = (offset + i) >> 1, shift = (offset + i) % 2 ? 0 : 8;
          if (cmd === 0x12) result.setUint8(4 + i, this.map[index] >> shift);
          else if (!this.ignoreKeyWrite) this.map[index] = (this.map[index] & ~(255 << shift)) | (packet[4 + i] << shift);
        }
      }
      else if (cmd === 0x14 || cmd === 0x15) {
        check(a < 5 && b === 0 && c < 2, "encoder address");
        if (cmd === 0x14) result.setUint16(4, this.encoders[a * 2 + c]);
        else if (!this.ignoreKeyWrite) this.encoders[a * 2 + c] = result.getUint16(4);
      }
      else if (cmd === 0xda) {
        check(this.model && packet.slice(1,6).join() === "78,54,53," + this.revision + "," + this.model, "N65 signature");
        check(packet[21] === 0 && packet[22] === 0 && !packet.slice(27).some(Boolean), "reserved bytes");
        const op = packet[6];
        this.commands.push(op);
        if (op === 5) {
          check(this.revision>=11 && packet.slice(8).every(v=>!v),"read-only diagnostics");
          result.setUint8(8,0xac);
          result.setUint8(9,this.diagFailure ? 1:0);
          result.setUint8(10,this.diagChannel ?? 6);
          result.setUint8(11,this.diagLink ?? 2);
          result.setUint8(12,this.diagQueued ?? 17);
          result.setUint8(13,this.diagFlags ?? 2);
          [258,3,4,5,6,7,8,9,65535].forEach((n,i)=>result.setUint16(14+2*i,n,true));
        } else {
          if (op === 1 && this.settingsBusy) {
            result.setUint8(9,2);
          } else if (op === 1) {
            this.values.splice(0,11,...packet.slice(10,21));
            this.effect = packet[16] || 46;
            if (!this.ignoreSleep) this.values.splice(13,4,...packet.slice(23,27));
          }
          if (op >= 2) this.values[12] = Number(op !== 4);
          this.values[6] = this.effect === 46 ? 0 : this.effect;
          result.setUint8(8,0xac);
          this.values.forEach((v,i) => result.setUint8(10+i,v));
          if (this.revision >= 5) {
            result.setUint8(27,this.flags);
            result.setUint8(28,this.age);
            result.setUint8(31,this.protocolMark || 0);
          }
        }
      }
      else throw new Error("unexpected command " + cmd);
      if (this.offline || this.lose?.(packet)) return; // A lost reply: the request was still carried out.
      if (this.badReply) {
        emit(this, "inputreport", {reportId: 1, data: result});
        emit(this, "inputreport", {reportId: 0, data: new DataView(new ArrayBuffer(2))});
        result.setUint8(3, 99);
      }
      emit(this, "inputreport", {reportId: 0, data: result});
    }
  });
}

async function testDriver(boards) {
  const done = () => new Promise(resolve => setTimeout(resolve, 1));
  await done();
  check(!linked && !connect.disabled && !mock.options, "initial state");
  const sleepIds = ["rfLight", "rfDeep", "btLight", "btDeep"];
  const setTimers = (...times) => {
    sleepIds.forEach((id,i) => $(id).value = times[i]);
    $("btDeep").dispatchEvent(new Event("input", {bubbles:true}));
  };
  document.querySelector('[aria-controls="sleepPane"]').click();
  check(!$("sleepPane").hidden && $("inputPane").hidden, "sleep tab");
  check(sleepIds.map(id => $(id).value).join() === "30,10,15,15", "sleep defaults");
  for (const [i,id] of sleepIds.entries()) {
    const allowed = i % 2 ? "254,1,2,3,5,10,15,20,30" : "0,5,10,15,30,45,60,90,120,180,240";
    check([...$(id).options].map(o => o.value).join() === allowed, "options " + id);
  }
  const keys = [...document.querySelectorAll(".key")];
  check(keys.length === 67 && new Set(keys.map(k => k.title)).size === 67, "67 keys");
  for (const [i, key] of keys.entries()) {
    const id = key.dataset.row + "," + key.dataset.col;
    check(boards.every(b => b.keys[i] === id) && key.dataset.name !== "undefined", "coordinate " + id);
  }
  keys[31].click();
  check($("coord").textContent === "2 / 1" && $("code").textContent === "0x0001", "offline Fn transparency");
  await run(connectBoard);
  check(!current && !linked && !busy, "cancelled picker");
  const wanted = mock.options.filters;
  check(wanted.length === 2 && boards.every(b => wanted.some(f => f.productId === b.pid &&
    f.vendorId === b.vid && f.usagePage === 0xff60 && f.usage === 0x61)), "picker filters");

  const std = keyboard(0xe51a), cu = keyboard(0xe545), unknown = keyboard(0xff00);
  std.map[31] = 0x1234;
  const wrongUsage = keyboard(0xe51a);
  wrongUsage.collections[0].usage = 1;
  mock.known = [unknown, wrongUsage, std, cu];
  await discover();
  check(!current && !linked, "two keyboards require a choice");
  mock.known.pop();
  await discover();
  check(current === std && !std.opened && !std.calls.length, "passive identification");
  await run(connectBoard);
  check(linked && $("usb").textContent === "342D:E51A" && layer.length === 5, "standard VIA");
  check($("protocol").textContent === "0x000C" && $("code").textContent === "0x1234", "big endian");
  check(std.calls.map(p => p[0]).join() === "1,17,4,2", "read-only handshake");
  layer.value = "4";
  layer.dispatchEvent(new Event("change"));
  await done();
  check(std.calls.at(-1).join() === "4,4,2,1", "layer selection");
  keys.at(-1).click();
  await done();
  check(std.calls.at(-1).join() === "4,4,4,14", "last arrow");
  await run(connectBoard);
  check(!std.opened && !linked && $("code").textContent === "—", "release");
  mock.choice = [unknown, wrongUsage, cu];
  connect.click();
  await done();
  check(linked && $("usb").textContent === "342D:E545" && !unknown.opened && !wrongUsage.opened, "CU picker");
  check(cu.calls.at(-2).join() === "4,0,1,1", "layer reset");
  for (const bytes of [[5,0,0,0], [4,0,5,0], [4,0,3,1], [4,32,0,0]]) {
    const before = cu.calls.length;
    try { await query(cu, bytes); } catch {}
    check(cu.calls.length === before, "reject invalid request " + bytes);
  }
  cu.offline = true;
  keys[0].click();
  emit(mock, "disconnect", {device: cu});
  await done();
  check(!busy && !linked && !current && !cu.opened && $("usb").textContent === "—", "disconnect during read");

  const bad = keyboard(0xe545);
  bad.collections[0].outputReports = [];
  mock.choice = [bad];
  await run(connectBoard);
  check(!bad.opened && !bad.calls.length && !linked, "invalid descriptor");
  const other = keyboard(0xe545);
  other.version = 11;
  mock.choice = [other];
  await run(connectBoard);
  check(!linked && other.calls.length === 1 && $("message").textContent.includes("000B"), "unsupported version");
  other.version = 12;
  other.layers = 0;
  await run(connectBoard);
  check(!linked && other.calls.length === 3, "invalid layer count");
  other.layers = 5;
  await run(connectBoard);
  other.badReply = true;
  await run(readKey);
  check(!linked && !other.opened && $("message").textContent.includes("超时"), "invalid replies and timeout");
  const packets = [...std.calls, ...cu.calls, ...other.calls];
  check(packets.every(p => [1, 17, 4].includes(p[0]) || (p[0]===2 && p[1]===4)), "write command detected");
  for (const [model, pid] of [[1,0xe51a],[2,0xe545]]) {
    const device = keyboard(pid);
    mock.choice = [device];
    await run(connectBoard);
    await run(() => transfer("read"));
    check(!saved && !device.commands.length && $("apply").disabled, "factory firmware stays read-only");
    device.model = 3 - model;
    await run(() => transfer("read"));
    check(!saved && !device.commands.length, "reject wrong model");
    device.model = model;
    device.revision = 1;
    await run(() => transfer("read"));
    check(linked && !saved && !device.commands.length && $("apply").disabled &&
      $("message").textContent.includes("NUT65 Open"), "reject v1 before custom packets");
    device.revision = 2;
    await run(() => transfer("read"));
    check(linked && !saved && !device.commands.length, "reject v2 before custom packets");
    device.revision = 3;
    await run(() => transfer("read"));
    check(linked && !saved && !device.commands.length && $("apply").disabled, "reject v3 before custom packets");
    device.revision = 4;
    await run(() => transfer("read"));
    check(saved && saved.down === 40 && saved.up === 40 && device.commands.join() === "0", "read v4");
    check($("variant").value === (model === 1 ? "std" : "cu"), "preview model");
    for (const [name, times] of [["2.4 GHz",[60,1,15,3]], ["蓝牙",[30,5,240,3]]]) {
      setTimers(...times);
      check($("apply").disabled && !$("sleepProblem").hidden &&
        $("sleepProblem").textContent.includes(name), "invalid timers " + name);
      let rejected = false;
      try { await nutApply(device, draft); } catch (error) { rejected = error.message.includes(name); }
      check(rejected && device.commands.join() === "0", "reject invalid write locally " + name);
    }
    const original = device.values.slice(0,13).join();
    setTimers(0,1,240,30);
    check(!$("apply").disabled && $("sleepProblem").hidden, "sleep-only edit");
    await run(() => transfer("apply"));
    check(device.values.slice(0,13).join() === original && device.values.slice(13).join() === "0,1,240,30" &&
      sleepIds.map(id => saved[id]).join() === "0,1,240,30" && !dirty, "sleep-only write and verify");
    tabFor("lightPane").click();
    $("down").value = 0.1;
    $("up").value = 8;
    $("socd").checked = true;
    $("mode").value = 2;
    $("main").value = 0;
    edit();
    check(!stripLEDs[19].style.getPropertyValue("--led").includes("transparent") &&
      stripColor(20) === "transparent" && stripColor(19) === "#2df396", "25 percent green");
    $("sample").value = 24;
    edit();
    check(stripColor(18) === "#ff2727" && stripColor(19) === "transparent", "24 percent red");
    check(device.commands.join() === "0,0,1,0" && !$("apply").disabled, "no writes on edit");
    $("apply").click();
    await done();
    check(device.commands.join() === "0,0,1,0,0,1,0" && saved.down === 1 && saved.up === 80 &&
      device.values.slice(13).join() === "0,1,240,30" &&
      saved.socd && saved.mode === 2 && saved.battery === 25 && saved.main === 0, "write and verify");
    for (const action of ["next","calibrate","off"]) await run(() => transfer(action));
    check(device.commands.slice(-6).join() === "0,2,0,3,0,4" && !saved.music, "music commands");
    for (const [index, value] of [[3,0],[13,45],[14,10],[15,90],[16,5]]) {
      device.values[index] = value; // A setting changed outside this page.
      $("down").value = 3.2;
      edit();
      await run(() => transfer("apply"));
      check(!saved && $("apply").disabled && device.commands.filter(op => op === 1).length === 2, "stale write " + index);
      await run(() => transfer("read"));
      check(saved && sleepIds.map(id => $(id).value).join() === device.values.slice(13).join(), "reload timers");
    }
    check($("rfDeep").options[0].text === "关闭" && $("btDeep").options[0].text === "关闭", "deep disabled label");
    setTimers(30,254,0,254);
    await run(() => transfer("apply"));
    check(!dirty && device.values.slice(13).join() === "30,254,0,254" && saved.btDeep===254, "disable deep and both");
    device.ignoreSleep = true;
    setTimers(5,2,10,1);
    await run(() => transfer("apply"));
    check(!saved && $("message").textContent.includes("回读值"), "timer readback mismatch");
    for (const times of [[7,5,15,3],[30,5,15,4],[120,2,15,3],[30,5,90,1]]) {
      device.values.splice(13,4,...times);
      await run(() => transfer("read"));
      check(!saved && $("apply").disabled && $("message").classList.contains("error"), "reject bad reply " + times);
    }
    await run(connectBoard);
    check(!linked && !settingsDevice, "clear permission on release");
  }
  document.body.dataset.tests = "passed";
}
