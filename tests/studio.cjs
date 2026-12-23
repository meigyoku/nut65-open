// Offline integration tests. Use an existing Playwright runtime with Chrome.
const {chromium} = require('playwright');
const {readFileSync, mkdirSync} = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {pathToFileURL} = require('node:url');
const root = path.join(__dirname, '..');
const out = path.join(root, 'build/driver');
const read = file => readFileSync(path.join(root, file));
mkdirSync(out, {recursive:true});

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'});
  try {
    const p = await browser.newPage({viewport:{width:1440,height:990}, reducedMotion:"reduce",offline:true});
    const errors = [];
    p.setDefaultTimeout(5000);
    p.on('pageerror',e=>errors.push(String(e)));
    p.on('console',m=>{ if (m.type()==="error") errors.push(m.text()); });
    p.on('request',r=>{if(r.url().startsWith('http')) errors.push(r.url());});
    await p.addInitScript({content:'(()=>{'+read('tests/driver.js').toString()+'\nwindow.rig={mock,keyboard};})();'});
    await p.goto(pathToFileURL(path.join(root,'NUT65.html')).href+'#zh-CN');
    const shot = name=>p.screenshot({path:path.join(out,name+'.png'),fullPage:true});
    const click = selector=>p.locator(selector).click();
    const tab = pane=>click('[aria-controls="'+pane+'Pane"]');
    const download = async selector=>{
      const complete = p.waitForEvent('download');
      await click(selector);
      const d = await complete;
      assert.equal(await d.failure(),null);
      return {name:d.suggestedFilename(),data:readFileSync(await d.path())};
    };
    const upload = async data=>p.setInputFiles('#fileInput',{name:'test.json',mimeType:'application/json',buffer: Buffer.from(typeof data==='string'? data : JSON.stringify(data))});
    await shot('desktop');
    assert.equal(await p.locator('#layers [aria-pressed=true]').getAttribute('data-layer'),'1');
    await click('#groups [data-group="功能"]');
    assert.equal(await p.locator('#choices [data-code="154"]').textContent(),'SysRq');
    const keySearch=p.locator('#keySearch');
    for (const [query,code] of [['Scroll Lock',71],['ExSel',164],['扩展选择',164],['KC_INTERNATIONAL_6',140],['聚焦',0x7e16]]) {
      await keySearch.fill(query);
      assert(await p.locator('#choices [data-code="'+code+'"]').isVisible(),query);
    }
    await click('#groups [data-group="常用"]');
    await tab('light');
    await click('#labels');
    assert.equal(await p.locator('#board.blank').count(),1);
    await click('#focus');
    await p.keyboard.press("Escape");
    assert.equal(await p.locator('body.big').count(),0);
    await click('#labels');
    await click('#downloads');
    await shot('download');
    for(const name of ['nut65-custom.json','nut65cu-custom.json','NUT65-Open-en.pdf','NUT65-Open-zh.pdf']) {
      const result = await download('[data-asset="'+name+'"]');
      assert.equal(result.name, name);
      assert(result.data.equals(read((name.endsWith('pdf')?'output/pdf/':'via/')+name)),name);
    }
    assert.equal(await p.locator('#center .via').getAttribute('href'),'https://usevia.app/');
    await click('#closeCenter');
    assert((await download('#help')).data.equals(read('output/pdf/NUT65-Open-zh.pdf')));
    console.log("Two VIA definitions and both manuals downloaded byte-for-byte, VIA URL and preview controls OK");
    for (const [variant,pid,index] of [['std',0xe51a,1],['cu',0xe545,2]]) {
      await click('[data-model="'+variant+'"]');
      await tab("light");
      await p.locator('#main').selectOption('0');
      await click('[data-mode="0"]');
      const darkBar=()=>p.evaluate(()=>stripLEDs.every(el=>el.style.getPropertyValue('--led')==='transparent'));
      assert(await darkBar(), 'dark main keeps synced strip dark');
      await click('[data-mode="1"]');
      await p.locator('#effect').selectOption('4');
      assert(!await darkBar(), 'independent strip can light with a dark main area');
      await p.locator('#effect').selectOption('12');
      assert(await darkBar(), 'independent effect 12 is off');
      await p.locator('#main').selectOption('13');
      await p.locator('#effect').selectOption('0');
      await click('[data-mode="2"]');
      await p.locator('#sample').fill('24');
      assert.equal(await p.evaluate(()=>stripLEDs.filter(el=>el.style.getPropertyValue('--led')==='#ff2727').length),19);
      if(variant==='cu') {
        assert.equal(await p.locator('.cu .indicator').count(),8);
        assert(await p.evaluate(()=>caps.every(k=>k.style.getPropertyValue('--lamp')==='transparent')));
        await shot('cu');
      }
      const backup = JSON.parse((await download('#export')).data);
      assert.equal(backup.productId,pid);
      assert.equal(backup.settings.mode,2);
      assert.equal(Object.keys(backup.settings).length,15);
      assert(!['music','sample','battery'].some(k=>k in backup.settings));
      const altered = {...backup,settings:{...backup.settings,socd:true,up:80,down:1,btDeep:254,main:5}};
      await upload(altered);
      await p.waitForFunction(()=>draft.down===1 && draft.socd);
      assert.deepEqual(JSON.parse((await download('#export')).data),altered);
      assert(await p.locator('#apply').isDisabled());
      await p.evaluate(({pid,index})=>{
        const device = window.rig.device=window.rig.keyboard(pid);
        device.model=index;
        window.rig.mock.choice=[device];
      },{pid,index});
      await click('#connect');
      // V4 connection now reads the layout, macros and settings automatically.
      await p.waitForFunction(()=>saved && !busy);
      assert.deepEqual(await p.evaluate(()=>[saved.down,draft.down,dirty,...window.rig.device.commands]),[40,1,true,0]);
      await click('#downloads');
      await click('#center section:first-of-type summary');
      assert.equal(JSON.parse((await download('#saveDevice')).data).settings.down,40);
      for(const bad of [{...backup,productId:pid===0xe51a?0xe545:0xe51a}, {...backup,format:'v3'},
        ...[{up:81},{up:2.5},{down:'1'},{socd:1},{mode:3},{main:46},{level:5},{rfDeep:4},{btLight:60,btDeep:1},{battery:1},{up:undefined}].map(v=>({...backup,settings:{...backup.settings,...v}})),
        JSON.parse(read('via/nut65-custom.json')),'{invalid','x'.repeat(65537)]) {
        await p.evaluate(()=>{$('fileMsg').textContent='';});
        await upload(bad);
        await p.waitForFunction(()=>$('fileMsg').textContent && $('fileMsg').classList.contains('error'));
        assert(await p.locator('#center').isVisible());
      }
      assert.deepEqual(JSON.parse((await download('#saveDraft')).data),altered);
      await click('#center section:first-of-type summary');
      await click('#closeCenter');
      assert.deepEqual(await p.evaluate(()=>window.rig.device.commands),[0]);
      await click('#apply');
      await p.waitForFunction(()=>saved && saved.down===1 && !busy);
      assert.deepEqual(await p.evaluate(()=>window.rig.device.commands),[0,0,1,0]);
      await click('#connect');
      console.log(variant, "profile roundtrip, 16 malformed/mismatched files rejected, applied explicitly and verified");
    }
    await click('[data-model=std]');
    await click('[data-mode="0"]');
    await p.evaluate(()=>{
      for(let i=0;i<46;++i){
        $("main").value=i; edit();
        if (draft.main!==i || caps.some(k=>!CSS.supports('color',k.style.getPropertyValue('--lamp')))) throw Error('main '+i);
      }
      $("main").value=13; $("mode").value=1;
      for(let i=0;i<=12;++i){
        $("effect").value=i; edit();
        if(draft.effect!==i || stripLEDs.some(k=>!CSS.supports('color',k.style.getPropertyValue('--led')))) throw Error('strip '+i);
      }
      setEditor(defaultSettings);
    });
    await p.locator('#main').selectOption('33');
    await p.locator('.key').first().click();
    assert(await p.evaluate(()=>caps[0].style.getPropertyValue('--lamp')!=='transparent' && caps.at(-1).style.getPropertyValue('--lamp')==='transparent'));
    await p.locator('#main').selectOption('13');
    assert(await p.evaluate(()=>paused));
    await click('#motion');
    await p.waitForFunction(()=>elapsed>.15);
    await click('#motion');
    const pausedAt = await p.evaluate(()=>elapsed);
    assert(await p.evaluate(()=>paused));
    for(const [width,height] of [[1280,768],[1024,840],[850,810],[768,1024],[390,844],[320,650]]) {
      await p.setViewportSize({width,height});
      for(const panel of ['input','sleep','key','macro','test','light']) {
        await tab(panel);
        const overflow = await p.evaluate(()=>[...document.querySelectorAll('.panel,body,#board')].filter(el=>el.scrollWidth>el.clientWidth+2).map(el=>el.id||el.tagName));
        assert.deepEqual(overflow,[],width+' '+panel);
        if(panel==='key') {
          const clipped=await p.evaluate(()=>{
            const errors=[];
            for (const group of $("groups").children) {
              if(group.dataset.group==="Any") continue;
              group.click();
              for (const b of $("choices").children) {
                if(b.scrollWidth>b.clientWidth+1 || b.scrollHeight>b.clientHeight+1) errors.push(b.textContent);
              }
            }
            chooseGroup("常用");
            return errors;
          });
          assert.deepEqual(clipped,[],width+' key labels');
        }
        if(width===1280 || width===390) await shot(width+'-'+panel);
      }
      await click('#downloads');
      assert(await p.evaluate(()=>$('center').scrollWidth<=$('center').clientWidth+1));
      await click('#center section:first-of-type summary');
      await click('#closeCenter');
    }
    assert.equal(await p.evaluate(()=>elapsed),pausedAt);
    assert.deepEqual(errors,[]);
    console.log("Offline HTML, all 46 main settings and 13 strip effects, click response, motion and 6 screen sizes OK");
  } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exit(1);});
