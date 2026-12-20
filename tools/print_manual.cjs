// Render the same editable guides that ship with the source tree.
const { chromium } = require('playwright');
const { mkdirSync } = require('node:fs');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const root = path.resolve(__dirname, '..');
const output = path.join(root, 'output', 'pdf');
const executablePath = process.env.CHROME ||
  (process.platform === 'darwin' ? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' : undefined);

(async () => {
  mkdirSync(output, {recursive: true});
  const browser = await chromium.launch({executablePath});
  try {
    for (const lang of ['en', 'zh']) {
      const page = await browser.newPage({offline: true});
      await page.emulateMedia({media: 'print'});
      await page.goto(pathToFileURL(path.join(root, 'docs', 'manual-' + lang + '.html')).href);
      const gaps = await page.evaluate(async () => {
        await document.fonts.ready;
        if (document.querySelectorAll('.board svg').length !== 2 ||
            document.querySelectorAll('[data-led] i').length !== 320)
          throw Error('Incomplete keyboard or LED diagrams');
        for (const a of document.querySelectorAll('a[href^="#"]'))
          if (!document.querySelector(a.hash)) throw Error('Missing target ' + a.hash);
        return [...document.querySelectorAll('section')].map(section => {
          if (section.scrollWidth > section.clientWidth || section.scrollHeight > section.clientHeight + 1)
            throw Error('Overflow on ' + section.id);
          const footer = section.querySelector('footer');
          return Math.floor(footer.getBoundingClientRect().top -
                            footer.previousElementSibling.getBoundingClientRect().bottom);
        });
      });
      console.log(lang, 'page footer gaps in px', gaps);
      if (gaps.length !== 8 || gaps.some(gap => gap < 12)) throw Error('Check ' + lang + ' pagination');
      await page.pdf({path: path.join(output, 'NUT65-Open-' + lang + '.pdf'),
                      printBackground: true, preferCSSPageSize: true, format: 'A4'});
      await page.close();
    }
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
