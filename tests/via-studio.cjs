// Exercise the packaged offline UI against in-memory WebHID reports only.
const {chromium} = require('playwright');
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const path = require('node:path');
const {pathToFileURL} = require('node:url');

const url = pathToFileURL(path.join(__dirname, '..', 'NUT65.html')).href;
const mockSource = readFileSync(path.join(__dirname, 'driver.js'), 'utf8');
const macro = 'ABC{KC_A}';
const winQ = 90 + 16, macQ = 3 * 90 + 16;

(async () => {
  const browser = await chromium.launch({
    executablePath: process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
  });
  try {
    const p = await browser.newPage({viewport:{width:1440,height:990}, reducedMotion:'reduce', offline:true});
    p.setDefaultTimeout(5000);
    const errors = [];
    p.on('pageerror', error => errors.push(String(error)));
    p.on('console', msg => { if (msg.type() === 'error') errors.push(msg.text()); });
    p.on('request', req => { if (/^https?:/.test(req.url())) errors.push(req.url()); });
    await p.addInitScript({content:'(()=>{' + mockSource + '\nwindow.rig={mock,keyboard,emit};})();'});
    const click = selector => p.locator(selector).click();
    const tab = name => click('[aria-controls="' + name + 'Pane"]');
    const ready = async () => {
      await p.waitForFunction(() => !busy);
      const state = await p.evaluate(() => ({
        ok:studioReady(), model:$('variant').value, message:$('message').textContent,
        hint:$('hint').textContent, last:rig.device.calls.at(-1)
      }));
      assert(state.ok, JSON.stringify(state));
    };
    const writes = () => p.evaluate(() => [
      rig.device.viaWrites.length, rig.device.commands.filter(op => op !== 0).length
    ]);
    const download = async selector => {
      const pending = p.waitForEvent('download');
      await click(selector);
      const file = await pending;
      assert.equal(await file.failure(), null);
      return JSON.parse(readFileSync(await file.path(), 'utf8'));
    };
    async function upload(data) {
      await p.evaluate(() => { $('fileMsg').textContent = ''; });
      await p.setInputFiles('#fileInput', {
        name:'backup.json', mimeType:'application/json', buffer:Buffer.from(JSON.stringify(data))
      });
      await p.waitForFunction(() => $('fileMsg').textContent !== '');
    }
    async function start(pid = 0xe51a) {
      if (p.url()===url+"#zh-CN") await p.reload(); else await p.goto(url+"#zh-CN");
      await p.evaluate(id => {
        if (navigator.hid !== rig.mock) throw Error('WebHID mock missing');
        const dev = rig.device = rig.keyboard(id);
        dev.model = id === 0xe51a ? 1 : 2;
        // The last virtual position and M31 distinguish an actual read from default data.
        dev.map[449] = 5;
        dev.macros[31] = 90;
        rig.mock.choice = [dev];
      }, pid);
      await click('#connect');
      await ready();
      assert.equal(await p.evaluate(() => layer.value), '1');
      assert.equal(await p.locator('#layers [data-layer]').count(), 5);
      assert.deepEqual(await p.evaluate(() => work.map), await p.evaluate(() => rig.device.map));
      assert.deepEqual(await p.evaluate(() => work.encoders), [169,170,1,1,1,1,1,1,1,1]);
      assert.deepEqual(await p.evaluate(() => work.macros), [...Array(31).fill(''), 'Z']);
      assert.deepEqual(await writes(), [0,0]);
    }
    async function chooseQ() {
      await click('#layers [data-layer="3"]');
      await click('.key[data-name="Q"]');
      assert.equal(await p.evaluate(() => $('code').textContent), '0x7E00');
    }
    async function assignAny(token) {
      await click('#groups [data-group="Any"]');
      await p.locator('#any').fill(token);
      await click('#useAny');
    }
    async function review() {
      await click('#apply');
      assert(await p.locator('#review').isVisible());
      assert.deepEqual(await writes(), [0,0], 'changes must stay local until confirmation');
    }
    for (const [pid, expected] of [[0xe51a,4], [0xe545,0x7e16]]) {
      await start(pid);
      await chooseQ();
      if (pid === 0xe51a) {
        await assignAny('QK_BOOT');
        await review();
        assert(await p.locator('#reviewWarning').isVisible());
        assert.match(await p.evaluate(() => $('reviewWarning').textContent), /DFU/);
        await click('#cancelReview');
        await click('#undo');
        await assignAny('KC_A');
      } else {
        await p.locator('#keySearch').fill('聚焦');
        await click('#choices [data-code="32278"]');
      }
      await click('#undo');
      assert.equal(await p.evaluate(i => work.map[i], macQ), 0x7e00);
      await click('#redo');
      assert.equal(await p.evaluate(i => work.map[i], macQ), expected);
      await tab('macro');
      assert.equal(await p.locator('#macroSlots button').count(), 32);
      await p.locator('#macroText').fill('{10000}');
      assert(await p.locator('#apply').isDisabled(), 'invalid delay blocks all writes');
      await p.locator('#macroText').fill(macro);
      await review();
      await click('#confirmApply');
      await p.waitForFunction(() => !busy && studioReady() && !dirty && baseline.macros[0] === 'ABC{KC_A}');
      const result = await p.evaluate(() => ({
        map:rig.device.map, raw:[...rig.device.macros], packets:rig.device.viaWrites
      }));
      assert.equal(result.map[winQ], 0x7e00, 'Windows Fn unchanged');
      assert.equal(result.map[macQ], expected);
      assert.equal(result.map[449], 5);
      assert.deepEqual(result.raw.slice(0,7), [65,66,67,1,1,4,0]);
      assert.equal(result.raw[37], 90, 'M31 preserved after M0 grew');
      assert.equal(result.raw.at(-1), 0);
      assert.deepEqual(result.packets.filter(x => x[0] === 5).map(x => x.slice(0,6)),
        [[5,3,1,1,expected >> 8,expected & 255]]);
      const chunks = result.packets.filter(x => x[0] === 15);
      assert.deepEqual(chunks[0].slice(0,5), [15,9,77,1,255]);
      assert.deepEqual(chunks.at(-1).slice(0,5), [15,9,77,1,0]);
      assert(chunks.slice(1,-1).every(x => x[3] > 0 && x[3] <= 28 && x[1]*256+x[2]+x[3] <= 2381));
      assert(result.packets.every(x => x[0] === 5 || x[0] === 15), 'no unrelated VIA writes');
      assert.equal((await writes())[1], 0, 'no settings write');

      await click('#connect');
      await p.waitForFunction(() => !busy && !linked);
      await click('#connect');
      await ready();
      assert.equal(await p.evaluate(i => work.map[i], macQ), expected);
      assert.equal(await p.evaluate(() => work.macros[0]), macro);
      await click('#downloads');
      const layout = await download('#layoutExport');
      const full = await download('#fullExport');
      assert.equal(layout.vendorProductId, 0x342d0000 + pid);
      assert.deepEqual(layout.layers.map(row => row.length), [90,90,90,90,90]);
      assert.equal(layout.macros[0], macro);
      assert.equal(full.productId, pid);
      assert.deepEqual(full.map, result.map);
      assert.deepEqual(full.macros, layout.macros);
      assert.equal(Object.keys(full.settings).length, 15);
      await click('#closeCenter');
      // Model a separate VIA session changing a key, then refresh the Studio view.
      await p.evaluate(i => { rig.device.map[i] = 0x7e17; }, macQ);
      await click('#load');
      await p.waitForFunction(i => !busy && studioReady() && work.map[i] === 0x7e17, macQ);
      assert.equal(await p.evaluate(i => work.map[i], winQ), 0x7e00);
      for (const file of [layout,full]) {
        await start(pid);
        await click('#downloads');
        await upload(file);
        await p.waitForFunction(() => dirty && work.macros[0] === 'ABC{KC_A}');
        assert.deepEqual(await p.evaluate(() => work.map), result.map);
        assert.deepEqual(await writes(), [0,0], 'import must only modify the draft');
      }
      const other = pid === 0xe51a ? 0xe545 : 0xe51a;
      await start(other);
      await click('#downloads');
      for (const bad of [layout, full, {...layout, vendorProductId:0x342d0000 + other, layers:[]},
                         {...full, productId:other, format:'invalid'}]) {
        await upload(bad);
        assert(await p.evaluate(() => $('fileMsg').classList.contains('error') && !dirty));
      }
      assert.deepEqual(await writes(), [0,0]);
      console.log(pid.toString(16), 'keymap, macro sentinel, reconnect, backup round trips and invalid imports OK');
    }

    await start();
    await tab('test');
    // Four real keys plus two holes and all virtual positions. Columns 0 and 14 test byte order.
    await p.evaluate(() => { rig.device.rows = [0x4001,2,4096,2,16384,32767]; });
    await click('#matrixStart');
    await p.waitForFunction(() => /^4\s*\/\s*67/.test($('testCount').textContent));
    assert.deepEqual(await p.evaluate(() => [...document.querySelectorAll('.key.held')]
      .map(k => k.dataset.row + ',' + k.dataset.col)), ['0,0','0,14','1,1','4,14']);
    await click('#matrixStart');
    assert.equal(await p.locator('.key.held').count(), 0);
    await click('#clearTest');
    assert.match(await p.evaluate(() => $('testCount').textContent), /^0\s*\/\s*67/);
    await click('#matrixStart');
    await p.evaluate(() => rig.emit(rig.mock,'disconnect',{device:rig.device}));
    await p.waitForFunction(() => !linked && !busy && !studioReady());
    assert(await p.locator('#matrixStart').isDisabled());
    assert(await p.locator('#apply').isDisabled());
    assert.deepEqual(await writes(), [0,0]);
    console.log('Physical matrix filtering, stop, clear and disconnect OK');

    for (const fault of ['stale','ignoreKeyWrite','ignoreMacroWrite']) {
      await start();
      await chooseQ();
      await assignAny('KC_A');
      if (fault === 'ignoreMacroWrite') {
        await tab('macro');
        await p.locator('#macroText').fill(macro);
      }
      await review();
      await p.evaluate(fault => {
        if (fault === 'stale') rig.device.map[0] = 6;
        else rig.device[fault] = true;
      }, fault);
      await click('#confirmApply');
      await p.waitForFunction(() => !busy && $('message').classList.contains('error'));
      assert.equal(await p.evaluate(i => rig.device.map[i], macQ), 0x7e00, fault);
      assert.deepEqual(await writes(), [fault === 'stale' ? 0 : 1,0], fault);
      if (fault === 'ignoreMacroWrite')
        assert.deepEqual(await p.evaluate(() => rig.device.viaWrites[0].slice(0,5)), [15,9,77,1,255]);
      console.log(fault, 'detected, stopped without further writes');
    }
    await start();
    await chooseQ();
    await assignAny("KC_A");
    await click("#downloads");
    assert(await p.locator("#useSnapshot").isChecked());
    assert.equal((await download("#fullExport")).map[macQ],0x7e00);
    await click('[name="snapshot"][value="current"]');
    assert.equal((await download("#fullExport")).map[macQ],4);
    await click("#closeCenter");
    // A backup holds what is on the keyboard, never an unapplied draft.
    assert.equal((await download("#quickBackup")).map[macQ],0x7e00);
    await p.evaluate(()=>rig.emit(rig.mock,"disconnect",{device:rig.device}));
    await p.waitForFunction(()=>!linked && dirty && !busy);
    assert.equal((await download("#quickBackup")).map[macQ],4);
    await click("#connect");
    await ready();
    assert.deepEqual(await p.evaluate(i=>[work.map[i],baseline.map[i]],macQ),[4,0x7e00]);
    assert.deepEqual(await writes(),[0,0]);

    await start();
    await tab("light");
    for (const effect of [0,13]) {
      await click("#master");
      await click("#apply");
      await click("#confirmApply");
      await p.waitForFunction(()=>!busy && studioReady() && !dirty);
      assert.equal(await p.evaluate(()=>rig.device.effect),effect);
    }
    console.log("Snapshot vs draft, unplug recovery, RGB all-off and restore OK");

    await start();
    await chooseQ();
    await assignAny("KC_A");
    await review();
    await p.evaluate(()=>{
      const d=rig.device, send=d.sendReport;
      d.sendReport=async function(id, packet) {
        if (packet[0]===0x12) d.effect=17;
        return send.call(this,id,packet);
      };
    });
    await click("#confirmApply");
    await p.waitForFunction(()=>!busy && $("message").classList.contains("error"));
    assert.deepEqual(await writes(),[0,0]);
    assert.equal(await p.evaluate(()=>rig.device.effect),17);

    await start();
    await tab("macro");
    await p.locator("#macroText").fill("{KC_PWR}");
    await review();
    assert.match(await p.locator("#reviewWarning").innerText(),/关机/);
    await click("#cancelReview");
    await p.locator("#macroText").fill("hold");
    await review();
    await p.evaluate(()=>{
      const d=rig.device, send=d.sendReport;
      d.sendReport=async function(id, packet) {
        await send.call(this,id,packet);
        if (packet[0]===0x0f && packet[4]===255) {
          rig.emit(rig.mock,"disconnect",{device:d});
          d.sendReport=send;
        }
      };
    });
    await click("#confirmApply");
    await p.waitForFunction(()=>!linked && !busy);
    assert.equal(await p.evaluate(()=>rig.device.macros.at(-1)),255);
    assert.equal((await download("#quickBackup")).macros[0],"hold");
    await click("#connect");
    await ready();
    assert(await p.locator("#macroNotice").isVisible());
    p.once("dialog",d=>d.accept());
    await click("#repair");
    await click("#apply");
    await click("#confirmApply");
    await p.waitForFunction(()=>studioReady() && !busy && !dirty);
    assert.deepEqual(await p.evaluate(()=>[rig.device.macros.at(-1),work.macros[0]]),[0,"hold"]);
    console.log("Late RGB change, dangerous macro, interrupted writes and explicit recovery OK");

    await start();
    await chooseQ();
    await click('#groups [data-group="Any"]');
    await click('#composer summary');
    await p.locator('#chordType').selectOption('LT');
    await p.locator('#chordKey').selectOption('44');
    await p.locator('#chordLayer').selectOption('3');
    await click('#useAny');
    assert.equal(await p.evaluate(i=>work.map[i],macQ),0x432c);
    await click('#capture');
    await p.keyboard.press('Control+c');
    assert.equal(await p.evaluate(i=>work.map[i],macQ),0x0106);
    await click('#capture');
    await p.keyboard.press('Shift');
    assert.equal(await p.evaluate(i=>work.map[i],macQ),0xe1);
    await click('#advanced summary');
    await p.locator('#matrixIndex').selectOption('90');
    await assignAny('KC_F2');
    await review();
    await click('#confirmApply');
    await p.waitForFunction(()=>studioReady()&&!busy&&!dirty);
    assert.equal(await p.evaluate(()=>rig.device.encoders[6]),59);
    await tab('test');
    await click('#identify');
    await p.waitForFunction(()=>!busy);
    assert.deepEqual(await p.evaluate(()=>rig.device.viaWrites.filter(a=>a[0]===3).map(a=>a[2])),[0,1,2,3,4,5]);
    await click('#testPane summary');
    p.once('dialog',d=>d.dismiss());
    await click('#resetDevice');
    assert.equal(await p.evaluate(()=>rig.device.viaWrites.some(a=>a[0]===10)),false);
    const confirmReset=async d=>d.type()==='prompt'?d.accept('RESET'):d.accept();
    p.on('dialog',confirmReset);
    await click('#resetDevice');
    await p.waitForFunction(()=>!busy && studioReady() && rig.device.viaWrites.some(a=>a[0]===10));
    p.off('dialog',confirmReset);
    assert(await p.evaluate(()=>sameArray(work.map,stock().map) && !work.macros.some(Boolean)));
    assert.deepEqual(await p.evaluate(()=>rig.device.viaWrites.filter(a=>a[0]===10).length),1);
    console.log('Layer tap composer, key capture, reserved encoder, LED identification and guarded reset OK');
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
