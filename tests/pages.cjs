// SPDX-License-Identifier: GPL-2.0-or-later
// Serve output/NUT65.html on loopback, or check the fixed Pages URL with --live.
// Only a matching document can execute. Native HID stays disabled in both modes.
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {createServer} = require('node:http');
const {join} = require('node:path');
const {chromium} = require('playwright');
const read = file => readFileSync(join(__dirname, '..', file));
const studio = read('output/NUT65.html');
const mock = read('tests/driver.js').toString();
const site = 'https://meigyoku.github.io/nut65-open/';

async function checkPage(browser, url, fragment, lang, model) {
  const ctx = await browser.newContext({locale:'zh-CN', reducedMotion:'reduce', serviceWorkers:'block'});
  const errors = [];
  let loaded = false;
  try {
    // Verify the actual response before executing any script. Do not follow redirects.
    await ctx.route('**/*', async (route, req) => {
      try {
        assert(!loaded && req.method()==='GET' && req.isNavigationRequest() &&
          req.resourceType()==='document' && req.url().split('#')[0]===url, 'Unexpected network request');
        const response = await route.fetch({maxRedirects:0});
        assert.equal(response.status(), 200);
        assert.match(response.headers()['content-type'], /^text\/html/i);
        assert((await response.body()).equals(studio), 'Studio differs from output/NUT65.html');
        loaded = true;
        await route.fulfill({response, headers:{...response.headers(), 'permissions-policy':'hid=()'}});
      } catch (e) {
        errors.push(String(e));
        await route.abort();
      }
    });
    await ctx.routeWebSocket('**/*', socket => {
      errors.push('Unexpected WebSocket');
      return socket.close();
    });
    const init = model ? mock+'\nwindow.rig={mock,keyboard};' :
      'Object.defineProperty(navigator,"hid",{value:undefined});';
    await ctx.addInitScript({content:'(()=>{'+init+'})();'});
    const p = await ctx.newPage();
    p.setDefaultTimeout(5000);
    p.on('pageerror', e=>errors.push(String(e)));
    await p.goto(url+fragment, {timeout:45000}).catch(e=>{throw Error(errors.join('\n') || e.message);});
    assert(loaded);
    assert(await p.evaluate(()=>isSecureContext && Object.hasOwn(navigator,'hid') &&
      hid===navigator.hid && hid===window.rig?.mock), 'Unsafe or unmocked WebHID context');
    assert.equal(await p.locator('html').getAttribute('lang'), lang);
    assert.equal(await p.locator('.key').count(), 67);
    assert.equal(await p.locator('.brand small').textContent(), 'v1.2.1');
    if (!model) {
      assert(await p.locator('#connect').isDisabled());
      assert(await p.locator('#apply').isDisabled());
      assert.match(await p.locator('#message').textContent(), /WebHID/);
      assert.equal(await p.locator('#status').textContent(), 'Preview only');
    } else {
      assert.equal(await p.locator('#action').textContent(), lang==='en'?'Connect':'连接键盘');
      await p.evaluate(m=>{
        const device=rig.keyboard(m===1 ? 0xe51a : 0xe545, 13);
        device.model=m;
        rig.device=device;
        rig.mock.choice=[device];
      },model);
      await p.locator('#connect').click();
      await p.waitForFunction(()=>!busy && studioReady());
      assert.equal(await p.locator('#identity').textContent(),model===1?'4E36010D':'4E36020D');
      assert.match(await p.locator('#status').textContent(), /v1\.2/);
      await p.locator('[aria-controls="inputPane"]').click();
      await p.locator('#down').fill('3');
      assert.deepEqual(await p.evaluate(()=>rig.device.commands),[0]);
      await p.locator('#apply').click();
      await p.waitForFunction(()=>!busy && studioReady() && !dirty && saved.down===30);
      assert.deepEqual(await p.evaluate(()=>rig.device.commands),[0,0,1,0]);
      await p.locator('#connect').click();
      await p.locator('#downloads').click();
      for (const name of [model===1?'nut65-custom.json':'nut65cu-custom.json',
                          lang==='en'?'NUT65-Open-en.pdf':'NUT65-Open-zh.pdf']) {
        const pending=p.waitForEvent('download');
        await p.locator('[data-asset="'+name+'"]').click();
        const file=await pending;
        assert.equal(file.suggestedFilename(),name);
        assert(readFileSync(await file.path()).equals(read((name.endsWith('.pdf')?'output/pdf/':'via/')+name)),name);
      }
    }
    assert.deepEqual(errors,[]);
    console.log(fragment || 'default',lang,'67 keys',model ? 'mock v1.2 read, write, verify and PDF/VIA downloads OK' : 'WebHID fallback OK');
  } finally { await ctx.close(); }
}

(async()=>{
  const args=process.argv.slice(2);
  assert(args.length===0 || (args.length===1 && args[0]==='--live'), 'Usage: node tests/pages.cjs [--live]');
  const browser=await chromium.launch({
    executablePath:process.env.CHROME || (process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined),
    args:['--disable-blink-features=WebHID','--disable-background-networking']
  });
  let server;
  try {
    let url=site;
    if (!args.length) {
      server=createServer((req,res)=>{
        if (req.method!=='GET' || req.url!=='/nut65-open/') return res.writeHead(404).end();
        res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'}).end(studio);
      });
      await new Promise((resolve,reject)=>server.once('error',reject).listen(0,'127.0.0.1',resolve));
      url='http://127.0.0.1:'+server.address().port+'/nut65-open/';
    }
    await checkPage(browser,url,'','en',1);
    await checkPage(browser,url,'#zh-CN','zh-CN',2);
    await checkPage(browser,url,'#en','en',0);
    console.log(url,'byte match and document-only requests OK');
  } finally {
    await browser.close();
    server?.close();
  }
})().catch(e=>{console.error(e);process.exitCode=1;});
