// SPDX-License-Identifier: GPL-2.0-or-later
// Render the release art from the same 67-switch layout as the printable guide.
// Run from the repository root with the Playwright setup in docs/BUILD.md.
const {chromium} = require('playwright');
const {pathToFileURL} = require('node:url');
const path = require('node:path');
const assert = require('node:assert/strict');

(async () => {
  const browser = await chromium.launch({executablePath: process.env.CHROME ||
    (process.platform === 'darwin' ? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' : undefined)});
  try {
    const page = await browser.newPage({offline:true,viewport:{width:1600,height:490}});
    await page.goto(pathToFileURL(path.resolve('docs/manual-en.html')).href);
    const count = await page.evaluate(async () => {
      const gradient = (id,colors,vertical=false) => `<linearGradient id="${id}" x2="${vertical?0:1}" y2="${vertical?1:0}">${colors.map((c,i)=>`<stop offset="${i/(colors.length-1)}" stop-color="${c}"/>`).join("")}</linearGradient>`;
      let sky='', keys='', lights='', n=0;
      const star = (x,y,r) => `<path d="M0 -1 Q.05 -.08 .76 0 Q.05 .08 0 1 Q-.05 .08 -.76 0 Q-.05 -.08 0 -1Z" transform="translate(${x} ${y}) scale(${r})" fill="#ffe3b8"/>`;
      for (let i=0;i<223;i++) {
        const x=i*1013%1597,y=i*73%487;
        if(x<620 && y>76 && y<385)continue;
        sky+=`<circle cx="${x}" cy="${y}" r="${.6+i%4*.32}" opacity="${.2+i%5*.12}" fill="#d2e8ff"/>`;
      }
      for(const p of [[62,64,8],[476,82,9],[609,164,12],[1412,428,12],[1494,375,6],[1103,56,8],[547,382,6]])sky+=star(...p);
      for(let i=0;i<10;i++) {
        sky+=`<path d="M-40 ${410+i*14} C310 ${560+i*14} 485 ${382+i*10} 691 ${88+i*21} S1250 ${-80+i*22} 1690 ${422+i*16}" fill="none" stroke="#818edc" stroke-width="1.25" opacity="${.34-i*.019}"/>`;
      }
      rows.forEach((row,r)=>{
        let x=0;
        row.split(' ').forEach((item,c)=>{
          const [label,u=1]=item.split(':');
          if(r===4 && c===6)x+=30;
          const w=u*60-5;
          const hot=label==='Fn'||label==='Esc', space=label==='Space';
          const tint=hot?'#2b2233':space?'#dbddff':`hsl(${263-x*.087} 88% 83%)`;
          keys+=`<g transform="translate(${x+2.5},${r*60+2.5})">
            <rect y="2.5" width="${w}" height="54" rx="8" fill="#070e26"/>
            <rect width="${w}" height="53" rx="8" fill="url(#${hot?'gold':'base'})" stroke="${hot?'#fcd694':'#8996c6'}" stroke-width="1.3"/>
            <rect x="4" y="2" width="${w-8}" height="44" rx="6" fill="url(#${hot?'honey':space?'lilac':'cap'})"/>
            ${space ? '<path transform="translate(180 23)" d="M6 -10a11 11 0 1 0 5 16A12 12 0 0 1 6 -10" fill="#fff1c8"/>'+star(196,17,5)
              :`<text x="${w/2}" y="31" font-size="${label.length>4?14.8:label.length>1?17:21}" text-anchor="middle" fill="${tint}" font-weight="600">${label}</text>`}
          </g>`;
          x+=u*60;n++;
        });
      });
      for(let i=0;i<80;i++) lights+=`<rect x="${22+i*12}" y="363" width="10" height="7" rx="1.8" fill="hsl(${273-i*1.18} 100% 79%)"/>`;
      document.head.innerHTML='<style>*{margin:0}body{overflow:hidden;background:#0d1023}svg{font-family:"Helvetica Neue",Arial,sans-serif;display:block}</style>';
      document.body.innerHTML=`<svg viewBox="0 0 1600 490" xmlns="http://www.w3.org/2000/svg">
      <defs>
        <radialGradient id="sky" cx=".68" cy=".8" r=".8"><stop stop-color="#393d82"/><stop offset=".65" stop-color="#161b3a"/><stop offset="1" stop-color="#0b1022"/></radialGradient>
        ${gradient('glow',['#b584ff','#8caaff','#61e8ed'])}
        ${gradient('rim',['#565583','#c4bdee','#6871a4','#7886b9','#b9caea','#69729f'])}
        ${gradient('case',['#393e62','#252c48','#0f1730','#19233e','#334367'])}
        ${gradient('base',['#61739a','#1a2344'],true)}
        ${gradient('cap',['#344169','#1e2744'],true)}
        ${gradient('lilac',['#52548d','#383968'],true)}
        ${gradient('gold',['#ffd99f','#af7361'],true)}
        ${gradient('honey',['#ffe6b5','#efb681'],true)}
        <filter id="soft" x="-.25" width="1.5" y="-5" height="11"><feGaussianBlur stdDeviation="12"/></filter>
      </defs>
      <rect width="1600" height="490" fill="url(#sky)"/>${sky}
      <g transform="translate(78,127)">
        <path d="M0 0 9 -23H19L10 0ZM14 0 23 -23H33L24 0ZM28 0 37 -23H47L38 0Z" fill="url(#glow)"/>
        <text x="66" font-size="26" font-weight="650" letter-spacing="5" fill="#c6dcff">NUT65 OPEN</text>
      </g>
      <text x="66" y="291" font-family="Baskerville,Georgia,serif" font-style="italic" font-size="150" letter-spacing="-5" fill="#fff5de">Nocturne</text>
      <text x="79" y="367" fill="#efc389" font-family="Menlo,monospace" letter-spacing="2" font-size="26">V9 RC1</text>
      <path d="M223 359h48" stroke="#7885b4" stroke-width="2"/>
      <text x="296" y="367" font-size="25" fill="#c8d4f7" letter-spacing="2.5">STANDARD + CU</text>
      <g transform="matrix(.835 -.124 .158 .787 655 152)">
        <rect y="58" width="1004" height="355" rx="30" fill="#030817" opacity=".63" filter="url(#soft)"/>
        <rect y="10" width="1004" height="375" rx="24" fill="url(#case)" stroke="#7a88a7" stroke-width="2"/>
        <rect width="1004" height="356" rx="23" fill="url(#rim)" stroke="#c7d0ec" stroke-width="3"/>
        <rect x="5" y="5" width="994" height="346" rx="20" fill="url(#case)" stroke="#20283e"/>
        <rect x="14" y="14" width="976" height="320" rx="13" fill="#061023"/>
        <rect x="23" y="24" width="958" height="298" fill="url(#glow)" rx="8" opacity=".68"/>
        <rect x="21" y="363" width="962" height="11" rx="6" fill="url(#glow)" filter="url(#soft)"/>${lights}
        <g transform="translate(22 21)">${keys}</g>
      </g></svg>`;
      await document.fonts.ready;
      return n;
    });
    assert.equal(count,67);
    await page.screenshot({path:'docs/nocturne.png'});
  } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
