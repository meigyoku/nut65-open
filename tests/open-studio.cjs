// SPDX-License-Identifier: GPL-2.0-or-later
// No real WebHID. Check localization, language persistence, and V9 packet boundaries.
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
    assert.equal(await p.locator(".brand small").textContent(),"v1.0");
    assert.match(await p.locator("#keySource").textContent(),/^v1\.0 /);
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
    for(const [pid,model] of [[0xe51a,1],[0xe545,2]]) {
      const counts=await p.evaluate(async ({pid,model})=>{
        const {keyboard,check,mock}=rig;
        const counts=[];
        // Same PID and low byte alone cannot authorize an incompatible device.
        const other=keyboard(pid,9);
        other.model=model; other.family=0x4e500000; mock.choice=[other];
        await run(connectBoard);
        check(!studioReady() && !other.commands.length && !other.viaWrites.length && $("apply").disabled, "wrong firmware family");
        await run(connectBoard); forgetSettings();
        for (const version of [8,9]) {
          const dev=keyboard(pid,version);
          dev.model=model; mock.choice=[dev];
          await run(connectBoard);
          check(studioReady() && !dirty,$("message").textContent);
          check($("keySource").textContent.startsWith(version===9?"v1.0 ":"V8 "), "release label");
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
          if(version===9) {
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
          forgetSettings();
        }
        return counts;
      },{pid,model});
      assert.deepEqual(counts,[450,33]);
      console.log(pid.toString(16),"450 changes, single-key / batched writes",counts);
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
