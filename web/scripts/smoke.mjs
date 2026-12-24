// Tries, in a real browser on the built site, the things a reader does that no unit test reaches:
// editing the Python or the TypeScript and running it, a lecture made from a course, a handout, a video of a run,
// two runs side by side, and the player on a phone.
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

const PHONE = { viewport: { width: 393, height: 660 }, hasTouch: true, isMobile: true };

async function check(name, body, settings = {}) {
  if (!name.includes(only)) return;
  const context = await browser.newContext({ viewport: { width: 1600, height: 1000 }, serviceWorkers: 'block', acceptDownloads: true, ...settings });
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

await check('editor: TypeScript runs, and an error names its line', async (page) => {
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('.ap-tabs [data-lang=typescript]');
  await page.click('.ap-edit');
  await page.waitForSelector('.ap-editor .cm-content');
  await page.click('.ap-edit-run');
  await ran(page);
  expect((await status(page)).startsWith('Recorded'), `the run said: ${await status(page)}`);
  await page.click('[data-do=forward]');
  await page.click('[data-do=forward]');
  await page.waitForSelector('.cm-line.ap-current');
  const source = await page.evaluate(() => Array.from(document.querySelectorAll('.ap-source[data-lang=typescript] .line'), (line) => line.textContent).join('\n'));
  const broken = source.replace('    end -= 1;\n', '    end -= 1;\n    if (end === 8) a.swap(0, 99);\n');
  expect(broken !== source, 'the TypeScript of bubble sort is not as this check expects');
  await page.click('.cm-content');
  await page.keyboard.press('Control+a');
  await page.keyboard.insertText(broken);
  await page.keyboard.press('Control+Enter');
  await page.waitForFunction(() => /^Line \d/.test(document.querySelector('.ap-edit-status')?.textContent ?? ''), null, { timeout: 60000 });
  const said = await status(page);
  expect(/^Line \d+: RangeError/.test(said) && said.includes('steps before it'), `the run said: ${said}`);
  expect((await page.textContent('.cm-line.ap-failed')).includes('a.swap(0, 99)'), 'the failing line is not marked');
  // The Python beside it is untouched: its own source, and no editor.
  await page.click('.ap-tabs [data-lang=python]');
  expect(await page.evaluate(() => !document.querySelector('.ap-source[data-lang=python]').hidden && document.querySelector('.ap-editor').hidden), 'the Python tab does not show its source');
  expect((await page.textContent('.ap-edit')) === 'Edit and run', 'the Python tab does not offer to edit');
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
  await page.goto(`${origin}/lecture/`);
  await page.waitForSelector('.lecture-stops li');
  expect(!(await page.isVisible('.lecture-keep')), 'a lecture that is the reader\'s own offers to be made so');
});

await check('compare: both runs keep the same step', async (page) => {
  await page.goto(`${origin}/compare/`);
  await page.click('[data-both=play]');
  const steps = () => page.evaluate(() => Array.from(document.querySelectorAll('algo-player'), (player) => player.progress));
  let most = 0;
  for (let k = 0; k < 16; k++) {
    await page.waitForTimeout(500);
    const [a, b] = await steps();
    if (a.playing && b.playing) expect(a.step === b.step, `one is at step ${a.step}, the other at ${b.step}`);
    most = Math.max(most, a.step);
  }
  expect(most > 5, `after eight seconds the runs are at step ${most}`);
});

const box = (page, selector) => page.evaluate((q) => {
  const { top, bottom, left, width, height } = document.querySelector(q).getBoundingClientRect();
  return { top, bottom, left, width, height };
}, selector);

for (const [name, offered] of [['given by the browser', true], ['where the browser has none to give', false]]) {
  await check(`phone: full screen ${name}`, async (page) => {
    // An iPhone has no full screen for anything but a video.
    if (!offered) await page.addInitScript(() => { delete Element.prototype.requestFullscreen; });
    await page.goto(`${origin}/topics/sorting/quicksort/`);
    await loaded(page);
    await page.click('[data-do=full]');
    await page.waitForSelector('algo-player.ap-full');
    await page.waitForTimeout(400);
    const [player, stage, buttons] = [await box(page, 'algo-player'), await box(page, '.ap-stage'), await box(page, '.ap-transport')];
    const window = await page.evaluate(() => ({ width: innerWidth, height: innerHeight }));
    expect(player.top === 0 && player.width === window.width && player.height === window.height, `the player takes ${player.width} by ${player.height}`);
    expect(stage.height > 0.4 * window.height, `the animation is ${stage.height} pixels high`);
    expect(buttons.bottom <= window.height, 'the buttons are off the screen');
    await page.click('[data-do=full]');
    await page.waitForSelector('algo-player:not(.ap-full)');
  }, PHONE);
}

await check('phone: full screen held sideways', async (page) => {
  await page.goto(`${origin}/topics/sorting/quicksort/`);
  await loaded(page);
  await page.click('[data-do=full]');
  await page.waitForSelector('algo-player.ap-full');
  await page.waitForTimeout(400);
  const [stage, code, buttons] = [await box(page, '.ap-stage'), await box(page, '.ap-code'), await box(page, '.ap-transport')];
  expect(stage.height > 150 && code.left >= stage.left + stage.width && buttons.bottom <= 370, `stage ${JSON.stringify(stage)}, code ${JSON.stringify(code)}, buttons ${JSON.stringify(buttons)}`);
}, { ...PHONE, viewport: { width: 740, height: 370 } });

// The narrowest phones, and a wide font in place of the page's own: captions wrap differently on every device.
for (const [width, font] of [[320, ''], [393, ''], [360, 'monospace']]) {
  await check(`phone: the buttons stay put, ${width} pixels wide${font && `, ${font}`}`, async (page) => {
    for (const topic of ['graphs/dijkstra', 'sorting/bubble-sort']) {
      await page.goto(`${origin}/topics/${topic}/`);
      if (font) await page.addStyleTag({ content: `* { font-family: ${font} !important; }` });
      await loaded(page);
      await page.evaluate(() => document.fonts.ready);
      // Turning the phone measures the captions again, now with the font above.
      await page.setViewportSize({ width: 660, height: width });
      await page.waitForTimeout(200);
      await page.setViewportSize({ width, height: 660 });
      await page.waitForTimeout(300);
      const at = (await box(page, '.ap-buttons')).top;
      for (let k = 0; k < 40; k++) {
        await page.evaluate(() => document.querySelector('algo-player').command('forward'));
        const now = (await box(page, '.ap-buttons')).top;
        expect(Math.abs(now - at) < 1, `${topic}, step ${k + 1}: the buttons moved by ${now - at} pixels`);
      }
    }
  }, { ...PHONE, viewport: { width, height: 660 } });
}

await check('phone: nothing typed into is small enough to zoom', async (page) => {
  await page.goto(`${origin}/topics/graphs/dijkstra/`);
  await loaded(page);
  await page.click('.ap-edit');
  await page.waitForSelector('.cm-content');
  const small = () => page.evaluate(() => Array.from(document.querySelectorAll('input:not([type=range], [type=checkbox]), select, textarea, .cm-content'))
    .filter((field) => parseFloat(getComputedStyle(field).fontSize) < 16).map((field) => field.className || field.id || field.name));
  expect((await small()).length === 0, `small: ${await small()}`);
  for (const path of ['', 'compare/', 'lecture/', 'handout/']) {
    await page.goto(`${origin}/${path}`);
    expect((await small()).length === 0, `small on /${path}: ${await small()}`);
  }
}, PHONE);

await check('phone: two quick taps on a control do not zoom', async (page) => {
  for (const path of ['topics/graphs/dijkstra/', 'compare/', 'lecture/']) {
    await page.goto(`${origin}/${path}`);
    if (path.startsWith('topics')) await loaded(page);
    const zooms = await page.$$eval('button', (all) => all.filter((b) => getComputedStyle(b).touchAction !== 'manipulation').map((b) => b.className || b.textContent));
    expect(zooms.length === 0, `on /${path}: ${zooms}`);
  }
}, PHONE);

await check('phone: Run stays on screen when the keyboard opens', async (page) => {
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('.ap-edit');
  await page.waitForSelector('.cm-content');
  await page.locator('.cm-line').nth(2).click();
  // What an iPhone does: the page is scrolled until the bar is off the top, and the keyboard takes the lower half.
  await page.evaluate(() => scrollBy({ top: document.querySelector('.ap-edit-bar').getBoundingClientRect().top + 30, behavior: 'instant' }));
  await page.setViewportSize({ width: 393, height: 420 });
  await page.waitForTimeout(900);
  const [run, line] = [await box(page, '.ap-edit-run'), await box(page, '.cm-activeLine, .cm-line:nth-child(3)')];
  expect(run.top >= 40, `Run is at ${run.top}`);
  expect(line.bottom < 420, `the line being typed is at ${line.bottom}`);
}, PHONE);

// An iPhone's keyboard covers the page without changing its height, and slides in over several steps. The page
// only learns of it from visualViewport, which is played here.
const TOUCH = { hasTouch: true, isMobile: true };
for (const [name, size, left] of [['upright', { width: 402, height: 874 }, 566], ['sideways', { width: 874, height: 402 }, 238]]) {
  await check(`phone: the code and Run are in sight when the keyboard opens, ${name}`, async (page) => {
    await page.addInitScript(() => {
      const seen = Object.assign(new EventTarget(), { height: innerHeight, offsetTop: 0, offsetLeft: 0, scale: 1 });
      Object.defineProperty(seen, 'width', { get: () => innerWidth });
      Object.defineProperty(window, 'visualViewport', { value: seen });
      window.slide = async (to) => {
        const from = seen.height;
        for (let k = 1; k <= 8; k++) {
          seen.height = from + ((to - from) * k) / 8;
          seen.dispatchEvent(new Event('resize'));
          await new Promise((done) => setTimeout(done, 30));
        }
      };
    });
    const inSight = async (when) => {
      await page.waitForTimeout(1300);
      const [run, line] = await page.evaluate(() => {
        const at = document.querySelector('algo-player .cm-cursor-primary').getBoundingClientRect();
        const run = document.querySelector('.ap-edit-run').getBoundingClientRect();
        return [{ top: run.top, bottom: run.bottom }, { top: at.top, bottom: at.bottom }];
      });
      const free = left - (name === 'upright' ? 100 : 57); // what Safari's own buttons leave above the keyboard
      expect(line.top >= 0 && line.bottom <= free, `${when}, the line is at ${line.top} to ${line.bottom}, of ${free}`);
      if (name === 'upright') expect(run.top >= 50 && run.bottom <= free, `${when}, Run is at ${run.top} to ${run.bottom}`);
    };
    await page.goto(`${origin}/topics/sorting/bubble-sort/#lang=typescript`);
    await loaded(page);
    await page.click('.ap-edit');
    await page.waitForSelector('.cm-content');
    await page.evaluate((to) => window.slide(to), left);
    await inSight('after Edit and run');

    // The keyboard is put away, the page scrolled until the code is low on the screen, and a line tapped there.
    await page.evaluate(async (to) => {
      document.activeElement.blur();
      await window.slide(to);
      const code = document.querySelector('.ap-edit-code').getBoundingClientRect();
      scrollBy({ top: code.top - to + 150, behavior: 'instant' });
    }, size.height);
    await page.waitForTimeout(200);
    const { x, y } = await page.evaluate(() => {
      const line = document.querySelectorAll('.cm-line')[4].getBoundingClientRect();
      return { x: line.left + 60, y: line.top + 8 };
    });
    await page.touchscreen.tap(x, y);
    await page.evaluate((to) => window.slide(to), left);
    await inSight('after a tap low on the screen');

    // Safari's bar comes and goes as the reader scrolls: the page is theirs, and stays where they put it.
    await page.evaluate(() => scrollBy({ top: -200, behavior: 'instant' }));
    const before = await page.evaluate(() => scrollY);
    await page.evaluate((to) => window.slide(to), left - 50);
    await page.waitForTimeout(1300);
    expect(await page.evaluate(() => scrollY) === before, 'the page moved by itself while the reader scrolled');
  }, { ...TOUCH, viewport: size });
}

await check('predict: the question leaves the picture in view', async (page) => {
  await page.goto(`${origin}/topics/sorting/quicksort/`);
  await loaded(page);
  await page.click('.ap-quiz-toggle');
  for (let k = 0; k < 40 && !(await page.isVisible('.ap-quiz-card')); k++) await page.click('[data-do=forward]');
  const [stage, card] = [await box(page, '.ap-stage'), await box(page, '.ap-quiz-card')];
  expect(card.top >= stage.bottom, `the card starts ${stage.bottom - card.top} pixels up the stage`);
  await page.click('.ap-quiz-stop');
  expect(!(await page.isVisible('.ap-quiz-card')), 'the card did not close');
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

/** Make a film of the first steps of a topic with the dialog's settings, and return the file. */
async function film(page, topic, settings) {
  await page.goto(`${origin}/topics/${topic}/`);
  await loaded(page);
  await page.click('[data-do=film]');
  await page.waitForSelector('.ap-film[open]');
  await page.fill('.ap-film [name=to]', '12');
  for (const [name, value] of Object.entries(settings)) await page.selectOption(`.ap-film [name=${name}]`, value);
  const [download] = await Promise.all([page.waitForEvent('download', { timeout: 240000 }), page.click('.ap-film-make')]);
  const path = await download.path();
  const name = download.suggestedFilename();
  // The player is as it was: the stage back in its place and at its step.
  expect(await page.evaluate(() => document.querySelector('.ap-stage').getAttribute('style') === null), 'the stage was not put back');
  if (process.env.SMOKE_KEEP) await download.saveAs(resolve(process.env.SMOKE_KEEP, `${Object.values(settings).join('-')}-${name}`));
  return { name, size: statSync(path).size, head: readFileSync(path).subarray(0, 12).toString('latin1') };
}

const BEGINS = {
  gif: (head) => head.startsWith('GIF89a'),
  mp4: (head) => head.slice(4, 8) === 'ftyp',
  webm: (head) => head.startsWith('\x1a\x45\xdf\xa3'),
};

for (const [name, settings] of [
  ['mp4', { format: 'mp4' }],
  ['gif', { format: 'gif' }],
  ['mp4, large and light', { format: 'mp4', height: '1080', theme: 'projector' }],
]) {
  await check(`film: a short ${name}`, async (page) => {
    const file = await film(page, 'sorting/bubble-sort', settings);
    // A browser with no H.264 encoder records the run as it plays instead, into whatever container
    // it has: that is the player doing what it should, so it passes here too.
    const kind = file.name.split('.').pop();
    if (kind !== settings.format) console.log(`      (no H.264 encoder here: the run was recorded as ${kind})`);
    expect(kind === settings.format || (settings.format === 'mp4' && kind === 'webm'), `the file is ${file.name}`);
    expect(file.size > 20000, `the file is only ${file.size} bytes`);
    expect(BEGINS[kind](file.head), `the file does not begin as a ${kind} does`);
  });
}

await check('film: recorded as it plays where no video can be encoded', async (page) => {
  await page.addInitScript(() => delete window.VideoEncoder);
  const file = await film(page, 'sorting/bubble-sort', { format: 'mp4' });
  const kind = file.name.split('.').pop();
  expect(['webm', 'mp4'].includes(kind) && BEGINS[kind](file.head), `the file is ${file.name}`);
  expect(file.size > 20000, `the file is only ${file.size} bytes`);
});

await browser.close();
server.close();
if (failed > 0) {
  console.log(`${failed} failed`);
  process.exit(1);
}
