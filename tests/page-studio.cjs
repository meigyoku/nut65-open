// SPDX-License-Identifier: GPL-2.0-or-later
// Backups, notices, lost replies, closing with a draft and the page layout, in both languages.
// Simulated WebHID only.
const {chromium}=require("playwright");
const assert=require("node:assert/strict");
const fs=require("node:fs"), path=require("node:path");
const {pathToFileURL}=require("node:url");
const url=pathToFileURL(path.join(__dirname,"..","NUT65.html")).href;
const mock=fs.readFileSync(path.join(__dirname,"driver.js"),"utf8");
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME || "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"});
  const errors=[];
  async function open(revision, language="zh-CN") {
    const p=await browser.newPage({viewport:{width:1440,height:810},offline:true,reducedMotion:"reduce"});
    p.setDefaultTimeout(6000);
    p.on("pageerror",e=>errors.push(String(e)));
    p.on("console",m=>{if(m.type()==="error") errors.push(m.text());});
    await p.addInitScript({content:"(()=>{"+mock+"\nwindow.rig={mock,keyboard,emit};})();"});
    await p.goto(url+"#"+language);
    if (revision) {
      await p.evaluate(revision=>{
        const k=rig.device=rig.keyboard(0xe51a,revision);
        k.model=1;
        rig.mock.choice=[k];
      },revision);
      await p.locator("#connect").click();
      await p.waitForFunction(()=>studioReady() && !busy);
    }
    return p;
  }
  const save=async(p,selector)=>{
    const wait=p.waitForEvent("download");
    await p.locator(selector).click();
    const file=await wait;
    return {name:file.suggestedFilename(),data:JSON.parse(fs.readFileSync(await file.path()))};
  };
  const text=(p,id)=>p.locator("#"+id).textContent();
  const inView=(p,id)=>p.evaluate(id=>{
    const r=document.getElementById(id).getBoundingClientRect();
    return r.height>0 && r.top>=0 && r.bottom<=innerHeight &&
      document.elementFromPoint(r.left+5,r.top+r.height/2)?.id===id;
  },id);
  const tab=(p,name)=>p.locator('[aria-controls="'+name+'Pane"]').click();
  const settle=p=>p.waitForFunction(()=>!busy);
  const stamp="-v1\\.2-\\d{8}-\\d{6}";
  try {
    // 1. Backups
    let p=await open();
    assert.equal(await text(p,"quickBackup"),"导出草稿");
    let file=await save(p,"#quickBackup");
    assert.match(file.name,new RegExp("^NUT65-draft"+stamp+"\\.studio\\.json$"));
    assert.match(await text(p,"message"),/不是键盘里的设置/);
    assert.match((await save(p,"#export")).name,/-draft-.*\.params\.json$/);
    await p.close();

    p=await open(13);
    assert.equal(await text(p,"quickBackup"),"完整备份");
    await tab(p,"light");
    await p.locator("#val").fill("7");
    for (const button of ["#quickBackup","#export"]) {
      file=await save(p,button);
      assert.match(file.name,new RegExp("^NUT65"+stamp+"\\.(studio|params)\\.json$"));
      assert.equal(file.data.settings.val,96,"backup holds the keyboard's own value");
      assert.match(await text(p,"message"),/不含未应用的改动/);
    }
    await p.locator("#downloads").click();
    assert(await p.locator("#useSnapshot").isChecked());
    assert.equal((await save(p,"#fullExport")).data.settings.val,96);
    await p.locator('[name="snapshot"][value="current"]').click();
    assert.equal(await text(p,"fullExport"),"导出完整草稿");
    file=await save(p,"#fullExport");
    assert(file.name.includes("-draft-") && file.data.settings.val===7);
    // Files saved by earlier pages have the same content and still load.
    await p.setInputFiles("#fileInput",{name:"NUT65-v1.1.studio.json",mimeType:"application/json",buffer:Buffer.from(JSON.stringify({...file.data,settings:{...file.data.settings,val:33}}))});
    await p.waitForFunction(()=>draft.val===33 && dirty);
    console.log("Backups hold keyboard values, drafts are named as drafts, dated names, import OK");

    // 2. Closing with a draft
    const asks=async(p,expected)=>{
      const seen=[];
      p.on("dialog",d=>{seen.push(d.type());d.dismiss().catch(()=>{});});
      const left=await p.goto("about:blank").then(()=>true,()=>false);
      assert.equal(left,!expected);
      assert.deepEqual(seen,expected?["beforeunload"]:[]);
      p.removeAllListeners("dialog");
      await p.close();
    };
    await asks(p,true);
    p=await open(13);
    await tab(p,"light");
    await asks(p,false);
    console.log("Closing asks only when there is a draft");

    p=await open(13,"en");
    assert.equal(await text(p,"quickBackup"),"Full backup");
    await tab(p,"light");
    await p.locator("#val").fill("7");
    file=await save(p,"#quickBackup");
    assert.match(file.name,new RegExp("^NUT65"+stamp+"\\.studio\\.json$"));
    assert.equal(await text(p,"message"),"Exported the settings stored on the keyboard. Edits not applied yet are not included.");
    await p.evaluate(()=>rig.emit(rig.mock,"disconnect",{device:rig.device}));
    await p.waitForFunction(()=>!linked);
    assert.equal(await text(p,"quickBackup"),"Export draft");
    await p.evaluate(()=>{rig.mock.choice=[];});
    await p.locator("#connect").click();
    await settle(p);
    assert.equal(await text(p,"message"),"Connection lost. Your draft is still open. Export it, then reconnect and review the keyboard settings. No compatible keyboard selected. Try connecting again.");
    await p.close();

    // 3. Notices stay in view
    for (const height of [650,810]) {
      p=await open();
      await p.setViewportSize({width:1440,height});
      await p.evaluate(()=>{rig.mock.choice=[];});
      await p.locator("#connect").click();
      await settle(p);
      assert.match(await text(p,"message"),/未选择兼容的键盘/);
      assert(await inView(p,"message"),"failed connection at "+height);
      await tab(p,"macro");
      await p.evaluate(()=>scrollTo(0,document.body.scrollHeight));
      await p.setInputFiles("#fileInput",{name:"bad.json",mimeType:"application/json",buffer:Buffer.from("{")});
      await p.waitForFunction(()=>$("message").textContent.includes("JSON"));
      assert(await inView(p,"message"),"failed import below the fold at "+height);
      await p.close();
    }
    p=await open(13);
    await p.evaluate(()=>{rig.device.lose=()=>true;});
    await p.locator("#load").click();
    await p.waitForFunction(()=>!busy && $("message").classList.contains("error"));
    assert(await inView(p,"message"));
    assert.match(await text(p,"message"),/超时/);
    await p.close();
    // Unplugging with a draft: the note about the draft survives the error that follows.
    p=await open(13);
    await tab(p,"light");
    await p.locator("#val").fill("7");
    await p.evaluate(()=>rig.emit(rig.mock,"disconnect",{device:rig.device}));
    await p.waitForFunction(()=>!linked);
    assert.match(await text(p,"message"),/已保留本页草稿/);
    assert.equal(await text(p,"quickBackup"),"导出草稿");
    await p.evaluate(()=>{rig.mock.choice=[];});
    await p.locator("#connect").click();
    await settle(p);
    assert.match(await text(p,"message"),/已保留本页草稿.*未选择兼容的键盘/);
    await p.close();
    p=await open(13);
    await p.evaluate(()=>rig.emit(rig.mock,"disconnect",{device:rig.device}));
    await p.waitForFunction(()=>$("message").textContent.includes("键盘已断开"));
    await p.evaluate(()=>{rig.mock.known=[rig.device];rig.emit(rig.mock,"connect",{device:rig.device});});
    await p.waitForFunction(()=>!$("message").textContent && $("action").textContent==="读取 VIA");
    await p.close();
    console.log("Notices visible at the top, also when scrolled, and draft note kept OK");

    // 4. Lost replies and short settings writes
    p=await open(13);
    const count=()=>p.evaluate(()=>{const n=rig.device.sent.length;rig.device.sent=[];return n;});
    await p.evaluate(()=>{
      const d=rig.device, send=d.sendReport;
      d.sent=[];
      d.sendReport=function(id,packet) { this.sent.push([...packet]); return send.call(this,id,packet); };
      window.loseOnce=match=>{ d.lose=q=>{ if (!match(q)) return false; d.lose=null; return true; }; };
    });
    await tab(p,"light");
    await p.locator("#val").fill("60");
    await p.locator("#apply").click();
    await p.waitForFunction(()=>!busy && !dirty && studioReady());
    let sent=await p.evaluate(()=>rig.device.sent);
    assert(!sent.some(q=>[0x0e,0x12,0x14].includes(q[0])),"no keymap or macro reads");
    assert(await count()<=12);
    assert.deepEqual(await p.evaluate(()=>[rig.device.values[9],saved.val,baseline.macros.length,rig.device.viaWrites.length]),[60,60,32,0]);
    assert.equal(await text(p,"message"),"已写入，设置回读一致。");
    // One lost reply at each kind of read leaves the result unchanged.
    for (const [name,match] of [["keymap",q=>q[0]===0x12],["macros",q=>q[0]===0x0e],["encoder",q=>q[0]===0x14],
                                ["version",q=>q[0]===2 && q[1]===4],["settings",q=>q[0]===0xda && q[6]===0]]) {
      await p.evaluate(source=>loseOnce(eval(source)),match.toString());
      await p.locator("#load").click();
      await p.waitForFunction(()=>!busy && studioReady());
      assert.equal(await p.evaluate(()=>rig.device.lose),null,name+" reply was dropped");
      assert(!await p.evaluate(()=>dirty || $("message").classList.contains("error")),name);
    }
    // Even two in a row, in the read that confirms a write.
    await p.evaluate(()=>{
      let written=false, left=2;
      rig.device.lose=q=>{ if (q[0]===0xda && q[6]===1) written=true; return written && q[0]===0xda && q[6]===0 && left-->0; };
    });
    await p.locator("#val").fill("70");
    await p.locator("#apply").click();
    await p.waitForFunction(()=>!busy && !dirty && studioReady() && saved.val===70);
    // Writes go out once. A lost reply is reported, never repeated.
    for (const [name,match,edit] of [["settings",q=>q[0]===0xda && q[6]===1,()=>{$("val").value=80;edit();}],
                                     ["key",q=>q[0]===5,()=>{layer.value=0;visit(31);assign(work.map[31]===5?4:5);}]]) {
      await p.evaluate(source=>eval("("+source+")()"),edit.toString());
      await count();
      await p.evaluate(source=>loseOnce(eval(source)),match.toString());
      await p.locator("#apply").click();
      if (name==="key") await p.locator("#confirmApply").click();
      await p.waitForFunction(()=>!busy && $("message").classList.contains("error"));
      sent=await p.evaluate(()=>rig.device.sent);
      assert.equal(sent.filter(match).length,1,name+" sent once");
      assert.match(await text(p,"message"),/阶段中断/);
      assert(await p.locator("#apply").isDisabled());
      p.once("dialog",d=>d.accept());
      await p.locator("#load").click();
      await p.waitForFunction(()=>!busy && studioReady());
    }
    // A late first reply must not answer the next identical request.
    const late=await p.evaluate(async()=>{
      const d=rig.device, send=d.sendReport;
      d.sendReport=async function(id,packet) {
        d.sendReport=send;
        const old=new DataView(packet.slice().buffer);
        old.setUint8(3,13);                     // Effect before the change
        setTimeout(()=>rig.emit(d,"inputreport",{reportId:0,data:old}),750);
      };
      const ask=()=>{const q=new Uint8Array(32);q.set([8,3,2]);return exchange(d,q,[8,3,2]);};
      const first=(await ask()).getUint8(3);
      d.effect=20;
      d.sendReport=async function(id,packet) { // Answer slowly enough for the late reply to come first.
        d.sendReport=send;
        setTimeout(()=>send.call(d,id,packet),90);
      };
      const next=(await ask()).getUint8(3);
      return [first,next];
    });
    assert.deepEqual(late,[13,20]);
    await p.close();
    console.log("Settings write in 12 reports at most, lost reads repeated, writes sent once OK");

    // 5. Layout
    for (const language of ["zh-CN","en"]) {
      p=await open(13,language);
      const top=()=>p.evaluate(()=>document.querySelector(".controls").getBoundingClientRect().top);
      const drop=()=>p.evaluate(()=>{work.map=baseline.map.slice();draft={...saved};updateAccess();redraw();message("已读取");});
      for (const [width,height] of [[1512,860],[1280,720],[850,810]]) {
        await p.setViewportSize({width,height});
        const size=width+"x"+height;
        // The first edit clears the last result. Nothing below may move under the pointer.
        await tab(p,"key"); await drop();
        const before=await top(), choice=p.locator("#choices button").nth(3);
        await choice.scrollIntoViewIfNeeded();
        const box=await choice.boundingBox(), at=[box.x+box.width/2,box.y+box.height/2], got=[];
        for (let i=0;i<2;i++) {await p.mouse.click(...at);got.push(await text(p,"binding"));}
        assert.equal(got[0],got[1],"second click hit another key at "+size);
        assert.equal(await text(p,"message"),"");
        await p.evaluate(()=>scrollTo(0,0));
        assert.equal(await top(),before,"page moved at "+size);
        assert(await inView(p,"hint"));
        await tab(p,"light"); await drop();
        const lights=await top();
        await p.locator("#val").press("ArrowLeft");
        assert.equal(await text(p,"message"),"");
        assert.equal(await top(),lights,"slider moved at "+size);
        await drop();
        // Every key code there is, on the narrowest keys.
        await tab(p,"key");
        const labels=await p.evaluate(()=>{
          const small=caps.filter(k=>k.style.getPropertyValue("--w")==="1"), bad=[], sizes=[];
          const look=k=>{
            const [face,name]=k.children, q=k.getBoundingClientRect(), range=document.createRange();
            const inside=el=>{range.selectNodeContents(el);const r=range.getBoundingClientRect();return r.left>=q.left+1 && r.right<=q.right-1 && r.top>=q.top && r.bottom<=q.bottom;};
            if (face.scrollWidth>face.clientWidth || !inside(face) || (name.textContent && !inside(name))) bad.push(face.textContent);
            if (name.textContent) sizes.push(parseFloat(getComputedStyle(name).fontSize));
          };
          const codes=[...new Set(KC.items.map(item=>item.code))];
          layer.value=0;
          while (codes.length) {
            const now=codes.splice(0,small.length);
            now.forEach((code,i)=>{work.map[slotOf(small[i])]=code;});
            renderBoard();
            now.forEach((code,i)=>look(small[i]));
          }
          work.map=baseline.map.slice();
          for (let l=0;l<5;l++) {layer.value=l;renderBoard();caps.forEach(look);}
          layer.value=0;updateAccess();redraw();
          return {bad:[...new Set(bad)],least:Math.min(...sizes)};
        });
        assert.deepEqual(labels.bad,[],"labels too large at "+size);
        assert(labels.least>=9.9,"small print "+labels.least+"px at "+size);
      }
      // A smaller preview where it is only a reference, the full one where it is edited or watched.
      await p.setViewportSize({width:1512,height:860});
      const width=()=>p.evaluate(()=>$("board").getBoundingClientRect().width);
      for (const name of ["key","macro","light","input","sleep","test"]) {
        await tab(p,name);
        const compact=["input","sleep","test"].includes(name);
        assert.equal(await width()<500,compact,name);
        if (compact) assert(await top()<=440,name+" settings start at "+await top());
      }
      await p.locator("#focus").click();
      assert(await width()>1200,"enlarged preview stayed small");
      await p.close();
    }
    console.log("Nothing moves on the first edit, labels fit and are readable, small preview on three tabs OK");
    assert.deepEqual(errors,[]);
  } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
