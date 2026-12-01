// SPDX-License-Identifier: GPL-3.0-or-later
// Renders an HTML page of the school book to PDF with Chromium (playwright).
const { chromium } = require('playwright');
(async () => {
  const [,, input, output] = process.argv;
  const b = await chromium.launch();
  const p = await b.newPage();
  await p.goto((input.startsWith("/") ? "file://" : "file://" + process.cwd() + "/") + input, { waitUntil: 'load' });
  await p.evaluate(() => document.fonts.ready);
  await p.pdf({ path: output, preferCSSPageSize: true, printBackground: true, tagged: true });
  await b.close();
})();
