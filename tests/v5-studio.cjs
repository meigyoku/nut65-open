// Exercise both firmware generations on each PID without opening a real HID.
const {chromium} = require('playwright');
const {readFileSync} = require('node:fs');
const assert = require('node:assert/strict');
const path = require('node:path');
const {pathToFileURL} = require('node:url');
const url = pathToFileURL(path.join(__dirname, '..', 'NUT65.html')).href;
const mock = readFileSync(path.join(__dirname, 'driver.js'), 'utf8');

(async () => {
  const browser = await chromium.launch({
    executablePath:process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
  });
  try {
    const p = await browser.newPage({offline:true, reducedMotion:'reduce'});
    const errors = [];
    p.on('pageerror', error => errors.push(String(error)));
    await p.addInitScript({content:'(()=>{' + mock + '\nwindow.rig={mock,keyboard,check};})();'});
    await p.goto(url+"#zh-CN");
    for (const [pid,model] of [[0xe51a,1],[0xe545,2]]) {
      await p.evaluate(async ({pid,model}) => {
        const {keyboard,mock,check} = rig;
        check(navigator.hid===mock, 'WebHID mock missing');
        const legacy = [58,59,60,61,62,63,64,65,66,67,68,69];
        const apple = [190,189,0x7e1f,0x7e16,0x7e18,0x7e19,172,174,171,168,170,169];
        const macRow = () => work.map.slice(271,283);
        const text = id => $(id).textContent;
        const read = () => run(()=>transfer('read'));
        const connectMock = async dev => {
          dev.model=model;
          mock.choice=[dev];
          await run(connectBoard);
          check(studioReady() && saved && !busy, text('message'));
          check(text('identity')==='4E360'+model+dev.revision.toString(16).toUpperCase().padStart(2,'0'), 'model-specific identity');
        };
        const writes = dev => dev.viaWrites.length + dev.commands.filter(op=>op!==0).length;
        const macKey = i => { layer.value=3; visit(i); };
        for (const version of [4,5,6,7,8,9,10]) {
          const row = version===4 ? legacy : apple;
          check(!linked && sameArray(macRow(),apple), 'offline defaults');
          const dev=keyboard(pid,version);
          dev.values[11]=0;
          dev.flags=0x2f;
          dev.age=2;
          dev.map[274]=4;
          await connectMock(dev);
          check(!dirty && !writes(dev) && work.map[274]===4, 'custom key preserved on read');
          check(sameArray(work.map.slice(91,103),legacy), 'Windows Fn unchanged');
          check(text('batteryRead')==='0%' && $('sample').value==='0', '0% is known');
          macKey(4);
          $('resetKey').click();
          check(sameArray(macRow(),row), 'correct per-key defaults');
          $('undo').click();
          $('resetLayer').click();
          check(sameArray(macRow(),row), 'correct layer defaults');
          $('undo').click();
          if (version===4) {
            check(!saved.status && ['sampleAge','chargeStatus','systemStatus','lockStatus'].every(id=>text(id)==='—'),
              'no inferred V4 telemetry');
          } else {
            check(text('chargeStatus')==='已插线 · 满电信号' && text('sampleAge')==='2 秒', 'plugged and full');
            check(text('systemStatus')==='Mac' && text('lockStatus')==='Mac 开 · Win 关', 'Mac lock');
            check(text('fnNote').includes('无线') && text('bindingDesc').includes('自定义'), 'Mac Fn notes');
            dev.flags=0x12; // A floating full pin with no cable must be ignored.
            dev.age=254;
            dev.values[11]=62;
            await read();
            check(text('chargeStatus')==='未插线' && !saved.status.full, 'unplugged');
            check(text('batteryRead')==='62% · 已过期' && text('sampleAge')==='≥ 254 秒', 'stale/capped age');
            check(text('systemStatus')==='Windows' && text('lockStatus')==='Mac 关 · Win 开', 'Windows lock');
            dev.flags=1;
            dev.age=255;
            dev.values[11]=0;
            await read();
            check(text('batteryRead')==='无读数' && text('sampleAge')==='—' && $('sample').value==='65',
              'no sample must not become 0%');
            check(text('chargeStatus')==='已插线 · 未见满电信号','no full signal');
            dev.age=0;
            dev.flags=5;
            dev.values[11]=255;
            await read();
            check(text('batteryRead')==='无读数','invalid percentage');
            dev.flags=0x40;
            await read();
            check(!studioReady() && !writes(dev), 'unknown status bits fail closed');
            dev.flags=5;
            dev.values[11]=80;
            await read();
          }
          check(Object.keys(profile(saved).settings).length===15 && profile(saved).format==='NUT65-Studio/V4',
            'compatible profile, no telemetry');
          $('down').value=3;
          edit();
          dev.values[11]=75; // changing read-only telemetry must not block an edit
          await run(()=>transfer('apply'));
          check(studioReady() && !dirty && saved.down===30 && dev.values[0]===30 && writes(dev)===1,
            'versioned settings write and readback');
          check(!dev.viaWrites.length && dev.map[274]===4,'no incidental keymap writes');
          await run(connectBoard);

          const otherVersion=version===4?7:4;
          const other=keyboard(pid,otherVersion);
          const file={...profile(draft),format:'NUT65-Studio/Full-V4',map:dev.map,macros:work.macros,
            encoders:dev.encoders,masterOff:false};
          await importProfile(new File([JSON.stringify(file)],'backup.json'));
          await connectMock(other);
          check(sameArray(work.map,dev.map) && !writes(other),'imported keys must remain literal');
          $('apply').click();
          check($('review').open && text('reviewWarning').includes('Mac Fn 数字行') && !writes(other),'review imports');
          $('cancelReview').click();
          other.revision=version;
          await run(()=>transfer('apply'));
          check(!studioReady() && !writes(other) && text('message').includes('固件版本已变化'), 'version changed before write');
          await read();
          check(!studioReady() && !writes(other), 'pinned until disconnect');
          await run(connectBoard);

          // Change firmware between two VIA key writes. No second write may escape.
          const changing=keyboard(pid,version);
          await connectMock(changing);
          macKey(2); assign(5);
          macKey(3); assign(6);
          macKey(5); assign(7); // Two reports even with V9 contiguous writes.
          const send=changing.sendReport;
          changing.sendReport=async function(id,packet) {
            await send.call(this,id,packet);
            if (packet[0]===5 || packet[0]===0x13) this.revision=otherVersion;
          };
          await run(()=>transfer('apply'));
          check(!studioReady() && writes(changing)===1 && changing.map[272]===5 && changing.map[273]===(version>=9 ? 6 : row[2]) && changing.map[275]===row[4],
            'version changed mid-write');
          await run(connectBoard);
          // A combined write must fail cleanly before committing even the macro sentinel.
          const held=keyboard(pid,version);
          await connectMock(held);
          const first=held.map[31];
          work.map[31]=5;
          work.macros[0]='Q';
          work.encoders[1]=4;
          $('socd').checked=true;edit();
          held.rows[2]=2;
          const commit=()=>run(()=>transfer('apply'));
          await commit();
          check(writes(held)===0 && held.map[31]===first && !held.macros.at(-1) &&
            studioReady() && !readFailed && dirty && text('message').includes('松开'), 'held key must block all writes');
          held.rows[2]=0;
          held.settingsBusy=true; // a new edge started after the cooked-matrix read
          await commit();
          check(!held.viaWrites.length && writes(held)===1 && !held.values[2] && !writeStage &&
            studioReady() && !readFailed && dirty && work.macros[0]==='Q' &&
            !text('message').includes('部分'), 'firmware busy permits direct retry, no VIA side effects');
          held.settingsBusy=false;
          await commit();
          check(!dirty && studioReady() && held.map[31]===5 && held.macros[0]===81 &&
            held.encoders[1]===4 && held.values[2]===1, 'retry commits full combined draft');
          held.rows[2]=2;
          const matrixCount=()=>held.calls.filter(c=>c[0]===2 && c[1]===3).length;
          const start=matrixCount();
          $('val').value=80;edit();
          await commit();
          check(studioReady() && !dirty && held.values[9]===80 && matrixCount()===start, 'lighting independent of held keys');
          held.rows[2]=0;
          await run(connectBoard);
          if (version>=7) {
            // The parameter ACK is not proof that the other sections committed.
            const interrupted=keyboard(pid,version);
            await connectMock(interrupted);
            $('down').value=.5; edit();
            work.map[31]=5;
            const original=interrupted.sendReport;
            interrupted.sendReport=async function(id,packet) {
              await original.call(this,id,packet);
              if (packet[0]===0xda && packet[6]===1) {
                this.sendReport=original;
                mock.dispatchEvent(Object.assign(new Event("disconnect"),{device:this}));
              }
            };
            await commit();
            check(!linked && dirty && writes(interrupted)===1 && interrupted.values[0]===5 &&
              interrupted.map[31]===first && work.map[31]===5 && draft.down===5 &&
              text('message').includes('参数'), 'disconnect after first packet keeps draft and stage');
            await connectMock(interrupted);
            check(dirty && work.map[31]===5 && baseline.map[31]===first && saved.down===5 &&
              writes(interrupted)===1, 'reconnect rechecks partially committed changes without writing');
            await commit();
            check(!dirty && interrupted.map[31]===5 && writes(interrupted)===2, 'only outstanding key is retried');
            await run(connectBoard);
          }
          if (version>=6) {
            const failed=keyboard(pid,version);
            await connectMock(failed);
            macKey(2); assign(5);
            macKey(3); assign(6);
            failed.storageFaultCmd=version>=9 ? 0x13 : 5;
            await run(()=>transfer('apply'));
            check(writes(failed)===1 && failed.map[272]===row[1] && failed.map[273]===row[2] &&
              text('message').includes('存储写入失败'), 'flash fault stops write sequence');
            await run(connectBoard);
          }
        }
      },{pid,model});
      console.log(pid.toString(16), 'V4/V5/V6/V7/V8/V9/V10 busy retry, independent lighting, keymaps, status, imports and generation changes OK');
    }
    assert.deepEqual(errors,[]);
  } finally {
    await browser.close();
  }
})().catch(error=>{console.error(error);process.exitCode=1;});
