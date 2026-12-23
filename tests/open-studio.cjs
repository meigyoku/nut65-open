// SPDX-License-Identifier: GPL-2.0-or-later
// No real WebHID. Check localization, language persistence, and packet boundaries.
const {chromium}=require("playwright");
const assert=require("node:assert/strict");
const fs=require("node:fs"), path=require("node:path");
const {pathToFileURL}=require("node:url");
const root=path.resolve(__dirname,"..");
const url=pathToFileURL(path.join(root,"NUT65.html")).href;
const mock=fs.readFileSync(path.join(__dirname,"driver.js"),"utf8");
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME || "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"});
  try {
    const p=await browser.newPage({offline:true,locale:"zh-CN",reducedMotion:"reduce"});
    const errors=[];
    p.on("pageerror",e=>{console.error(e);errors.push(String(e));});
    p.on("request",r=>{if(r.url().startsWith("http")) errors.push(r.url());});
    p.setDefaultTimeout(4000);
    await p.addInitScript({content:"(()=>{"+mock+"\nwindow.rig={mock,keyboard,check};})();"});
    await p.goto(url);
    assert.deepEqual(errors,[]);
    assert.equal(await p.locator("html").getAttribute("lang"),"en");
    assert.equal(await p.locator("#action").textContent(),"Connect");
    assert.equal(await p.locator(".brand small").textContent(),"v1.2.1");
    assert.match(await p.locator("#keySource").textContent(),/^v1\.2 /);
    const dir=path.join(root,"build/driver");
    fs.mkdirSync(dir,{recursive:true});
    for (const width of [1440,1024,850,768,390,320]) {
      await p.setViewportSize({width,height:980});
      for (const tab of ["key","macro","light","sleep","input","test"]) {
        await p.locator('[aria-controls="'+tab+'Pane"]').click();
        const result=await p.evaluate(()=>{
          const overflow=[...document.querySelectorAll("body, .panel, #board, #sections, header .wrap")].filter(el=>el.scrollWidth>el.clientWidth+3).map(e=>e.id||e.className||e.tagName);
          const han=[...document.querySelectorAll("body *")].filter(el=>!el.closest('[translate="no"]') && !el.matches("script,style") && /[\u3400-\u9fff]/.test([...[...el.childNodes].filter(n=>n.nodeType===3).map(n=>n.data),el.title,el.placeholder,el.ariaLabel].join(" "))).map(el=>el.id||el.tagName);
          return {overflow,han};
        });
        if (result.han.length || result.overflow.length) errors.push({width,tab,...result});
        if ((width===1440 || width===390) && tab==="key") await p.screenshot({path:path.join(dir,"en-"+width+".png"),fullPage:true});
      }
    }
    console.log("English layout audit",JSON.stringify(errors.slice(0,9)));
    await p.setViewportSize({width:1440,height:990});
    await p.locator('[aria-controls="keyPane"]').click();
    await p.locator("#keySearch").fill("Spotlight");
    assert(await p.locator('[data-code="32278"]').count());
    await p.evaluate(()=>{
      const {check}=rig;
      check(baseline.version===13 && [142,322].every(i=>work.map[i]===0), "Fn+N blank on both layers");
      check(!favorites.some(KC.retiredNKRO) && !KC.items.some(k=>KC.retiredNKRO(k.code)), "no picker entries");
      for(const name of ["NK_ON","NK_OFF","NK_TOGG","MAGIC_TOGGLE_NKRO","0x7012","28691"]) {
        $("any").value=name;
        check(previewAny()===null && $("useAny").disabled,"blocked Any "+name);
      }
      $("any").value="";
      const before=currentCode();
      assign(0x7013);
      check(currentCode()===before && !dirty,"no direct assignment");
      const oldMap=stocks[9].map.slice();
      oldMap[0]=0x7011; oldMap[1]=0x7012; oldMap[322]=0x7e16;
      const oldEncoders=stocks[9].encoders.slice();
      oldEncoders[3]=0x7013;
      const backup={...profile(draft),format:fullType,map:oldMap,encoders:oldEncoders,macros:[...work.macros],masterOff:false};
      backup.macros[1]="test";
      const full=parseBundle(JSON.stringify(backup));
      const viaLayout={vendorProductId:productKey(),layers:Array.from({length:5},(_,i)=>oldMap.slice(i*90,i*90+90).map(v=>KC.format(v)))};
      viaLayout.layers[0][0]="NK_ON";viaLayout.layers[0][1]="NK_OFF";
      const layout=parseBundle(JSON.stringify(viaLayout));
      for (const file of [full,layout]) {
        check(file.map[142]===0x7013 && file.map[322]===0x7e16,"offline import preserves original codes");
        normalizeRollover(file,10);
        check(file.retiredNKRO && file.map.every((v,i)=>v===([0,1,142].includes(i)?0:oldMap[i])), "only obsolete codes retired");
        check(file.map[322]===0x7e16,"preserve custom Fn+N");
      }
      check(full.encoders[3]===0 && full.macros[1]==="test" && !dirty,"backup draft and macro isolation");
      layer.value=1; visit(52); assign(0x7e16);
      check(work.map[142]===0x7e16 && work.map[52]===17,"Fn+N is reusable");
      forgetSettings();
    });
    console.log("Fixed NKRO: hidden actions, blocked Any, legacy imports, custom Fn+N OK");
    for(const [pid,model] of [[0xe51a,1],[0xe545,2]]) {
      const counts=await p.evaluate(async ({pid,model})=>{
        const {keyboard,check,mock}=rig;
        const counts=[];
        // Same PID and low byte alone cannot authorize an incompatible device.
        for (const version of [10,13,14]) {
          const other=keyboard(pid,version);
          other.model=model; other.family=0x4e500000; mock.choice=[other];
          await run(connectBoard);
          check(!studioReady() && !other.commands.length && !other.viaWrites.length && $("apply").disabled && $("radioDiag").hidden, "wrong firmware family");
          await run(connectBoard); forgetSettings();
        }
        for (const mismatch of ["model","protocol","old"]) {
          const other=keyboard(pid,13);
          other.model=mismatch==="model" ? 3-model : model;
          if (mismatch==="protocol") { other.revision=14; other.protocolMark=1; } // Newer, incompatible protocol.
          if (mismatch==="old") other.revision=3;
          mock.choice=[other];
          await run(connectBoard);
          check(!studioReady() && other.commands.every(c=>mismatch==="protocol" && c===0) && !other.viaWrites.length &&
                $("apply").disabled && $("radioDiag").hidden,"read-only identity mismatch "+mismatch);
          check((mismatch==="protocol")===$("message").textContent.includes("Update Studio"),"new protocol explained");
          await run(connectBoard); forgetSettings();
        }
        for (const version of [8,9,10,13,14,255]) {
          const dev=keyboard(pid,version);
          dev.model=model; mock.choice=[dev];
          await run(connectBoard);
          check(studioReady() && !dirty,$("message").textContent);
          check($("keySource").textContent.startsWith(({13:"v1.2 ",10:"v1.1 ",9:"v1.0 "})[version] || "V"+version+" "), "release label");
          check($("radioDiag").hidden===(version<11) && !dev.commands.includes(5),"diagnostics never read automatically");
          if (version>=11) {
            const original=JSON.stringify([work,draft,dev.values,dev.map]);
            tabFor("testPane").click();
            check(!dev.commands.includes(5) && $("radioResult").hidden,"tab does not poll");
            const snapshot=async()=>{
              $("readRadio").click();
              while (busy) await new Promise(r=>setTimeout(r,1));
            };
            await snapshot();
            check(dev.commands.filter(c=>c===5).length===1 && !$("radioResult").hidden,"one manual read");
            check($("radioChannel").textContent==="2.4 GHz" && $("radioLink").textContent==="Connected" &&
              $("radioStatus").textContent==="Recovering" && $("radioQueue").textContent==="17","status fields");
            check([...$("radioCounters").querySelectorAll("dd")].map(d=>d.textContent).join()==="258,3,4,5,6,7,8,9,65535","nine little endian counters");
            dev.diagQueued=200; await snapshot();
            check(!$("radioResult").hidden && $("radioQueue").textContent==="200","full keyboard queue");
            dev.diagQueued=201; await snapshot();
            check($("radioResult").hidden,"invalid keyboard queue depth");
            dev.diagQueued=0; dev.diagFlags=4; await snapshot();
            check($("radioResult").hidden && $("radioMessage").classList.contains("error"),"bad flags must hide old results");
            dev.diagFlags=0; dev.diagChannel=4; await snapshot();
            check($("radioResult").hidden,"unknown slot rejected");
            dev.diagChannel=3; dev.diagFailure=true; await snapshot();
            check($("radioResult").hidden,"error reply rejected");
            dev.diagFailure=false; dev.diagLink=3; await snapshot();
            check($("radioChannel").textContent==="Bluetooth 3" && $("radioLink").textContent==="Disconnected" &&
              !$("radioResult").hidden && !$("radioMessage").classList.contains("error"),"BT3 snapshot");
            check(!dirty && !dev.viaWrites.length && JSON.stringify([work,draft,dev.values,dev.map])===original,"read-only snapshot leaves editor untouched");
            tabFor("keyPane").click();
            for (const old of [9,10]) {
              const imported=parseBundle(JSON.stringify({...profile(draft),format:fullType,map:stocks[old].map,macros:work.macros,encoders:stocks[old].encoders,masterOff:false}));
              check(sameArray(imported.map,stock().map),"protocol "+old+" backup to "+version);
            }
          }
          layer.value=0; visit(2);
          check($("bindingDesc").textContent.includes("Windows Fn Lock")===(version>=12), "Win lock help scoped to v1.2");
          const apply=async()=>{
            dev.viaWrites.length=0;
            edit();
            await run(()=>transfer("apply"));
            check(!dirty && studioReady() && sameArray(dev.map,work.map),$("message").textContent);
            return dev.viaWrites;
          };
          work.map=work.map.map(x=>x===4?5:4);
          const writes=await apply();
          counts.push(writes.length);
          if(version>=9) {
            check(writes.every((w,i)=>w[0]===0x13 && w[1]*256+w[2]===i*28 && w[3]===(i===32?4:28)), "dense offsets");
            for(const n of [1,2,13,14,15,28,29]) {
              for(let i=450-n;i<450;i++) work.map[i]^=1;
              const chunks=await apply();
              check(chunks.length===Math.ceil(n/14),"boundary "+n);
            }
            for(const i of [0,1,3,448,449]) work.map[i]^=1;
            check((await apply()).map(w=>w[0]).join()==="19,5,19","gaps must not be written");
            dev.ignoreKeyWrite=true;
            work.map[0]^=1;work.map[1]^=1;edit();
            await run(()=>transfer("apply"));
            check(!studioReady() && readFailed && dirty,"ignored packet must fail verification");
          }
          await run(connectBoard);
          check($("radioDiag").hidden && $("radioResult").hidden,"diagnostics cleared on release");
          forgetSettings();
        }
        return counts;
      },{pid,model});
      assert.deepEqual(counts,[450,33,33,33,33,33]);
      console.log(pid.toString(16),"450 changes, single-key / batched writes, diagnostics and newer protocols",counts);
    }
    await p.goto(url+"?clean");
    await p.locator("#language").click();
    await p.waitForFunction(()=>document.documentElement.lang==="zh-CN");
    await p.goto(url+"?saved");
    assert.equal(await p.locator("#action").textContent(),"连接键盘");
    await p.evaluate(()=>{assign(4);});
    p.once("dialog",d=>d.dismiss());
    await p.locator("#language").click();
    assert(await p.evaluate(()=>dirty && chinese));
    p.once("dialog",d=>d.accept());
    await p.locator("#language").click();
    await p.waitForFunction(()=>document.documentElement.lang==="en");
    assert.deepEqual(errors,[]);
    console.log("English default, Chinese preference, draft guard, both boards and offline layout OK");
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
