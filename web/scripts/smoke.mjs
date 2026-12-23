// Tries, in a real browser on the built site, the things a reader does that no unit test reaches:
// editing the Python and running it, a lecture made from a course, a handout, and a video of a run.
// Each check prints a line; the script exits with 1 if any fails.
//
//   npm run build && node scripts/smoke.mjs            every check
//   node scripts/smoke.mjs editor                      only the checks whose name contains "editor"

import { readFileSync, statSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

import { serve } from './audit.mjs';

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const only = process.argv[2] ?? '';
const experiments = JSON.parse(readFileSync(resolve(web, '..', 'catalog', 'experiments.json'), 'utf8')).experiments;

const server = await serve();
const origin = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch();
let failed = 0;

function expect(condition, message) {
  if (!condition) throw new Error(message);
}

async function check(name, body) {
  if (!name.includes(only)) return;
  const context = await browser.newContext({ viewport: { width: 1600, height: 1000 }, serviceWorkers: 'block', acceptDownloads: true });
  const page = await context.newPage();
  const errors = [];
  page.on('pageerror', (error) => errors.push(error.message));
  page.on('console', (message) => message.type() === 'error' && errors.push(message.text()));
  const began = Date.now();
  try {
    await body(page);
    expect(errors.length === 0, `errors in the console: ${errors.slice(0, 3).join(' | ')}`);
    console.log(`ok    ${name} (${((Date.now() - began) / 1000).toFixed(1)} s)`);
  } catch (error) {
    failed += 1;
    console.log(`FAIL  ${name}: ${error.message.split('\n')[0]}`);
  }
  await context.close();
}

const loaded = (page) => page.waitForFunction(() => document.querySelector('algo-player')?.progress?.length > 0, null, { timeout: 60000 });
const status = (page) => page.textContent('.ap-edit-status');
const ran = (page) =>
  page.waitForFunction(() => /^(Recorded|Line \d|Your code ran|Stopped|[A-Za-z]+Error)/.test(document.querySelector('.ap-edit-status')?.textContent ?? ''), null, { timeout: 120000 });

await check('editor: an experiment changes the run', async (page) => {
  const topic = 'sorting/quicksort';
  const experiment = experiments[topic][0];
  await page.goto(`${origin}/topics/${topic}/`);
  await loaded(page);
  const before = await page.evaluate(() => document.querySelector('algo-player').progress.length);
  await page.click('.ap-tabs [data-lang=python]');
  await page.click('.ap-edit');
  await page.waitForSelector('.ap-editor .cm-content');
  await page.click('.ap-tries > summary');
  await page.click('.ap-tries li:first-child button');
  expect((await page.textContent('.ap-editor .cm-content')).includes(experiment.replace.split('\n')[0].trim()), 'the change was not made in the editor');
  await page.click('.ap-edit-run');
  await ran(page);
  expect((await status(page)).startsWith('Recorded'), `the run said: ${await status(page)}`);
  const after = await page.evaluate(() => document.querySelector('algo-player').progress);
  expect(after.input === 'custom' && after.length > 0 && after.length !== before, `steps before ${before}, after ${after.length}`);
  await page.click('[data-do=forward]');
  await page.click('[data-do=forward]');
  await page.waitForSelector('.cm-line.ap-current');
  await page.waitForTimeout(500);
  expect(await page.evaluate(() => (localStorage.getItem('algoviz.code.sorting/quicksort') ?? '').length > 100), 'the edit was not kept');
});

await check('editor: an error names its line and shows the steps before it', async (page) => {
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('.ap-tabs [data-lang=python]');
  await page.click('.ap-edit');
  await page.waitForSelector('.ap-editor .cm-content');
  const source = await page.evaluate(() => Array.from(document.querySelectorAll('.ap-source[data-lang=python] .line'), (line) => line.textContent).join('\n'));
  const broken = source.replace('        end -= 1\n', '        end -= 1\n        if end == 8: a.swap(0, 99)\n');
  expect(broken !== source, 'the source of bubble sort is not as this check expects');
  await page.click('.cm-content');
  await page.keyboard.press('Control+a');
  await page.keyboard.insertText(broken);
  await page.keyboard.press('Control+Enter');
  await ran(page);
  const said = await status(page);
  expect(/^Line \d+: IndexError/.test(said) && said.includes('steps before it'), `the run said: ${said}`);
  expect((await page.textContent('.cm-line.ap-failed')).includes('a.swap(0, 99)'), 'the failing line is not marked');
  await page.click('.ap-edit-reset');
  await page.click('.ap-edit');
  expect(await page.evaluate(() => !document.querySelector('.ap-source[data-lang=python]').hidden), 'the original source did not come back');
});

await check('lecture: a course is presented stop by stop', async (page) => {
  await page.goto(`${origin}/lecture/#course=data-structures&unit=1`);
  await page.waitForSelector('.lecture-stops li');
  const stops = await page.locator('.lecture-stops li').count();
  expect(stops > 1, `stops: ${stops}`);
  const frame = page.frameLocator('.lecture-frame');
  await frame.locator('algo-player .ap-stage canvas').waitFor({ timeout: 60000 });
  const first = await page.textContent('.lecture-name');
  await page.keyboard.press('PageDown');
  await page.waitForFunction((name) => document.querySelector('.lecture-name').textContent !== name, first);
  expect((await page.textContent('.lecture-where')).startsWith('Stop 2 of'), 'PageDown did not move to the second stop');
  await page.click('.lecture-keep');
  expect(await page.evaluate(() => JSON.parse(localStorage.getItem('algoviz.lecture')).stops.length) === stops, 'the lecture was not kept');
  expect(/#l=[A-Za-z0-9_-]+/.test(page.url()), 'the address does not hold the lecture');
  const link = page.url();
  await page.goto('about:blank');
  await page.goto(link);
  await page.waitForSelector('.lecture-stops li');
  expect((await page.locator('.lecture-stops li').count()) === stops, 'the link did not bring the lecture back');
});

await check('lecture: a topic page adds a stop', async (page) => {
  await page.goto(`${origin}/topics/graphs/dijkstra/`);
  await loaded(page);
  for (let k = 0; k < 5; k++) await page.click('[data-do=forward]');
  await page.click('.teach-add');
  const stop = await page.evaluate(() => JSON.parse(localStorage.getItem('algoviz.lecture')).stops[0]);
  expect(stop.topic === 'graphs/dijkstra' && stop.step === 5 && !!stop.input, `the stop kept: ${JSON.stringify(stop)}`);
  expect((await page.textContent('.teach-open')).includes('1 stop'), 'the link does not count the stop');
});

await check('handout: six frames and the code', async (page) => {
  await page.goto(`${origin}/handout/#topic=sorting/quicksort&lang=java`);
  await page.waitForFunction(() => !document.querySelector('.handout-print').disabled, null, { timeout: 120000 });
  const frames = await page.evaluate(() => Array.from(document.querySelectorAll('.handout-frames img'), (image) => image.naturalWidth));
  expect(frames.length === 6 && frames.every((width) => width > 400), `frames: ${frames}`);
  expect((await page.textContent('.handout-title')) === 'Quicksort', 'the title is missing');
  expect((await page.textContent('.handout-idea')).length > 100, 'the idea is missing');
  expect((await page.textContent('.handout-listing')).includes('static'), 'the Java source is missing');
  expect((await page.locator('.handout-costs li').count()) === 4, 'the costs are missing');
});

for (const [format, type, least] of [['mp4', 'video', 20000], ['gif', 'gif', 20000]]) {
  await check(`film: a short ${format}`, async (page) => {
    await page.goto(`${origin}/topics/sorting/bubble-sort/`);
    await loaded(page);
    await page.click('[data-do=film]');
    await page.waitForSelector('.ap-film[open]');
    await page.fill('.ap-film [name=to]', '12');
    await page.selectOption('.ap-film [name=format]', format);
    const [download] = await Promise.all([page.waitForEvent('download', { timeout: 240000 }), page.click('.ap-film-make')]);
    const path = await download.path();
    const size = statSync(path).size;
    // A browser with no H.264 encoder records the run as it plays instead, into whatever container
    // it has: that is the player doing what it should, so it passes here too.
    const name = download.suggestedFilename();
    const recorded = format === 'mp4' && name.endsWith('.webm');
    if (recorded) console.log('      (no H.264 encoder here: the run was recorded as WebM)');
    expect(name.endsWith(`.${format}`) || recorded, `the file is ${name}`);
    expect(size > least, `the ${type} is only ${size} bytes`);
    const head = readFileSync(path).subarray(0, 12).toString('latin1');
    const begins = format === 'gif' ? head.startsWith('GIF89a') : recorded ? head.startsWith('\x1a\x45\xdf\xa3') : head.slice(4, 8) === 'ftyp';
    expect(begins, `the file does not begin as a ${recorded ? 'webm' : format} does`);
    // The player is as it was: the stage back in its place and at its step.
    expect(await page.evaluate(() => document.querySelector('.ap-stage').getAttribute('style') === null), 'the stage was not put back');
    if (process.env.SMOKE_KEEP) await download.saveAs(resolve(process.env.SMOKE_KEEP, download.suggestedFilename()));
  });
}

await browser.close();
server.close();
if (failed > 0) {
  console.log(`${failed} failed`);
  process.exit(1);
}
