// Tries, in a real browser on the built site, the things a reader does that no unit test reaches:
// editing the Python or the TypeScript and running it, a lecture made from a course, a handout, a video of a run,
// two runs side by side, a race, how a topic's work grows, the map and the reviews, sound, a live lecture,
// the algorithm of the day, points and badges, sharing a badge, finding what to use for a problem,
// and the player on a phone.
// Each check prints a line; the script exits with 1 if any fails.
//
//   npm run build && node scripts/smoke.mjs            every check
//   node scripts/smoke.mjs editor                      only the checks whose name contains "editor"
//   node scripts/smoke.mjs --groups=editor,phone       only these groups: the word before the colon in a name
//
// A build runs the groups that a change touches: see scripts/checks.mjs, which also lists the groups.

import { readFileSync, statSync, writeFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

import { serve } from './audit.mjs';
import { GROUPS } from './checks.mjs';
import { SERVICE, startService, up } from './service.mjs';

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const asked = process.argv[2] ?? '';
const groups = asked.startsWith('--groups=') ? asked.slice('--groups='.length).split(',') : null;
const only = groups ? '' : asked;
/** Whether a check of this name is to run. A group that checks.mjs does not list would never run in a build. */
function wanted(name) {
  const group = name.slice(0, name.indexOf(':'));
  if (!GROUPS.includes(group)) throw new Error(`"${group}" is not a group listed in scripts/checks.mjs`);
  return groups ? groups.includes(group) : name.includes(only);
}
const experiments = JSON.parse(readFileSync(resolve(web, '..', 'catalog', 'experiments.json'), 'utf8')).experiments;

const server = await serve();
const origin = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch();
let failed = 0;
/** The groups with a check that failed, written to the file named by --report= for checks.mjs to read. */
const failedGroups = new Set();

function expect(condition, message) {
  if (!condition) throw new Error(message);
}

const PHONE = { viewport: { width: 393, height: 660 }, hasTouch: true, isMobile: true };

async function check(name, body, settings = {}) {
  if (!wanted(name)) return;
  const context = await browser.newContext({ viewport: { width: 1600, height: 1000 }, serviceWorkers: 'block', acceptDownloads: true, ...settings });
  // The lecture page asks a service of its own whether live lectures are on (see /live). These checks
  // do not depend on the answer, or on the network: here it says no, except to the check that brings its own.
  // (A page that sends its cookie along is answered only by a service that names the page.)
  await context.route('https://live.visualalgorithms.org/**', (route) => route.fulfill({ status: 200, contentType: 'text/plain', headers: { 'Access-Control-Allow-Origin': route.request().headers().origin ?? '*', 'Access-Control-Allow-Credentials': 'true' }, body: 'off' }));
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
    failedGroups.add(name.slice(0, name.indexOf(':')));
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

const raced = (page, lanes) => page.waitForFunction((n) => document.querySelectorAll('.race-board tbody tr').length === n && !document.querySelector('#race-note').textContent.startsWith('Recording'), lanes, { timeout: 60000 });
/** The leaderboard as it reads: place, name, operations and how far, for each row. */
const leaderboard = (page) => page.evaluate(() => Array.from(document.querySelectorAll('.race-board tbody tr'), (tr) => Array.from(tr.children, (cell) => cell.textContent.trim())));

await check('race: three sorts run to the end, and the board is right', async (page) => {
  await page.goto(`${origin}/race/?group=sorting&who=sorting/insertion-sort,sorting/merge-sort,sorting/heapsort&shape=random&size=12&seed=3`);
  await raced(page, 3);
  expect((await leaderboard(page)).every(([place, , done]) => place === '–' && done === '0'), 'somebody leads before the start');
  await page.selectOption('#race-speed', '50');
  await page.click('[data-race=play]');
  await page.waitForTimeout(900);
  const middle = await leaderboard(page);
  expect(middle.some((row) => row[3].endsWith('%') && Number(row[2]) > 0), `after a second the board says ${JSON.stringify(middle)}`);
  await page.waitForFunction(() => document.querySelector('[data-race=play]').textContent === 'Race again', null, { timeout: 60000 });
  // What each lane's own recording holds, counted here and not by the page.
  const lanes = await page.evaluate(() => Array.from(document.querySelectorAll('.race-lane:not([hidden])'), (lane) => {
    const player = lane.querySelector('algo-player');
    const counted = ['array.compare', 'array.get', 'array.set', 'array.swap'];
    return { name: lane.querySelector('h2').textContent, done: player.progress.step === player.progress.length, count: player.model.events.filter((e) => counted.includes(e.op)).length };
  }));
  expect(lanes.length === 3 && lanes.every((lane) => lane.done), 'a lane did not reach its end');
  const expected = lanes.sort((a, b) => a.count - b.count).map((lane, k) => `${['1st', '2nd', '3rd'][k]} ${lane.name} ${lane.count} finished`);
  const board = (await leaderboard(page)).map((row) => row.join(' '));
  expect(board.join() === expected.join(), `the board says ${board}, the recordings ${expected}`);
  expect((await page.textContent('#race-said')).includes('finished 3rd'), 'the last finish was not announced');
});

await check('race: the usual winner loses a preset, and its link gives the same race', async (page) => {
  await page.goto(`${origin}/race/`);
  await raced(page, 4);
  await page.selectOption('#race-preset', { label: 'Quicksort at its worst: values already in order' });
  await page.waitForFunction(() => /shape=sorted/.test(location.search));
  await raced(page, 4);
  await page.click('[data-race=end]');
  const board = await leaderboard(page);
  expect(board[0][1] === 'Insertion sort' && board[3][1] === 'Quicksort', `the order was ${board.map((row) => row[1])}`);
  const link = page.url();
  const seen = () => page.evaluate(() => Array.from(document.querySelectorAll('.race-lane:not([hidden]) algo-player'), (player) => JSON.stringify(player.data)));
  const before = await seen();
  await page.goto('about:blank');
  await page.goto(link);
  await raced(page, 4);
  await page.click('[data-race=end]');
  expect(JSON.stringify(await leaderboard(page)) === JSON.stringify(board), 'the link gives another result');
  expect((await seen()).join() === before.join(), 'the link gives another input');
  expect((await page.inputValue('#race-preset')) !== 'custom', 'the link does not name its preset');
  // Every lane is at the step where it has done as much as the clock says.
  await page.focus('#race-scrub');
  await page.keyboard.press('Home');
  await page.click('[data-race=forward]');
  expect((await leaderboard(page)).every((row) => row[2] === '1'), 'one operation forward is not one operation in every lane');
});

await check('race: a lane whose run fails says so, and the others carry on', async (page) => {
  await page.route('**/arena.json', async (route) => {
    const groups = await (await route.fetch()).json();
    groups[0].topics.find((topic) => topic.id === 'sorting/merge-sort').source = 'export function run() { throw new Error("broken on purpose"); }';
    await route.fulfill({ json: groups });
  });
  await page.goto(`${origin}/race/`);
  await raced(page, 4);
  await page.click('[data-race=end]');
  const board = await leaderboard(page);
  expect(board[0].join(' ') === '1st Quicksort 100 finished' && board[3][1] === 'Merge sort' && board[3][3] === 'did not run', `the board says ${JSON.stringify(board)}`);
  expect((await page.innerText('.race-lanes')).includes('broken on purpose'), 'the lane does not say why');
});

const growth = async (page, topic) => {
  await page.goto(`${origin}/topics/${topic}/`);
  await loaded(page);
  await page.click('.growth > summary');
  await page.waitForFunction(() => /^Measured/.test(document.querySelector('.growth .try-status').textContent), null, { timeout: 60000 });
};

await check('growth: insertion sort is measured and its law named', async (page) => {
  await growth(page, 'sorting/insertion-sort');
  const read = () => page.evaluate(() => ({
    dots: document.querySelectorAll('.growth circle.lab-dot').length,
    curves: document.querySelectorAll('.growth .lab-book').length,
    rows: document.querySelectorAll('.growth .lab-table tbody tr').length,
    key: document.querySelector('.growth-key').textContent,
  }));
  const random = await read();
  expect(random.dots >= 6 && random.dots === random.rows, `${random.dots} dots, ${random.rows} rows`);
  expect(random.curves === 2 && /≈ [\d.]+ · n²/.test(random.key) && random.key.includes('the shape of O(n²)'), `the key says ${random.key}`);
  await page.selectOption('.growth-shape', 'sorted');
  await page.waitForFunction(() => /≈ [\d.]+ · n(?!²| log)/.test(document.querySelector('.growth-key li').textContent) && /^Measured/.test(document.querySelector('.growth .try-status').textContent), null, { timeout: 60000 });
  await page.selectOption('.growth-other', 'sorting/merge-sort');
  await page.waitForFunction(() => /Merge sort, measured: ≈ [\d.]+ · n log₂ n/.test(document.querySelector('.growth-key').textContent) && /^Measured/.test(document.querySelector('.growth .try-status').textContent), null, { timeout: 60000 });
});

await check('growth: a run can be stopped and carried on', async (page) => {
  await page.addInitScript(() => {
    // Hold the counts back a little, so that there is something to stop.
    const post = Worker.prototype.postMessage;
    Worker.prototype.postMessage = function (...given) { setTimeout(() => post.apply(this, given), 300); };
  });
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('.growth > summary');
  await page.waitForFunction(() => document.querySelectorAll('.growth .lab-table tbody tr').length >= 2);
  expect((await page.textContent('.growth .try-status')) === 'Running…', 'it does not say that it is running');
  await page.click('.growth-run');
  expect((await page.textContent('.growth .try-status')) === 'Stopped.', 'it did not stop');
  await page.waitForTimeout(800);
  const stopped = await page.locator('.growth .lab-table tbody tr').count();
  await page.click('.growth-run');
  await page.waitForFunction((n) => /^Measured/.test(document.querySelector('.growth .try-status').textContent) && document.querySelectorAll('.growth .lab-table tbody tr').length > n, stopped, { timeout: 60000 });
});

await check('phone: a race and a growth panel are no wider than 320 pixels', async (page) => {
  const wide = () => page.evaluate(() => document.documentElement.scrollWidth);
  for (const query of ['', '?group=matching&size=48', '?group=search-trees&shape=sorted&size=48&seed=999999']) {
    await page.goto(`${origin}/race/${query}`);
    await raced(page, 4);
    await page.click('[data-race=end]');
    expect((await wide()) <= 320, `the race page is ${await wide()} pixels wide${query && ` at ${query}`}`);
  }
  for (const topic of ['sorting/insertion-sort', 'strings/boyer-moore']) {
    await growth(page, topic);
    expect((await wide()) <= 320, `the page of ${topic} is ${await wide()} pixels wide`);
  }
}, { viewport: { width: 320, height: 640 }, hasTouch: true, isMobile: true });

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

await check('phone: a wide table scrolls by itself, not the page', async (page) => {
  await page.goto(`${origin}/topics/searching/compressed-posting-lists/`);
  await loaded(page);
  const [over, table] = await page.evaluate(() => {
    const box = document.querySelector('.lesson .table-scroll');
    return [document.documentElement.scrollWidth - document.documentElement.clientWidth, box.scrollWidth - box.clientWidth];
  });
  expect(over <= 0, `the page is ${over} pixels wider than the phone`);
  expect(table > 0, 'the table no longer needs to scroll: check another');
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
  // A browser that makes the page itself shorter for its keyboard, and scrolls the bar off the top.
  await page.evaluate(() => scrollBy({ top: document.querySelector('.ap-edit-bar').getBoundingClientRect().top + 30, behavior: 'instant' }));
  await page.setViewportSize({ width: 393, height: 420 });
  await page.waitForTimeout(900);
  const [run, line] = [await box(page, '.ap-edit-run'), await box(page, '.cm-activeLine, .cm-line:nth-child(3)')];
  expect(run.top >= 8, `Run is at ${run.top}`);
  expect(line.bottom < 420, `the line being typed is at ${line.bottom}`);
}, PHONE);

// Safari on an iPhone with its keyboard open, as recorded on iOS 26.4: the page keeps its size, and what is seen of
// it comes from visualViewport. The keyboard slides in up to 0.9 s after the tap. `pageTop` follows a scroll a frame
// or two later; `offsetTop` jumps about while rectangles do not count from it. A turned phone gives the page its
// new width half a second before the rest. Nor does Safari hold the page in place when something above changes height.
const UPRIGHT = { width: 402, height: 714, left: 404 };
const SIDEWAYS = { width: 750, height: 292, left: 170 };
for (const [name, held, language, wait] of [
  ['upright', UPRIGHT, 'typescript', 250],
  ['upright, late', UPRIGHT, 'python', 850],
  ['sideways', SIDEWAYS, 'python', 250],
  ['sideways, late', SIDEWAYS, 'typescript', 850],
]) {
  await check(`phone: the code and Run are in sight when the keyboard opens, ${name}`, async (page) => {
    await page.addInitScript(() => {
      let [above, wide, pageTop, behind] = [null, null, 0, 0]; // until played, as the page is
      const seen = Object.assign(new EventTarget(), { offsetLeft: 0, scale: 1 });
      const tall = () => above ?? innerHeight;
      Object.defineProperty(seen, 'width', { get: () => wide ?? document.documentElement.clientWidth });
      Object.defineProperty(seen, 'height', { get: tall });
      Object.defineProperty(seen, 'pageTop', { get: () => pageTop });
      Object.defineProperty(seen, 'offsetTop', { get: () => pageTop - behind });
      Object.defineProperty(window, 'visualViewport', { value: seen });
      const follow = () => setTimeout(() => {
        pageTop = scrollY;
        behind = Math.min(Math.max(behind, pageTop - (document.documentElement.clientHeight - tall())), pageTop);
        seen.dispatchEvent(new Event('scroll'));
      }, 35);
      addEventListener('scroll', follow);
      window.keyboard = async (to) => {
        const from = tall();
        for (let k = 1; k <= 4; k++) {
          above = from + ((to - from) * k) / 4;
          seen.dispatchEvent(new Event('resize'));
          follow();
          await new Promise((done) => setTimeout(done, 30));
        }
      };
      window.freeze = () => { wide = seen.width; dispatchEvent(new Event('orientationchange')); };
      window.turned = (to) => { [wide, above] = [null, to]; seen.dispatchEvent(new Event('resize')); follow(); };
      window.moves = 0;
      const scrollBy = window.scrollBy.bind(window);
      window.scrollBy = (...by) => { window.moves += 1; scrollBy(...by); };
    });
    const other = held === UPRIGHT ? SIDEWAYS : UPRIGHT;
    const keyboard = async (left) => {
      await page.evaluate(() => (window.moves = 0));
      await page.waitForTimeout(wait);
      await page.evaluate((to) => window.keyboard(to), left);
    };
    const inSight = async (when, now = held) => {
      await page.waitForTimeout(1500);
      const moves = await page.evaluate(() => window.moves);
      expect(moves <= 2, `${when}, the page moved itself ${moves} times`);
      const [run, line, code] = await page.evaluate(() => ['.ap-edit-run', 'algo-player .cm-cursor-primary', '.ap-edit-code'].map((name) => {
        const { top, bottom } = document.querySelector(name).getBoundingClientRect();
        return { top, bottom };
      }));
      const free = now.left;
      expect(line.top >= 0 && line.bottom <= free, `${when}, the line is at ${line.top} to ${line.bottom}, of ${free}`);
      expect(line.top >= code.top - 2 && line.bottom <= code.bottom + 2, `${when}, the line is scrolled out of the editor`);
      if (now === UPRIGHT) expect(run.top >= 0 && run.bottom <= free, `${when}, Run is at ${run.top} to ${run.bottom}`);
    };
    await page.goto(`${origin}/topics/sorting/bubble-sort/#lang=${language}`);
    await page.addStyleTag({ content: '* { overflow-anchor: none !important; }' });
    await loaded(page);
    await page.click('.ap-edit');
    await page.waitForSelector('.cm-content');
    await keyboard(held.left);
    await inSight('after Edit and run');

    // The keyboard is put away, the page scrolled until the code is low on the screen, and a line tapped there.
    await page.evaluate(async (to) => {
      document.activeElement.blur();
      await window.keyboard(to);
      const code = document.querySelector('.ap-edit-code').getBoundingClientRect();
      scrollBy({ top: code.top - to + 200, behavior: 'instant' });
    }, held.height);
    await page.waitForTimeout(200);
    const tapped = page.locator('.cm-line', { hasText: /swapped = [tT]rue/ }).first();
    const at = await page.evaluate(() => {
      const code = document.querySelector('.ap-edit-code').getBoundingClientRect();
      const lines = [...document.querySelectorAll('.cm-line')].map((line) => line.getBoundingClientRect());
      const last = lines.filter((line) => line.bottom <= Math.min(code.bottom, innerHeight)).at(-1);
      return { x: last.left + 60, y: last.top + 8 };
    });
    await page.touchscreen.tap(at.x, at.y);
    await keyboard(held.left);
    await inSight('after a tap low on the screen');

    // A reader who scrolls has the page, whatever the browser's bars do then.
    const finger = await page.context().newCDPSession(page);
    const y = held.left - 20;
    await finger.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x: 8, y }] });
    for (const by of [15, 40, 70]) await finger.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: 8, y: y - by }] });
    await finger.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    await page.evaluate(() => scrollBy({ top: -250, behavior: 'instant' }));
    await page.waitForTimeout(300);
    // Counted, not measured: the page may still be gliding from the finger.
    await page.evaluate(() => (window.moves = 0));
    await page.evaluate((to) => window.keyboard(to), held.left - 28);
    await page.waitForTimeout(1300);
    expect(await page.evaluate(() => window.moves) === 0, 'the page moved itself after the reader scrolled');

    // The phone is turned and turned back, with the keyboard open.
    for (const now of [other, held]) {
      await page.evaluate(() => { window.moves = 0; window.freeze(); });
      await page.setViewportSize({ width: now.width, height: now.height });
      await page.waitForTimeout(500);
      await page.evaluate((to) => window.turned(to), now.left);
      await inSight(`after turning to ${now.width} wide`, now);
    }

    // A run that fails early takes the panels above the editor away with it: Run and the message stay.
    await tapped.click();
    await page.keyboard.press('End');
    if (language === 'typescript') await page.keyboard.press('ArrowLeft');
    await page.keyboard.type('x');
    await page.waitForTimeout(3100);
    const run = () => page.evaluate(() => document.querySelector('.ap-edit-bar').getBoundingClientRect().top);
    await page.evaluate(() => scrollBy({ top: document.querySelector('.ap-edit-bar').getBoundingClientRect().top - 40, behavior: 'instant' }));
    await page.click('.ap-edit-run');
    await page.waitForFunction(() => /^Line/.test(document.querySelector('.ap-edit-status').textContent), null, { timeout: 60_000 });
    await page.waitForTimeout(900);
    const top = await run();
    expect(top >= 10 && top <= 60, `after Run, its bar is at ${top}`);
  }, { hasTouch: true, isMobile: true, viewport: { width: held.width, height: held.height } });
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

await check('invariant: what stays true is shown, and edited code that breaks it is told so', async (page) => {
  await page.goto(`${origin}/topics/sorting/insertion-sort/`);
  await loaded(page);
  expect(await page.isHidden('.ap-invariants'), 'the invariants are shown before they are asked for');
  await page.click('[data-do=invariant]');
  expect((await page.getAttribute('[data-do=invariant]', 'aria-pressed')) === 'true', 'the button does not show that it is on');
  const states = () => page.evaluate(() => Array.from(document.querySelectorAll('.ap-invariants li'), (item) => item.dataset.state));
  const walk = async () => {
    const seen = new Set();
    const length = await page.evaluate(() => document.querySelector('algo-player').progress.length);
    for (let step = 0; step <= length; step++) {
      await page.evaluate((to) => {
        const scrub = document.querySelector('.ap-scrub');
        scrub.value = String(to);
        scrub.dispatchEvent(new Event('input', { bubbles: true }));
      }, step);
      for (const state of await states()) seen.add(state);
      const why = await page.evaluate(() => document.querySelector('.ap-invariants li[data-state=broken] em')?.textContent);
      if (why) seen.why = why;
    }
    return seen;
  };
  const recorded = await walk();
  expect(recorded.has('holds') && !recorded.has('broken'), `on the recording the rule was: ${[...recorded].join(', ')}`);
  // Sort the wrong way round in an edited copy: the rule no longer holds, and the player says where.
  await page.click('.ap-tabs [data-lang=typescript]');
  await page.click('.ap-edit');
  await page.waitForSelector('.ap-editor .cm-content');
  const source = await page.evaluate(() => Array.from(document.querySelectorAll('.ap-source[data-lang=typescript] .line'), (line) => line.textContent).join('\n'));
  const wrong = source.replace('a.less(j, j - 1)', 'a.less(j - 1, j)');
  expect(wrong !== source, 'the TypeScript of insertion sort is not as this check expects');
  await page.click('.cm-content');
  await page.keyboard.press('Control+a');
  await page.keyboard.insertText(wrong);
  await page.keyboard.press('Control+Enter');
  await ran(page);
  expect((await status(page)).startsWith('Recorded'), `the run said: ${await status(page)}`);
  const edited = await walk();
  expect(edited.has('broken'), `on the edited run the rule was: ${[...edited].join(', ')}`);
  expect((edited.why ?? '').includes('is larger than'), `a broken rule does not say why: ${edited.why}`);
  // It is remembered for the next topic that has rules, and I turns it off.
  await page.goto(`${origin}/topics/searching/binary-search/`);
  await loaded(page);
  expect(!(await page.isHidden('.ap-invariants')), 'the choice was not remembered');
  await page.keyboard.press('i');
  expect(await page.isHidden('.ap-invariants'), 'I did not turn it off');
  // A topic with no rules has no button.
  await page.goto(`${origin}/topics/sorting/bogosort/`);
  await loaded(page);
  expect(await page.isHidden('[data-do=invariant]'), 'a topic with no rules offers to show them');
});

await check('sound: a step forward is heard, a jump along the slider is not', async (page) => {
  await page.addInitScript(() => {
    window.heard = [];
    const start = OscillatorNode.prototype.start;
    OscillatorNode.prototype.start = function (...when) {
      window.heard.push(this.frequency.value);
      return start.apply(this, when);
    };
  });
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  const heard = () => page.evaluate(() => window.heard.length);
  await page.click('[data-do=forward]');
  await page.click('[data-do=forward]');
  expect((await heard()) === 0, 'there was sound before it was turned on');
  await page.click('[data-do=sound]');
  expect((await page.getAttribute('[data-do=sound]', 'aria-pressed')) === 'true', 'the button does not show that sound is on');
  // Step 3 of this run swaps two values: two notes, the larger value the higher.
  await page.click('[data-do=forward]');
  await page.waitForFunction(() => window.heard.length === 2, null, { timeout: 5000 });
  const [low, high] = (await page.evaluate(() => window.heard)).sort((a, b) => a - b);
  expect(high > low * 1.5, `the two notes are ${low} and ${high} Hz`);
  await page.evaluate(() => {
    const scrub = document.querySelector('.ap-scrub');
    scrub.value = '40';
    scrub.dispatchEvent(new Event('input', { bubbles: true }));
  });
  expect((await heard()) === 2, 'a jump along the slider made a sound');
  // It stays on for the next page in this tab, and M turns it off.
  await page.goto(`${origin}/topics/sorting/insertion-sort/`);
  await loaded(page);
  expect((await page.getAttribute('[data-do=sound]', 'aria-pressed')) === 'true', 'sound did not stay on for the next page');
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowRight');
  await page.waitForFunction(() => window.heard.length > 0, null, { timeout: 5000 });
  await page.keyboard.press('m');
  expect((await page.getAttribute('[data-do=sound]', 'aria-pressed')) === 'false', 'M did not turn the sound off');
  const before = await heard();
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowRight');
  await page.waitForTimeout(200);
  expect((await heard()) === before, 'there was sound after it was turned off');
});

await check('voice: the captions are said, and the run waits for the voice', async (page) => {
  // A voice that takes 700 ms over every caption, and keeps what it was given to say, and when.
  await page.addInitScript(() => {
    window.said = [];
    window.saidAt = [];
    let timer = 0;
    const voice = {
      speak(utterance) {
        window.said.push(utterance.text);
        window.saidAt.push(performance.now());
        timer = setTimeout(() => utterance.onend?.(new Event('end')), 700);
      },
      cancel() { clearTimeout(timer); },
      getVoices: () => [],
    };
    Object.defineProperty(window, 'speechSynthesis', { value: voice, configurable: true });
  });
  await page.goto(`${origin}/topics/sorting/bubble-sort/#speed=8`);
  await loaded(page);
  const at = () => page.evaluate(() => document.querySelector('algo-player').progress.step);
  // Without the voice, eight times normal speed gets through a dozen steps in a second.
  await page.click('[data-do=play]');
  await page.waitForTimeout(1000);
  await page.click('[data-do=play]');
  const quick = await at();
  expect(quick >= 8, `only ${quick} steps in a second at 8x`);
  await page.click('[data-do=start]');
  await page.click('[data-do=narrate]');
  expect((await page.getAttribute('[data-do=narrate]', 'aria-pressed')) === 'true', 'the button does not show that the voice is on');
  await page.click('[data-do=play]');
  await page.waitForFunction(() => window.said.length >= 4, null, { timeout: 20000 });
  await page.click('[data-do=play]');
  // By the page's own clock, not this script's: a busy machine is slow to press the button, and that is no fault of the player.
  const [slow, said, gaps] = [await at(), await page.evaluate(() => window.said), await page.evaluate(() => window.saidAt.slice(1).map((at, k) => Math.round(at - window.saidAt[k])))];
  expect(gaps.every((gap) => gap >= 650), `with a voice that takes 0.7 s a caption, the captions began ${gaps.join(', ')} ms apart`);
  expect(said.length === slow, `${slow} steps were shown and ${said.length} captions said`);
  await page.click('[data-do=forward]');
  const caption = await page.textContent('.ap-text');
  const last = await page.evaluate(() => window.said.at(-1));
  expect(last.length > 5 && caption.replace(/[^A-Za-z0-9]+/g, ' ').includes(last.split(' ')[0]), `the caption is "${caption}" and the voice said "${last}"`);
  await page.keyboard.press('n');
  expect((await page.getAttribute('[data-do=narrate]', 'aria-pressed')) === 'false', 'N did not turn the voice off');
});

await check('film: sound in the video, the captions as a file, and room for a voice', async (page) => {
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('[data-do=film]');
  await page.waitForSelector('.ap-film[open]');
  await page.fill('.ap-film [name=to]', '12');
  const seconds = async () => Number(/about (\d+) seconds/.exec(await page.textContent('.ap-film-estimate'))?.[1]);
  const plain = await seconds();
  await page.check('.ap-film [name=paced]');
  const paced = await seconds();
  expect(paced > plain * 1.5, `the film is ${plain} seconds, and ${paced} with room to say the captions`);
  await page.uncheck('.ap-film [name=paced]');
  await page.check('.ap-film [name=sound]');
  const [download] = await Promise.all([page.waitForEvent('download', { timeout: 240000 }), page.click('.ap-film-make')]);
  const film = readFileSync(await download.path());
  const sound = await page.getAttribute('.ap-film', 'data-sound');
  if (sound === 'true') {
    // The file names its tracks' kinds: "vide" for the pictures, "soun" for the sound.
    expect(film.includes('soun') && film.includes('vide'), 'the video has no sound track');
  } else {
    console.log('      (this browser cannot encode sound: the film is silent and says so)');
    expect((await page.textContent('.ap-film-estimate')).includes('silent'), 'a film without the sound that was asked for does not say so');
  }
  await page.waitForSelector('.ap-film-captions:not([hidden])');
  const [captions] = await Promise.all([page.waitForEvent('download'), page.click('.ap-film-captions')]);
  expect(captions.suggestedFilename().endsWith('.vtt'), `the captions file is ${captions.suggestedFilename()}`);
  const text = readFileSync(await captions.path(), 'utf8');
  const cues = text.split('\n\n').slice(1).filter((cue) => cue.includes('-->'));
  expect(text.startsWith('WEBVTT') && cues.length === 12, `the file has ${cues.length} captions for 12 steps`);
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

// -- what the reader has watched, the map and the reviews -------------------------------------------------

const PROGRESS = 'algoviz.progress';
const progressKept = (page) => page.evaluate((key) => JSON.parse(localStorage.getItem(key) ?? '{"watched":{},"quizzes":{}}'), PROGRESS);
const stepToEnd = (page) => page.evaluate(() => {
  const player = document.querySelector('algo-player');
  player.command('start');
  while (player.progress.step < player.progress.length) player.command('forward');
});

await check('progress: a run stepped to the end is ticked, a jump to the end is not', async (page) => {
  const line = () => page.textContent('.place-said');
  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await loaded(page);
  await page.click('.ap-stepno');
  await page.keyboard.press('End');
  await page.waitForFunction(() => document.querySelector('algo-player').progress.step === document.querySelector('algo-player').progress.length);
  await page.$eval('.ap-scrub', (scrub) => {
    for (const value of ['0', scrub.max]) {
      scrub.value = value;
      scrub.dispatchEvent(new Event('input', { bubbles: true }));
    }
  });
  expect((await line()) === 'Not watched yet.', `after a jump to the end: ${await line()}`);
  expect(Object.keys((await progressKept(page)).watched).length === 0, 'a jump to the end was kept');

  // Played, at the greatest speed, to the last step.
  await page.evaluate(() => {
    const player = document.querySelector('algo-player');
    player.command('start');
    player.setSpeed(Math.max(...Array.from(document.querySelectorAll('.ap-speed option'), (option) => Number(option.value))));
    player.command('resume');
  });
  await page.waitForFunction(() => /^Watched on/.test(document.querySelector('.place-said').textContent), null, { timeout: 120000 });
  expect((await line()).includes('Kept in this browser only'), 'the line does not say where it is kept');

  // The ticks lie over the lists: nothing may stand elsewhere than on a page without them.
  for (const [path, list] of [['', '.modules'], ['courses/', '.units']]) {
    const places = () => page.$$eval(`${list} li`, (items) => items.map((item) => { const b = item.getBoundingClientRect(); return [b.x, b.y + scrollY, b.width, b.height].map(Math.round).join(); }).join(' '));
    await page.goto(`${origin}/${path}`);
    await page.waitForSelector(`${list} li.watched a[href$="/topics/sorting/bubble-sort/"]`, { state: 'attached' });
    expect((await page.locator(`${list} li.watched:not(:has(a[href$="/topics/sorting/bubble-sort/"]))`).count()) === 0, `on /${path} another topic is ticked`);
    const ticked = await places();
    await page.$$eval(`${list} li.watched`, (items) => items.forEach((item) => { item.classList.remove('watched'); item.querySelector('.tick-said').remove(); }));
    expect((await places()) === ticked, `on /${path} the ticks move the list`);
  }
  expect(await page.evaluate(() => document.querySelector('.due') === null), 'the courses page has a line for reviews');
  await page.goto(`${origin}/`);
  expect(!(await page.isVisible('.due')), 'the home page speaks of reviews when none are due');

  await page.goto(`${origin}/topics/sorting/bubble-sort/`);
  await page.waitForFunction(() => /^Watched/.test(document.querySelector('.place-said').textContent));
  await page.click('.place-mark');
  expect((await line()) === 'Not watched yet.', 'undo did not take the mark back');
  await page.click('.place-mark');
  expect((await line()).startsWith('Watched on'), 'the topic could not be marked by hand');
});

await check('map: a search finds Dijkstra, and what comes before it', async (page) => {
  await page.goto(`${origin}/map/`);
  await page.waitForSelector('.map-side .map-next li');
  await page.fill('#map-find', 'dijkstra');
  await page.waitForSelector('#map-found li');
  expect((await page.textContent('#map-found li:first-child span')) === "Dijkstra's algorithm", 'the search does not put Dijkstra first');
  await page.click('#map-found li:first-child');
  expect((await page.textContent('.map-side h2')) === "Dijkstra's algorithm", 'the panel is not about Dijkstra');
  const chain = await page.$$eval('.map-chain a', (links) => links.map((link) => link.dataset.topic));
  expect(chain.includes('trees/binary-heap'), `before this: ${chain}`);
  expect(new URL(page.url()).hash === '#topic=graphs/dijkstra', `the address is ${page.url()}`);

  // The list has the same links: the ones needed directly are the first of the chain.
  const [direct, after] = [
    await page.$$eval('.map-chain li:has(small) a', (links) => links.map((link) => link.dataset.topic).sort().join()),
    await page.$$eval('.map-opens a', (links) => links.map((link) => link.dataset.topic).sort().join()),
  ];
  await page.click('[data-view=list]');
  const inList = (kind) => page.$$eval(`.map-list li[data-topic="graphs/dijkstra"] .map-${kind} a`, (links) => links.map((link) => /topics\/(.+)\/$/.exec(link.href)[1]).sort().join());
  expect(direct !== '' && (await inList('before')) === direct, `the list has ${await inList('before')} before it, the panel ${direct}`);
  expect(after !== '' && (await inList('after')) === after, `the list has ${await inList('after')} after it, the panel ${after}`);
  expect(!(await page.isVisible('#map')) && (await page.isVisible('.map-list')), 'the list is not in the place of the map');
  await page.click('[data-view=map]');

  // The address opens the same thing, and an address changed by hand is followed.
  await page.goto('about:blank');
  await page.goto(`${origin}/map/#topic=graphs/dijkstra`);
  await page.waitForFunction(() => document.querySelector('.map-side h2')?.textContent === "Dijkstra's algorithm");
  await page.evaluate(() => { location.hash = '#course=data-structures'; });
  await page.waitForFunction(() => document.querySelector('.map-side h2')?.textContent === 'Data structures');
  expect((await page.locator('.map-ordered li').count()) > 20, 'the course does not list its topics');
});

await check('map: the pointer and the keyboard choose topics', async (page) => {
  await page.goto(`${origin}/map/`);
  await page.waitForSelector('.map-side .map-next li');
  const canvas = await box(page, '#map');
  // Sweep the pointer down a column until a dot says its name, and click there.
  let name = null;
  for (let y = canvas.top + 60; y < canvas.bottom - 60 && !name; y += 6) {
    await page.mouse.move(canvas.left + canvas.width * 0.45, y);
    if (await page.isVisible('.map-tip')) {
      name = await page.textContent('.map-tip');
      await page.mouse.down();
      await page.mouse.up();
    }
  }
  expect(name !== null, 'no dot said its name');
  expect((await page.textContent('.map-side h2')) === name, `clicked on ${name}, the panel says ${await page.textContent('.map-side h2')}`);
  await page.keyboard.press('Escape');
  await page.fill('#map-find', 'binary heap');
  await page.keyboard.press('Enter');
  expect((await page.textContent('.map-side h2')) === 'Binary heap', 'Enter did not take the first topic found');
  await page.keyboard.press('ArrowLeft');
  const before = new URL(page.url()).hash;
  expect(before !== '#topic=trees/binary-heap' && before.startsWith('#topic='), `ArrowLeft led to ${before}`);
  await page.keyboard.press('ArrowRight');
  expect(new URL(page.url()).hash === '#topic=trees/binary-heap', 'ArrowRight did not lead back');
  await page.keyboard.press('Enter');
  expect(await page.evaluate(() => document.activeElement?.closest('.map-side') !== null), 'Enter did not go to the panel');
});

await check('review: five answers are kept, come back tomorrow, and are due when older', async (page) => {
  await page.goto(`${origin}/topics/sorting/quicksort/`);
  await loaded(page);
  await page.click('.ap-quiz-toggle');
  for (let answered = 0; answered < 5; answered++) {
    for (let k = 0; k < 60 && !(await page.isVisible('.ap-quiz-card')); k++) await page.evaluate(() => document.querySelector('algo-player').command('forward'));
    if (answered === 4) expect(Object.keys((await progressKept(page)).quizzes).length === 0, 'four answers were kept');
    await page.click('.ap-quiz-choices button:first-child');
    await page.waitForSelector('.ap-quiz-card', { state: 'hidden' });
  }
  const said = await page.textContent('.place-quiz');
  expect(/^Recorded: \d of 5 right\. This topic comes back tomorrow\./.test(said), `the page said: ${said}`);
  const sessions = (await progressKept(page)).quizzes['sorting/quicksort'];
  expect(sessions.length === 1 && sessions[0].asked === 5, `kept: ${JSON.stringify(sessions)}`);
  await page.goto(`${origin}/review/`);
  expect((await page.textContent('.later-list li[data-topic="sorting/quicksort"] .review-when')) === 'Tomorrow', 'it is not listed for tomorrow');
  expect((await page.locator('.due-list li').count()) === 0, 'it is due already');

  await page.evaluate((key) => {
    const kept = JSON.parse(localStorage.getItem(key));
    kept.quizzes['sorting/quicksort'][0].at -= 3 * 86400000;
    localStorage.setItem(key, JSON.stringify(kept));
  }, PROGRESS);
  await page.goto(`${origin}/`);
  await page.waitForSelector('.due:not([hidden])');
  expect((await page.textContent('.due')).trim() === '1 topic is due for review', `the home page says: ${await page.textContent('.due')}`);
  await page.click('.due a');
  await page.click('.due-list li[data-topic="sorting/quicksort"] .review-start');
  await loaded(page);
  await page.waitForSelector('.ap-quiz-toggle[aria-pressed=true]');
  const { step, length } = await page.evaluate(() => document.querySelector('algo-player').progress);
  expect(step < length / 2, `the review starts at step ${step} of ${length}`);
  for (let k = 0; k < 60 && !(await page.isVisible('.ap-quiz-card')); k++) await page.evaluate(() => document.querySelector('algo-player').command('forward'));
  expect(await page.isVisible('.ap-quiz-card'), 'the review asks nothing');
});

await check('progress: goes to a file and back', async (page) => {
  await page.goto(`${origin}/topics/trees/binary-heap/`);
  await loaded(page);
  await stepToEnd(page);
  await page.waitForFunction(() => /^Watched on/.test(document.querySelector('.place-said').textContent));
  await page.goto(`${origin}/map/#topic=graphs/dijkstra`);
  expect((await page.locator('.map-chain li.watched').count()) === 1, 'the heap is not ticked in the chain');
  expect((await page.textContent('#map-total')).startsWith('1 of '), await page.textContent('#map-total'));
  const [download] = await Promise.all([page.waitForEvent('download'), page.click('#map-export')]);
  const file = await download.path();
  page.once('dialog', (dialog) => dialog.accept());
  await page.click('#map-clear');
  await page.waitForFunction(() => document.querySelector('#map-total').textContent.startsWith('0 of'));
  await page.setInputFiles('#map-file', file);
  await page.waitForFunction(() => document.querySelector('#map-total').textContent.startsWith('1 of'));
});

await check('phone: the map, the reviews and a topic page fit 320 pixels', async (page) => {
  // A blank page, opened between two addresses so that the second loads afresh, has no storage.
  await page.addInitScript((key) => location.protocol !== 'about:' && localStorage.setItem(key, JSON.stringify({
    watched: { 'trees/binary-heap': { at: 1.7e12 } },
    quizzes: { 'graphs/dijkstra': [{ at: 1.7e12, right: 4, asked: 5 }], 'dynamic-programming/fibonacci': [{ at: Date.now(), right: 4, asked: 5 }] },
  })), PROGRESS);
  for (const path of ['map/', 'map/#topic=graphs/dijkstra', 'map/#course=algorithms', 'map/#view=list', 'review/', 'topics/graphs/dijkstra/', 'topics/searching/binary-search/']) {
    await page.goto('about:blank');
    await page.goto(`${origin}/${path}`);
    if (path.startsWith('topics')) await loaded(page);
    await page.waitForTimeout(300);
    const over = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(over <= 0, `/${path} is ${over} pixels wider than the phone`);
    const small = await page.$$eval('input:not([type=range], [type=checkbox], [type=file]), select', (fields) => fields.filter((field) => parseFloat(getComputedStyle(field).fontSize) < 16).length);
    expect(small === 0, `/${path} has ${small} fields that zoom the page`);
  }
  // A tap on the map brings the panel into sight.
  await page.goto('about:blank');
  await page.goto(`${origin}/map/`);
  await page.waitForSelector('.map-side .map-next li');
  await page.evaluate(() => document.querySelector('.map-tools').scrollIntoView({ block: 'start', behavior: 'instant' }));
  const map = await box(page, '#map');
  await page.touchscreen.tap(map.left + map.width * 0.45, map.top + map.height * 0.5);
  await page.waitForSelector('.map-side .map-open');
  await page.waitForTimeout(700);
  const title = await box(page, '.map-side h2');
  expect(title.bottom < 660, `the title of the topic is at ${title.top}`);
}, { ...PHONE, viewport: { width: 320, height: 660 } });

// -- points, passing and badges: the progress page, and what a topic page says -------------------------------

const DAY = 86400000;
/** Put a record in the browser before the page reads it. A blank page has no storage. */
const setProgress = (page, record) => page.addInitScript(([key, text]) => location.protocol !== 'about:' && localStorage.getItem(key) === null && localStorage.setItem(key, text), [PROGRESS, JSON.stringify(record)]);
/** Answer the player's next question, rightly or not. */
const answerNext = async (page, right) => {
  for (let k = 0; k < 80 && !(await page.isVisible('.ap-quiz-card')); k++) await page.evaluate(() => document.querySelector('algo-player').command('forward'));
  await page.evaluate((right) => {
    const { answer } = document.querySelector('algo-player').asking;
    document.querySelectorAll('.ap-quiz-choices button')[right ? answer : answer === 0 ? 1 : 0].click();
  }, right);
  await page.waitForSelector('.ap-quiz-card', { state: 'hidden' });
};

await check('me: with nothing done yet, the page says where to begin', async (page) => {
  await page.goto(`${origin}/me/`);
  await page.waitForSelector('.me-start:not([hidden])');
  expect((await page.textContent('.me-level strong')) === '1' && (await page.textContent('.me-points strong')) === '0', 'it does not begin at level 1 with no points');
  expect((await page.textContent('.me-level p')) === '50 points to level 2', await page.textContent('.me-level p'));
  expect((await page.locator('.me-got').count()) === 0 && (await page.locator('.me-badges li').count()) > 30, 'the badges are not all there to be earned');
  expect((await page.isVisible('.me-none')) && (await page.locator('.me-gains li').count()) === 0, 'points are listed');
  expect((await page.locator('.me-modules li').count()) === 19, 'not every module is listed');
  // With no service to sign in to, nothing is said of accounts or leaderboards.
  expect((await page.isHidden('.account')) && (await page.isHidden('.boards')), 'accounts or boards are offered with no service behind them');
  expect(!/NaN|undefined|null|Infinity/.test(await page.innerText('.me')), 'a number is missing');
  await page.click('.me-start a');
  await loaded(page);
  expect(/^Not passed yet\. To pass, turn on Predict the next step \(Q\)/.test(await page.textContent('.place-pass')) && !(await page.textContent('.place-pass')).includes('Best so far'), await page.textContent('.place-pass'));
});

await check('me: a record gives its level, points, days, modules and badges, and goes to a file and back', async (page) => {
  const now = Date.now();
  // Two topics watched and one of them passed today, two more watched on the days before: 4 x 10 + 30 points.
  await setProgress(page, {
    watched: { 'sorting/quicksort': { at: now - 2000 }, 'graphs/dijkstra': { at: now - 1500 }, 'sorting/heapsort': { at: now - DAY }, 'sorting/merge-sort': { at: now - 2 * DAY } },
    quizzes: { 'sorting/quicksort': [{ at: now - 1000, right: 4, asked: 5 }], 'graphs/dijkstra': [{ at: now - 900, right: 3, asked: 5 }] },
  });
  await page.goto(`${origin}/me/`);
  await page.waitForSelector('.me-got');
  const text = (selector) => page.textContent(selector);
  expect((await text('.me-points strong')) === '70' && (await text('.me-level strong')) === '2', `level ${await text('.me-level strong')} with ${await text('.me-points strong')} points`);
  expect((await text('.me-level p')) === '80 points to level 3', await text('.me-level p'));
  expect((await text('.me-topics strong')) === '1 passed' && (await text('.me-topics p')).startsWith('4 watched, of '), await text('.me-topics'));
  expect((await text('.me-streak strong')) === '3' && (await page.locator('.me-days i').count()) === 14 && (await page.locator('.me-days i.on').count()) === 3, `days in a row: ${await text('.me-streak strong')}`);
  const sorting = '.me-modules [data-module=sorting]';
  expect(/^1 of \d+ passed, 3 watched$/.test(await text(`${sorting} .me-count`)), await text(`${sorting} .me-count`));
  const [seen, done, whole] = await page.evaluate((at) => ['.me-bar i', '.me-bar span', '.me-bar'].map((part) => document.querySelector(`${at} ${part}`).getBoundingClientRect().width), sorting);
  expect(done > 0 && Math.abs(seen - 3 * done) < 1 && seen < whole / 2, `the bar is ${done} and ${seen} of ${whole}`);
  const got = await page.$$eval('.me-got', (items) => items.map((item) => item.dataset.badge).sort().join());
  expect(got === 'passed-1,streak-3,watched-1', `earned: ${got}`);
  expect(await page.$$eval('.me-badges li', (items) => items.slice(0, 3).every((item) => item.classList.contains('me-got'))), 'the earned badges do not come first');
  expect((await text('[data-badge=passed-10] small')) === '1 of 10', 'a locked badge does not say how far along it is');
  expect((await page.locator('.me-gains li').count()) === 5 && (await text('.me-gains li:first-child')).startsWith('Passed: Quicksort'), await text('.me-gains'));

  // The same buttons as on the map.
  const [download] = await Promise.all([page.waitForEvent('download'), page.click('#map-export')]);
  const file = await download.path();
  page.once('dialog', (dialog) => dialog.accept());
  await page.click('#map-clear');
  await page.waitForSelector('.me-start:not([hidden])');
  expect((await text('.me-points strong')) === '0', 'the points stay when everything is cleared');
  await page.setInputFiles('#map-file', file);
  await page.waitForFunction(() => document.querySelector('.me-points strong').textContent === '70');

  // A passed topic is told from a watched one, to the eye and in words, on the home page and the map.
  await page.click(`${sorting} a`);
  await page.waitForSelector('.module li.passed');
  expect(new URL(page.url()).hash === '#sorting', `the module leads to ${page.url()}`);
  const tick = (id) => page.evaluate((topic) => {
    const link = document.querySelector(`.modules a[href$="/topics/${topic}/"]`);
    return { words: link.querySelector('.tick-said').textContent, disc: getComputedStyle(link.parentElement, '::after').backgroundColor };
  }, id);
  const [passed, watched] = [await tick('sorting/quicksort'), await tick('sorting/heapsort')];
  expect(passed.words === ' (passed)' && watched.words === ' (watched)' && passed.disc !== watched.disc, JSON.stringify([passed, watched]));
  await page.goto(`${origin}/map/#view=list`);
  await page.waitForSelector('.map-list li.passed');
  expect((await text('.map-list li[data-topic="sorting/quicksort"] .map-title')).endsWith('(passed)') && (await text('.map-list li[data-topic="sorting/heapsort"] .map-title')).endsWith('(watched)'), 'the list on the map does not say which');
});

// The first try was earlier today, or yesterday: passing is worth the same either way.
for (const [name, reducedMotion, before, earned] of [['', 'no-preference', 500, 30], [', a day later and with less motion', 'reduce', DAY, 30]]) {
  await check(`me: passing a topic is said at once and stays passed${name}`, async (page) => {
    // Forty points already, so that passing brings the first badge for it and level 2 as well.
    const now = Date.now();
    await setProgress(page, { watched: Object.fromEntries(['heapsort', 'merge-sort', 'bubble-sort', 'shellsort'].map((id) => [`sorting/${id}`, { at: now - 1000 }])), quizzes: { 'sorting/quicksort': [{ at: now - before, right: 3, asked: 5 }] } });
    await page.goto(`${origin}/topics/sorting/quicksort/`);
    await loaded(page);
    expect((await page.textContent('.place-pass')).endsWith('Best so far: 3 of 5.'), await page.textContent('.place-pass'));
    await page.evaluate(() => {
      window.said = [];
      const region = document.querySelector('.notice');
      new MutationObserver(() => {
        if (!region.textContent) return;
        const [a, b] = [region.getBoundingClientRect(), document.querySelector('.ap-transport').getBoundingClientRect()];
        window.said.push({ text: region.textContent, count: region.childElementCount, clear: a.bottom <= b.top || a.top >= b.bottom, moves: getComputedStyle(region.firstElementChild).animationName });
      }).observe(region, { childList: true });
    });
    expect((await page.getAttribute('.notice', 'role')) === 'status', 'the message is not announced');
    await page.click('.ap-quiz-toggle');
    for (const right of [true, false, true, true]) await answerNext(page, right);
    expect((await page.evaluate(() => window.said.length)) === 0, 'something was said before the topic was passed');
    await answerNext(page, true);
    await page.waitForFunction(() => window.said.length === 3, null, { timeout: 20000 });
    const said = await page.evaluate(() => window.said);
    expect(said.map((one) => one.text).join(' | ') === `Passed. +${earned} points | Badge earned: First topic passed | Level 2 reached`, `it said ${said.map((one) => one.text).join(' | ')}`);
    expect(said.every((one) => one.count === 1 && one.clear), `the messages: ${JSON.stringify(said)}`);
    expect(said.every((one) => (one.moves === 'none') === (reducedMotion === 'reduce')), `the messages move: ${said[0].moves}`);
    await page.waitForFunction(() => document.querySelector('.notice').textContent === '', null, { timeout: 10000 });
    // A wrong answer after that belongs to the next sitting.
    await answerNext(page, false);
    expect((await page.textContent('.place-pass')).startsWith('Passed on '), await page.textContent('.place-pass'));
    await page.reload();
    await page.waitForFunction(() => document.querySelector('.place-pass').textContent.startsWith('Passed on '));
    expect((await page.locator('.place.passed').count()) === 1, 'the page does not say passed after a reload');
    await page.goto(`${origin}/me/`);
    await page.waitForSelector('[data-badge=passed-1].me-got');
    expect((await page.textContent('.me-points strong')) === String(40 + earned), `the points are ${await page.textContent('.me-points strong')}`);
  }, { reducedMotion });
}

await check('me: the page fits 320 pixels, and the menu one line at 1100', async (page) => {
  const over = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
  await page.setViewportSize({ width: 320, height: 640 });
  await page.goto(`${origin}/me/`);
  await page.waitForSelector('.me-badges li');
  expect((await over()) <= 0, `with nothing done it is ${await over()} pixels too wide`);
  await page.evaluate((key) => {
    const ids = JSON.parse(document.getElementById('me-outline').textContent).modules.flatMap((module) => module.topics.map(([id]) => id));
    const [now, day] = [Date.now(), 86400000];
    localStorage.setItem(key, JSON.stringify({ watched: Object.fromEntries(ids.map((id, k) => [id, { at: now - (k % 400) * day }])), quizzes: Object.fromEntries(ids.map((id, k) => [id, [{ at: now - (k % 400) * day, right: 5, asked: 5 }]])) }));
  }, PROGRESS);
  await page.reload();
  await page.waitForSelector('[data-badge=passed-all].me-got');
  expect((await over()) <= 0, `with everything done it is ${await over()} pixels too wide`);
  await page.setViewportSize({ width: 1100, height: 800 });
  const tops = await page.$$eval('.site-header nav a', (links) => links.map((link) => Math.round(link.getBoundingClientRect().top)));
  expect(tops.length === 11 && new Set(tops).size === 1, `the ${tops.length} links of the menu are at ${[...new Set(tops)]}`);
});

// -- sharing a badge: the dialog on the progress page, and the pages the links lead to -----------------------

/** What a canvas holds: how many of its colours, sampled, differ, and how many samples are of light text. */
const sampledCard = (page, selector) => page.evaluate((selector) => {
  const canvas = document.querySelector(selector);
  const { data } = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
  const colours = new Set();
  let light = 0;
  for (let at = 0; at < data.length; at += 4 * 37) {
    colours.add(`${data[at] >> 4},${data[at + 1] >> 4},${data[at + 2] >> 4},${data[at + 3] >> 4}`);
    if (data[at] > 200 && data[at + 1] > 200 && data[at + 2] > 200 && data[at + 3] > 200) light += 1;
  }
  return { width: canvas.width, height: canvas.height, colours: colours.size, light };
}, selector);
const cardDrawn = async (page, selector) => {
  // A canvas that is only a filled rectangle has one colour; a drawn card has the mark's four, the text and its edges.
  for (let k = 0; k < 50; k++) {
    const card = await sampledCard(page, selector);
    if (card.colours > 8 && card.light > 100) return card;
    await page.waitForTimeout(100);
  }
  throw new Error(`the card is not drawn: ${JSON.stringify(await sampledCard(page, selector))}`);
};
/** The width and height a PNG says it has. */
const pngSize = (bytes) => (bytes.subarray(1, 4).toString() === 'PNG' ? `${bytes.readUInt32BE(16)} x ${bytes.readUInt32BE(20)}` : 'not a PNG');
const EARNED = Date.UTC(2026, 11, 25, 12);

await check('share: an earned badge opens its card, to save, to link to and to close', async (page) => {
  await page.context().grantPermissions(['clipboard-read', 'clipboard-write'], { origin });
  await setProgress(page, { watched: { 'sorting/quicksort': { at: EARNED } }, quizzes: {} });
  await page.goto(`${origin}/me/`);
  await page.waitForSelector('.me-got');
  expect((await page.locator('.me-share').count()) === (await page.locator('.me-got').count()), 'the earned badges and no others should have a Share button');
  const button = '[data-badge=watched-1] .me-share';
  await page.click(button);
  await page.waitForSelector('.share[open]');
  const card = await cardDrawn(page, '.share canvas');
  expect(card.width === 1200 && card.height === 630, `the card is ${card.width} x ${card.height}`);
  const label = await page.getAttribute('.share canvas', 'aria-label');
  expect(label.includes('First topic watched') && label.endsWith('Earned on 25 December 2026.'), `the card says: ${label}`);
  expect(await page.isHidden('.share-send'), 'Share is offered by a browser that cannot share a file');

  const [download] = await Promise.all([page.waitForEvent('download'), page.click('.share-save')]);
  expect(download.suggestedFilename() === 'visual-algorithms-watched-1.png', `the file is called ${download.suggestedFilename()}`);
  const size = pngSize(readFileSync(await download.path()));
  expect(size === '1200 x 630', `the file is ${size}`);

  await page.click('.share-copy');
  await page.waitForFunction(() => document.querySelector('.share-said').textContent === 'Copied.');
  expect((await page.getAttribute('.share-said', 'role')) === 'status', 'the word is not announced');
  const link = await page.evaluate(() => navigator.clipboard.readText());
  expect(link === 'https://visualalgorithms.org/badge/watched-1/', `the link copied is ${link}`);

  // The page hears of the closing a moment after the dialog is gone.
  const focused = () => page.waitForFunction(() => document.activeElement.matches('[data-badge=watched-1] .me-share'), null, { timeout: 3000 }).then(() => true, () => false);
  await page.keyboard.press('Escape');
  await page.waitForSelector('.share', { state: 'hidden' });
  expect(await focused(), 'after Escape the focus is not on the button');
  // The list is made again while the dialog is open, as it is when the reader comes back to the tab.
  await page.click(button);
  await page.evaluate(() => document.dispatchEvent(new Event('progress-changed')));
  await page.click('.share-close');
  await page.waitForSelector('.share', { state: 'hidden' });
  expect(await focused(), 'after Close the focus is not on the button');

  await page.goto(`${origin}${new URL(link).pathname}`);
  expect((await page.textContent('h1')) === 'First topic watched', `the page of the badge is headed ${await page.textContent('h1')}`);
  expect((await page.getAttribute('meta[property="og:image"]', 'content')) === 'https://visualalgorithms.org/og/badge/watched-1.png', 'the page has no preview image of its own');
  await cardDrawn(page, '.badge-card');
});

await check('share: the card carries the handle, and goes to the apps of a phone that takes files', async (page) => {
  await setProgress(page, { watched: { 'sorting/quicksort': { at: EARNED } }, quizzes: {} });
  await page.addInitScript(() => {
    if (location.protocol === 'about:') return;
    // Signed in, as far as this browser remembers, with nothing new to send.
    localStorage.setItem('algoviz.account', JSON.stringify({ handle: 'Patient Heap 4821', at: Date.now(), sent: localStorage.getItem('algoviz.progress') }));
    navigator.canShare = ({ files }) => files?.[0]?.type === 'image/png';
    navigator.share = async ({ files, text, url }) => {
      window.shared = { name: files[0].name, bytes: files[0].size, text, url };
    };
  });
  await page.goto(`${origin}/me/`);
  await page.click('[data-badge=watched-1] .me-share');
  await cardDrawn(page, '.share canvas');
  const label = await page.getAttribute('.share canvas', 'aria-label');
  expect(label.endsWith('Earned by Patient Heap 4821 on 25 December 2026.'), `the card says: ${label}`);
  await page.click('.share-send');
  await page.waitForFunction(() => window.shared);
  const { name, bytes, text, url } = await page.evaluate(() => window.shared);
  expect(name === 'visual-algorithms-watched-1.png' && bytes > 5000, `it shared ${name}, ${bytes} bytes`);
  expect(text.includes('First topic watched') && url === 'https://visualalgorithms.org/badge/watched-1/', `it shared "${text}" and ${url}`);
});

await check('share: the dialog and the page of a badge fit 320 pixels', async (page) => {
  const over = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
  await setProgress(page, { watched: { 'sorting/quicksort': { at: EARNED } }, quizzes: {} });
  await page.goto(`${origin}/me/`);
  await page.click('[data-badge=watched-1] .me-share');
  await cardDrawn(page, '.share canvas');
  expect((await over()) <= 0, `with the dialog open the page is ${await over()} pixels too wide`);
  const [dialog, inside] = await page.evaluate(() => {
    const dialog = document.querySelector('.share');
    const { left, right } = dialog.getBoundingClientRect();
    return [left >= 0 && right <= innerWidth, dialog.scrollWidth <= dialog.clientWidth];
  });
  expect(dialog && inside, 'the dialog is wider than the phone');
  await page.goto(`${origin}/badge/course-machine-learning/`);
  await cardDrawn(page, '.badge-card');
  expect((await over()) <= 0, `the page of a badge is ${await over()} pixels too wide`);
}, { ...PHONE, viewport: { width: 320, height: 660 } });

await check('today: the home page plays the algorithm of the day, and the next day has another', async (page) => {
  const noon = (day) => new Date(2027, 2, day, 12, 0, 0);
  const shown = async (day) => {
    await page.clock.setFixedTime(noon(day));
    await page.goto(`${origin}/`);
    await page.waitForSelector('.today.today-known');
    return page.evaluate(() => {
      const q = (selector) => document.querySelector(`.today ${selector}`);
      return { title: q('.today-title').textContent, href: q('.today-title').getAttribute('href'), open: q('.today-open').getAttribute('href'), summary: q('.today-summary').textContent, date: q('time').textContent, before: q('.today-before a').textContent };
    });
  };
  // The page's choice, against the list worked through here: the day's number, counted round the list.
  const length = Number(await (await fetch(`${origin}/`)).text().then((html) => /data-length="(\d+)"/.exec(html)?.[1]));
  expect(length > 600, `the page counts ${length} days`);
  const at = async (day) => (await fetch(`${origin}/today/${Math.round(Date.UTC(2027, 2, day) / 86400000) % length}.json`)).json();
  const [first, listed, before] = [await shown(14), await at(14), await at(13)];
  expect(first.title === listed.title, `the 14th shows "${first.title}", and the list says "${listed.title}"`);
  expect(first.href.endsWith(`/topics/${listed.id}/`) && first.open === first.href, 'the links do not lead to the topic');
  expect(first.summary.includes(listed.summary), 'the summary is not the topic\'s');
  expect(first.date === 'Sunday 14 March', `the date reads "${first.date}"`);
  expect(first.before === before.title && listed.before.id === before.id, `yesterday's is given as "${first.before}"`);

  // It is fetched after the page, and runs by itself.
  const player = '.today algo-player';
  await page.waitForFunction((selector) => document.querySelector(selector)?.progress?.length > 0, player, { timeout: 60000 });
  await page.waitForFunction((selector) => document.querySelector(selector).progress.step >= 3, player, { timeout: 30000 });
  expect(await page.isHidden(`${player} .ap-code`), 'the code is shown beside it');
  const wide = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
  expect((await wide()) <= 0, `the page is ${await wide()} pixels wider than a desktop screen`);
  // Once the reader takes the controls it is theirs: paused, it stays paused.
  await page.click(`${player} [data-do=play]`);
  const paused = await page.evaluate((selector) => document.querySelector(selector).progress.step, player);
  await page.waitForTimeout(1500);
  expect((await page.evaluate((selector) => document.querySelector(selector).progress, player)).step === paused, 'it started again by itself after the reader paused it');
  // A search is for the catalog: the day's algorithm steps aside.
  await page.fill('#find', 'heap');
  expect(await page.isHidden('.today'), 'it stays while the reader searches');

  const next = await shown(15);
  expect(next.title === (await at(15)).title && next.title !== first.title, `the 15th shows "${next.title}"`);
  expect(next.before === first.title, 'the day after does not name the day before');

  // On a phone it sits under the introduction, no wider than the screen; and it waits for a reader who asked for less motion.
  const phone = await browser.newContext({ viewport: { width: 320, height: 640 }, hasTouch: true, isMobile: true, serviceWorkers: 'block', reducedMotion: 'reduce' });
  try {
    const small = await phone.newPage();
    await small.goto(`${origin}/`);
    await small.waitForFunction((selector) => document.querySelector(selector)?.progress?.length > 0, player, { timeout: 60000 });
    await small.locator('.today').scrollIntoViewIfNeeded();
    await small.waitForTimeout(1500);
    expect((await small.evaluate((selector) => document.querySelector(selector).progress.step, player)) === 0, 'it plays for a reader who asked for less motion');
    const over = await small.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(over <= 0, `the page is ${over} pixels wider than a 320 pixel screen`);
  } finally {
    await phone.close();
  }
});

await check('choose: typing a need finds it first, and its link leads to the topic', async (page) => {
  await page.goto(`${origin}/`);
  await page.click('.hero .choose-line a');
  await page.waitForSelector('#need');
  await page.locator('#need').pressSequentially('top k largest');
  await page.waitForSelector('#choose-matches > li');
  expect((await page.getAttribute('#choose-matches > li:first-child article', 'data-need')) === 'top-k', `first came "${await page.textContent('#choose-matches > li:first-child h3')}"`);
  expect(!(await page.isVisible('#choose-groups')), 'the groups are still shown beside the matches');
  const said = await page.textContent('[role=status]#choose-found');
  expect(new RegExp(`^${await page.locator('#choose-matches > li').count()} match`).test(said), `the page said: ${said}`);
  expect(new URL(page.url()).searchParams.get('q') === 'top k largest', `the address is ${page.url()}`);
  await page.click('#choose-matches > li:first-child .choose-topic');
  await page.waitForURL('**/topics/trees/binary-heap/');
  await loaded(page);
  await page.goBack();
  await page.waitForSelector('#choose-matches > li');
  expect((await page.inputValue('#need')) === 'top k largest', 'the search was gone after coming back');
  // The heading of a match shows the need in its group, and an emptied box shows every group again.
  await page.click('#choose-matches > li:first-child h3 a');
  await page.waitForSelector('#top-k:target');
  expect(await page.isVisible('#top-k'), 'the need is not shown in its group');
  expect((await page.inputValue('#need')) === '' && !page.url().includes('q='), 'the search was kept');
});

await check('choose: an address with a search is honoured, and nothing found says so', async (page) => {
  await page.goto(`${origin}/choose/?q=shortest+path+negative+weights`);
  await page.waitForSelector('#choose-matches > li');
  expect((await page.inputValue('#need')) === 'shortest path negative weights', 'the box does not hold the search');
  expect((await page.getAttribute('#choose-matches > li:first-child article', 'data-need')) === 'negative-weights', 'another need came first');
  await page.fill('#need', 'zzzz');
  expect((await page.textContent('#choose-found')) === 'Nothing matches. Try other words, or browse the groups below.', `the page said: ${await page.textContent('#choose-found')}`);
  expect((await page.isVisible('#choose-groups')) && !(await page.isVisible('#choose-matches')), 'the groups are not there to browse');
  await page.press('#need', 'Escape');
  expect((await page.textContent('#choose-found')) === '' && (await page.isVisible('#choose-groups')), 'an empty box does not show the groups');
  // The same data for programs.
  const served = await page.evaluate(async () => (await fetch('/choose.json')).json());
  const pick = served.groups[0].needs[0].picks[0];
  expect(pick.title && pick.url === `https://visualalgorithms.org/topics/${pick.topic}/`, `the first pick is served as ${JSON.stringify(pick)}`);
});

await check('choose: without scripts every need is there and the box is not', async (page) => {
  await page.goto(`${origin}/choose/`);
  expect((await page.locator('.choose-need').count()) >= 90, 'needs are missing');
  expect((await page.isVisible('.choose-need')) && !(await page.isVisible('#need')), 'the box is shown, or the needs are not');
}, { javaScriptEnabled: false });

await check('choose: the page fits 320 pixels', async (page) => {
  for (const path of ['choose/', 'choose/?q=shortest']) {
    await page.goto(`${origin}/${path}`);
    await page.waitForSelector('#need');
    await page.waitForTimeout(300);
    const over = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(over <= 0, `/${path} is ${over} pixels wider than the phone`);
    const size = await page.$eval('#need', (field) => parseFloat(getComputedStyle(field).fontSize));
    expect(size >= 16, `the box has letters of ${size} pixels, which zoom the page`);
  }
}, { ...PHONE, viewport: { width: 320, height: 660 } });

await check('agents: the page gives the address and the tools, and every file it names is there and whole', async (page) => {
  await page.goto(`${origin}/agents/`);
  const address = (await page.textContent('.agents-address code')).trim();
  expect(address === 'https://mcp.visualalgorithms.org/mcp', `the address given is ${address}`);
  const tools = await page.$$eval('.agents-tools dt', (terms) => terms.map((term) => term.textContent.trim()));
  expect(tools.join(' ') === 'recommend search_topics get_topic compare_topics', `the tools named are ${tools.join(', ')}`);
  expect((await page.textContent('.agents')).includes(`claude mcp add --transport http visual-algorithms ${address}`), 'the command for Claude Code is not there');

  // Every link of the page into the site leads somewhere.
  const links = await page.$$eval('.agents a[href^="/"]', (all) => [...new Set(all.map((link) => link.getAttribute('href')))]);
  expect(links.length >= 5, `the page links to ${links.length} places of the site`);
  for (const link of links) {
    const status = (await page.request.get(`${origin}${link}`)).status();
    expect(status === 200, `${link} answers ${status}`);
  }

  const read = async (path) => (await page.request.get(`${origin}${path}`)).text();
  const llms = await read('/llms.txt');
  const { topics } = JSON.parse(await read('/agents/topics.json'));
  expect(topics.length > 600 && llms.startsWith(`# Visual Algorithms\n\n> ${topics.length} algorithms and data structures`), `llms.txt begins "${llms.slice(0, 80)}" and the index has ${topics.length} topics`);
  expect(llms.includes(address) && llms.includes('/agents/topics.json') && llms.includes('/choose.json'), 'llms.txt does not say where the tools and the files are');
  const dijkstra = topics.find((topic) => topic.id === 'graphs/dijkstra');
  expect(dijkstra.url === 'https://visualalgorithms.org/topics/graphs/dijkstra/' && dijkstra.data === 'https://visualalgorithms.org/agents/topics/graphs/dijkstra.json', `the index sends to ${dijkstra.url} and ${dijkstra.data}`);

  const one = JSON.parse(await read('/agents/topics/graphs/dijkstra.json'));
  expect(Object.keys(one.code).join(' ') === 'python cpp csharp java typescript go rust c', `it has code in: ${Object.keys(one.code).join(' ')}`);
  expect(one.code.python.text.includes('def ') && one.lesson.length > 500 && one.usedIn.length > 0 && one.codeNote.length > 50, 'the lesson, the code or where it is used is missing');

  // The needs name topics by the same ids, so that a program can go from one file to the other.
  const { groups } = JSON.parse(await read('/choose.json'));
  const ids = new Set(topics.map((topic) => topic.id));
  const lost = groups.flatMap((group) => group.needs.flatMap((need) => need.picks.map((pick) => pick.topic))).filter((id) => !ids.has(id));
  expect(lost.length === 0, `choose.json names topics the index has not: ${lost.slice(0, 3).join(', ')}`);
});

await check('agents: the page fits 320 pixels, and the footer of every page leads to it', async (page) => {
  await page.goto(`${origin}/`);
  await page.click('.site-footer a[href$="/agents/"]');
  await page.waitForSelector('.agents-address');
  const over = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
  expect(over <= 0, `the page is ${over} pixels wider than the phone`);
  // A long command scrolls inside its own box.
  const boxes = await page.$$eval('.agents pre', (all) => all.map((box) => box.getBoundingClientRect().right <= innerWidth));
  expect(boxes.length >= 3 && boxes.every(Boolean), 'a box of code is wider than the phone');
}, { ...PHONE, viewport: { width: 320, height: 660 } });

await check('challenge: the five of the week are on the home page, and passing the last of them finishes it', async (page) => {
  await page.goto(`${origin}/`);
  await page.waitForSelector('.challenge:not([hidden])');
  expect(/^Five from \S/.test(await page.textContent('.challenge h2')), `it is called "${await page.textContent('.challenge h2')}"`);
  expect((await page.textContent('.challenge-said')).startsWith('None passed yet this week.') && (await page.textContent('.challenge-left')).startsWith('Until '), await page.textContent('.challenge-said'));
  const ids = await page.$$eval('.challenge-topics a', (links) => links.map((link) => new URL(link.href).pathname.replace(/^.*\/topics\/|\/$/g, '')));
  expect(ids.length === 5 && new Set(ids).size === 5 && new Set(ids.map((id) => id.split('/')[0])).size === 1, `the five are ${ids.join(', ')}`);
  // The week's file is the one the page worked out for itself, and next week's is another.
  const weeks = Number(await page.getAttribute('.challenge', 'data-weeks'));
  // Week 0 began on Monday 5 January 1970.
  const week = Math.floor((Date.now() / DAY - 4) / 7) % weeks;
  const file = async (k) => (await (await fetch(`${origin}/challenge/${k % weeks}.json`)).json());
  expect((await file(week)).topics.map((topic) => topic.id).join() === ids.join(), 'the page shows another week than this one');
  expect((await file(week + 1)).module.id !== (await file(week)).module.id, 'next week is on the same module');

  // Four passed since Monday, and the fifth passed only last week: four count.
  await page.evaluate(([key, topics, day]) => {
    const now = Date.now();
    const monday = (Math.floor((now / day - 4) / 7) * 7 + 4) * day;
    const sitting = (at) => [{ at, right: 5, asked: 5 }];
    localStorage.setItem(key, JSON.stringify({ watched: {}, quizzes: Object.fromEntries(topics.map((id, k) => [id, sitting(k < 4 ? Math.max(monday, now - (k + 1) * 1000) : monday - day)])) }));
  }, [PROGRESS, ids, DAY]);
  await page.reload();
  await page.waitForSelector('.challenge[data-passed="4"]');
  expect((await page.locator('.challenge-topics li.passed').count()) === 4 && (await page.textContent('.challenge-said')) === '4 of 5 passed this week.', await page.textContent('.challenge-said'));
  expect((await page.textContent('.challenge-topics li.passed span')) === ' (passed this week)', 'a passed topic is told by its colour alone');
  const over = await page.evaluate(() => document.querySelector('.challenge').scrollWidth - document.querySelector('.challenge').clientWidth);
  expect(over <= 0, `the panel is ${over} pixels wider than its room`);

  // The fifth, passed again now.
  await page.click('.challenge-topics li:not(.passed) a');
  await loaded(page);
  await page.click('.ap-quiz-toggle');
  for (let k = 0; k < 5; k++) await answerNext(page, true);
  await page.waitForFunction(() => document.querySelector('.notice').textContent === 'Weekly challenge finished. +50 points', null, { timeout: 40000 });
  expect(await page.evaluate((key) => Object.keys(JSON.parse(localStorage.getItem(key)).challenges ?? {}).length === 1, PROGRESS), 'the week is not written down as finished');
  await page.goto(`${origin}/me/`);
  await page.waitForSelector('.challenge.challenge-done');
  expect((await page.textContent('.challenge-left')) === 'Finished' && (await page.textContent('.challenge-said')).startsWith('All five passed. The next five come on '), await page.textContent('.challenge-said'));
  await page.waitForSelector('[data-badge=challenge-1].me-got');
  expect((await page.textContent('.me-gains li:first-child')).startsWith('Weekly challenge: the week of ') && (await page.textContent('.me-gains li:first-child b')) === '+50', await page.textContent('.me-gains li:first-child'));
  await page.setViewportSize({ width: 320, height: 640 });
  const wide = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
  expect(wide <= 0, `with the challenge on it the progress page is ${wide} pixels wider than a 320 pixel screen`);
});

// The room, the accounts and the leaderboards are a service of its own (see /live). The checks of them
// use a copy on this machine: one that answers already, or one started here and stopped at the end. On
// a build machine they are passed over unless CHECKS_SERVICE=1 says to try, and say so.
const LIVE = SERVICE;
const needsService = ['live: a phone follows the lecture and answers its question', 'account: signing in keeps one record on two devices, with a place on the world board and a class board'].some(wanted);
const stopService = needsService && (!process.env.CI || process.env.CHECKS_SERVICE === '1' || (await up())) ? await startService() : null;
const serviceThere = stopService !== null;
const liveThere = serviceThere;
/** The groups passed over, which checks.mjs does not write down as passed. */
const skippedGroups = new Set();
const skip = (name) => {
  skippedGroups.add(name.slice(0, name.indexOf(':')));
  console.log(`skip  ${name} (no service on this machine)`);
};
if (!liveThere && wanted('live: a phone follows the lecture and answers its question')) skip('live: a phone follows the lecture and answers its question');
if (liveThere) await check('live: a phone follows the lecture and answers its question', async (page) => {
  const local = (address) => localStorage.setItem('algoviz.live', address);
  await page.addInitScript(local, LIVE);
  await page.goto(`${origin}/lecture/#course=data-structures&unit=1`);
  const frame = page.frameLocator('.lecture-frame');
  await frame.locator('algo-player .ap-stage canvas').waitFor({ timeout: 60000 });
  await page.waitForSelector('.lecture-live-start', { state: 'visible' });
  await page.click('.lecture-live-start');
  await page.waitForSelector('.lecture-live-card svg');
  const code = (await page.textContent('.lecture-live-code')).replace(/\s/g, '');
  expect(/^[A-HJ-NP-Z2-9]{6}$/.test(code), `the code is "${code}"`);
  expect((await page.textContent('.lecture-live-card')).includes('/join'), 'the card does not say where to join');
  await page.click('.lecture-live-card');
  expect(await page.isHidden('.lecture-live-card'), 'the card did not go away');

  // A phone joins with the code, typed as people type: lower case, with a space.
  const phone = await browser.newContext({ ...PHONE, serviceWorkers: 'block' });
  const student = await phone.newPage();
  const errors = [];
  student.on('pageerror', (error) => errors.push(error.message));
  try {
    await student.addInitScript(local, LIVE);
    await student.goto(`${origin}/join/`);
    await student.waitForSelector('.join-code:focus');
    expect(await student.evaluate(() => parseFloat(getComputedStyle(document.querySelector('.join-code')).fontSize) >= 16), 'typing the code would zoom the page');
    await student.fill('.join-code', `${code.slice(0, 3).toLowerCase()} ${code.slice(3).toLowerCase()}`);
    await student.click('.join-form button');
    const theirs = student.frameLocator('.join-frame');
    await theirs.locator('algo-player .ap-stage canvas').waitFor({ timeout: 60000 });
    await page.waitForFunction(() => document.querySelector('.lecture-live-people').textContent === '1 following');
    const stepOf = (where) => where.locator('algo-player').evaluate((player) => player.progress.step);
    const topicOf = (which, selector) => which.evaluate((s) => document.querySelector(s).contentWindow.location.pathname, selector);
    expect((await topicOf(student, '.join-frame')) === (await topicOf(page, '.lecture-frame')), 'the phone opened another topic');

    // Steps on the lecturer's screen are steps on the phone.
    for (let k = 0; k < 3; k++) await frame.locator('[data-do=forward]').click();
    const shown = await stepOf(frame);
    expect(shown >= 3, `the lecturer is at step ${shown}`);
    await student.waitForFunction((step) => document.querySelector('.join-frame').contentDocument.querySelector('algo-player')?.progress.step === step, shown);

    // A question on the lecturer's player is put to the phone; the answer comes when the lecturer gives it.
    await frame.locator('.ap-quiz-toggle').click();
    for (let k = 0; k < 40 && (await frame.locator('.ap-quiz-card').isHidden()); k++) await frame.locator('[data-do=forward]').click();
    expect(await frame.locator('.ap-quiz-card').isVisible(), 'the lecturer was not asked a question');
    const choices = await frame.locator('.ap-quiz-choices button').allTextContents();
    await student.waitForSelector('.join-poll', { state: 'visible' });
    expect(JSON.stringify(await student.locator('.join-choices button').allTextContents()) === JSON.stringify(choices), 'the phone was asked something else');
    expect((await page.textContent('.lecture-live-asked')).includes('0 of 1'), `the tally says: ${await page.textContent('.lecture-live-asked')}`);
    expect(await page.isHidden('.lecture-live-tally ol'), 'the class can see how it is answering before the answer is given');
    await student.locator('.join-choices button').first().click();
    await page.waitForFunction(() => document.querySelector('.lecture-live-asked').textContent.includes('1 of 1'));
    await frame.locator('.ap-quiz-choices button').first().click();
    await student.waitForSelector('.join-choices button.right');
    expect((await student.textContent('.join-told')).includes('% of the class'), `the phone was told: ${await student.textContent('.join-told')}`);
    await page.waitForSelector('.lecture-live-tally li.right');
    expect((await page.locator('.lecture-live-tally li small').first().textContent()) === '1 (100%)', 'the tally does not count the phone');
    expect(await student.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth), 'the phone page is wider than its screen');

    // The next stop is another topic: the phone goes there too.
    const before = await topicOf(student, '.join-frame');
    await page.keyboard.press('PageDown');
    await student.waitForFunction((was) => document.querySelector('.join-frame').contentWindow.location.pathname !== was, before);
    await page.waitForFunction(() => document.querySelector('.lecture-frame').contentDocument?.querySelector('algo-player')?.progress?.length > 0);
    expect((await topicOf(student, '.join-frame')) === (await topicOf(page, '.lecture-frame')), 'the phone did not follow to the next stop');
    expect(await student.isHidden('.join-poll'), 'the old question is still on the phone');

    // A reload of the lecturer's page keeps the room, and stopping ends it for everyone.
    await page.reload();
    await page.waitForSelector('.lecture-live-on', { state: 'visible' });
    expect((await page.textContent('.lecture-live-code')).replace(/\s/g, '') === code, 'a reload made a new room');
    await page.waitForFunction(() => document.querySelector('.lecture-live-people').textContent === '1 following');
    await page.click('.lecture-live-stop');
    await student.waitForFunction(() => document.querySelector('.join-status').textContent === 'The lecture has ended.');
    expect(await student.isVisible('.join-form'), 'the phone cannot join another lecture');
    expect(errors.length === 0, `errors on the phone: ${errors.join(' | ')}`);
  } finally {
    await phone.close();
  }
});

if (!serviceThere && wanted('account: signing in keeps one record on two devices, with a place on the world board and a class board')) skip('account: signing in keeps one record on two devices, with a place on the world board and a class board');
if (serviceThere) await check('account: signing in keeps one record on two devices, with a place on the world board and a class board', async (page) => {
  const now = Date.now();
  const run = `check-${now}`;
  const others = [];
  /** A browser of its own, as another device or another person would have. */
  const another = async () => {
    const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, serviceWorkers: 'block' });
    others.push(context);
    const other = await context.newPage();
    other.broken = [];
    other.on('pageerror', (error) => other.broken.push(error.message));
    return other;
  };
  /** Open the progress page on a device that will sign in under a made-up name. */
  const open = async (device, as, record = null, hash = '') => {
    await device.addInitScript(([address, name]) => {
      if (location.protocol === 'about:') return;
      localStorage.setItem('algoviz.live', address);
      sessionStorage.setItem('algoviz.test-account', name);
    }, [LIVE, as]);
    if (record) await setProgress(device, record);
    await device.goto(`${origin}/me/${hash}`);
    await device.waitForSelector('.account-test');
  };
  const signIn = async (device) => {
    await device.click('.account-test');
    await device.waitForFunction(() => document.querySelector('.account-sync').textContent === 'This browser and your account are in step.');
    await device.waitForSelector('.boards-me');
  };
  const points = (device, wanted) => device.waitForFunction((text) => document.querySelector('.me-points strong').textContent === text, String(wanted));
  const mine = (device) => device.$eval('.boards-me', (row) => [...row.cells].map((cell) => cell.textContent));

  try {
    // One topic watched and passed, another watched: 10 + 30 + 10.
    await open(page, `${run}-a`, {
      watched: { 'sorting/quicksort': { at: now - 3000 }, 'sorting/heapsort': { at: now - 2000 } },
      quizzes: { 'sorting/quicksort': [{ at: now - 1000, right: 5, asked: 5 }] },
    });
    await points(page, 50);
    expect(await page.isVisible('.account-out'), 'someone signed out is not asked to sign in');
    await page.waitForFunction(() => document.querySelector('.boards-you').textContent === 'Sign in above to take a place.');
    expect((await page.locator('.boards-me').count()) === 0 && (await page.isHidden('.boards-more')), 'someone signed out has a place, or can start a class');

    await signIn(page);
    const first = await page.textContent('.account-handle');
    expect(/^[A-Z][a-z]+ [A-Z][a-z]+ \d{4}$/.test(first), `the handle is "${first}"`);
    expect(await page.isHidden('.account-out'), 'someone signed in is still asked to sign in');
    expect(/ this week · .* of all time · 50 points on the board\.$/.test(await page.textContent('.account-rank span')), await page.textContent('.account-rank'));
    const row = await mine(page);
    expect(row[1] === `${first} (you)` && row[2] === '2' && row[3] === '1' && row[4] === '50', `this week's board has ${row.join(' | ')}`);
    await page.click('.boards-span [data-span=all]');
    await page.waitForFunction(() => document.querySelector('.boards-about').textContent.startsWith('Points earned since the start'));
    expect((await mine(page))[4] === '50', 'the board of all time has other points');
    await page.click('.boards-span [data-span=week]');

    // Another handle, if this one does not suit.
    await page.click('.account-reroll');
    await page.waitForFunction((was) => document.querySelector('.account-handle').textContent !== was, first);
    const handle = await page.textContent('.account-handle');
    await page.waitForFunction((called) => document.querySelector('.boards-me th')?.textContent === `${called} (you)`, handle);

    // The same account on a second device, which has done nothing: what the first did arrives.
    const second = await another();
    await open(second, `${run}-a`);
    await points(second, 0);
    await signIn(second);
    await points(second, 50);
    expect((await second.textContent('.account-handle')) === handle, 'the second device is someone else');
    // What is done there, on any page, is sent a few seconds later, and is on the first device when it next looks.
    await second.goto(`${origin}/about/`);
    await second.evaluate(([key, at]) => {
      const record = JSON.parse(localStorage.getItem(key));
      record.watched['sorting/merge-sort'] = { at };
      localStorage.setItem(key, JSON.stringify(record));
    }, [PROGRESS, Date.now()]);
    await second.waitForFunction(([note, key]) => JSON.parse(localStorage.getItem(note)).sent === localStorage.getItem(key), ['algoviz.account', PROGRESS], { timeout: 20000 });
    await page.reload();
    await points(page, 60);
    await page.waitForFunction(() => document.querySelector('.boards-me td:last-child')?.textContent === '60');

    // A board for a class, and its code.
    await page.click('.boards-more summary');
    await page.fill('#boards-start-name', 'Algorithms 101');
    await page.click('.boards-start button');
    await page.waitForFunction(() => document.querySelector('.boards-pick [aria-pressed=true]')?.textContent === 'Algorithms 101');
    const code = /^Its code is ([A-Z2-9]{3}) ([A-Z2-9]{3})\. Give it to your class\.$/.exec(await page.textContent('.boards-code'));
    expect(code !== null, `the class says: ${await page.textContent('.boards-code')}`);
    expect((await page.isVisible('.boards-end')) && (await page.isHidden('.boards-leave')), 'the one who started a class cannot delete it, or can leave it');
    await page.waitForFunction(() => document.querySelectorAll('.boards-table tbody tr').length === 1 && document.querySelector('.boards-me') !== null);

    // Someone else follows the link their lecturer gave, signs in and joins.
    const student = await another();
    await open(student, `${run}-b`, { watched: { 'graphs/dijkstra': { at: now - 500 } }, quizzes: {} }, `#join=${code[1]}${code[2]}`);
    await student.waitForFunction(() => !document.querySelector('.account').hidden);
    expect(await student.isVisible('.account-invite'), 'someone sent by a class link is not told what signing in is for');
    // Signing in with Google or GitHub is a visit there and back, and the address that comes back has lost its end.
    await student.evaluate(() => history.replaceState(null, '', location.pathname));
    await student.reload();
    await signIn(student);
    await student.waitForFunction((typed) => document.querySelector('#boards-join-code').value === typed, `${code[1]} ${code[2]}`);
    expect(await student.isVisible('#boards-join-code'), 'the code is filled in out of sight');
    expect(await student.evaluate(() => {
      const button = document.querySelector('.boards-join button');
      const box = button.getBoundingClientRect();
      return document.activeElement === button && box.top >= 0 && box.bottom <= innerHeight;
    }), 'the box to join by is filled in somewhere down the page, where nobody is looking');
    expect(/^Points earned since (Sun|Mon|Tues)day \d+ [A-Z][a-z]+( \d{4})?, \d\d:\d\d: /.test(await student.textContent('.boards-about')), `the week's board says: ${await student.textContent('.boards-about')}`);
    await student.click('.boards-join button');
    await student.waitForFunction(() => document.querySelector('.boards-pick [aria-pressed=true]')?.textContent === 'Algorithms 101' && document.querySelectorAll('.boards-table tbody tr').length === 2);
    const rows = await student.$$eval('.boards-table tbody tr', (trs) => trs.map((tr) => [tr.className, ...[...tr.cells].map((cell) => cell.textContent)].join('|')));
    const theirs = await student.textContent('.account-handle');
    expect(rows[0] === `|1st|${handle}|2|1|60` && rows[1] === `boards-me|2nd|${theirs} (you)|1|0|10`, `the class board reads ${rows.join(' / ')}`);
    expect((await student.isVisible('.boards-leave')) && (await student.isHidden('.boards-end')), 'a member can delete the class, or cannot leave it');
    await student.setViewportSize({ width: 320, height: 640 });
    const over = await student.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(over <= 0, `signed in, with a class board, the page is ${over} pixels wider than a 320 pixel screen`);
    await student.setViewportSize({ width: 1280, height: 900 });
    await student.click('.boards-leave');
    await student.waitForFunction(() => document.querySelector('.boards-pick').hidden && document.querySelector('.boards-class').hidden);
    // A code nobody has is said to be one.
    await student.fill('#boards-join-code', 'zzz zz9');
    await student.click('.boards-join button');
    await student.waitForFunction(() => document.querySelector('.boards-trouble').textContent.startsWith('There is no class board with that code.'));

    // Back in with the code, and then taken out by the one who started the board: for good.
    await student.fill('#boards-join-code', `${code[1]}${code[2]}`);
    await student.click('.boards-join button');
    await student.waitForFunction(() => document.querySelector('.boards-pick [aria-pressed=true]')?.textContent === 'Algorithms 101');
    await page.click('.boards-pick [aria-pressed=true]');
    await page.waitForSelector('.boards-remove');
    expect((await page.locator('.boards-remove').count()) === 1 && (await page.locator('.boards-me .boards-remove').count()) === 0, 'the one who started the board can remove themself, or cannot remove a member');
    expect((await student.locator('.boards-remove').count()) === 0, 'a member can remove another');
    await page.click('.boards-remove');
    expect((await page.textContent('.boards-remove')) === 'Remove for good?' && (await page.getAttribute('.boards-remove', 'aria-label')).includes('for good?'), 'a member goes without a second question, or it is asked only of those who can see');
    await page.click('.boards-remove');
    await page.waitForFunction(() => document.querySelectorAll('.boards-table tbody tr').length === 1 && document.querySelector('.boards-remove') === null);
    await student.reload();
    await student.waitForFunction(() => !document.querySelector('.boards').hidden && document.querySelector('.boards-pick').hidden && !document.querySelector('.boards-more').hidden);
    // (The link they first came by is still in the address, so the box may be open and filled in already.)
    await student.evaluate(() => (document.querySelector('.boards-more').open = true));
    await student.fill('#boards-join-code', `${code[1]}${code[2]}`);
    await student.click('.boards-join button');
    await student.waitForFunction(() => document.querySelector('.boards-trouble').textContent === 'The one who started that board has taken this account out of it.');

    // The board counts no more than 2,000 points a day from one account. Sixty topics watched and passed are
    // 2,400: the page shows them all, the board the first 1,980, and says that the rest wait.
    const keen = await another();
    const many = await page.evaluate(() => JSON.parse(document.getElementById('me-outline').textContent).modules.flatMap((module) => module.topics.map(([id]) => id)).slice(0, 60));
    await open(keen, `${run}-c`, {
      watched: Object.fromEntries(many.map((id, k) => [id, { at: now - 100000 + k }])),
      quizzes: Object.fromEntries(many.map((id, k) => [id, [{ at: now - 50000 + k, right: 5, asked: 5 }]])),
    });
    await signIn(keen);
    await points(keen, '2,400');
    expect((await keen.textContent('.account-rank span')).endsWith('1,980 points on the board.'), await keen.textContent('.account-rank span'));
    expect((await keen.isVisible('.account-waiting')) && (await keen.textContent('.account-waiting')).startsWith('420 more points are waiting to be counted.'), await keen.textContent('.account-waiting'));
    expect((await mine(keen))[4] === '1,980' && (await page.isHidden('.account-waiting')), 'the board does not show what was counted, or points wait for someone with few');

    // Signing out leaves the progress where it was.
    await student.click('.account-signout');
    await student.waitForSelector('.account-out', { state: 'visible' });
    await points(student, 10);
    expect(await student.evaluate(() => localStorage.getItem('algoviz.account') === null), 'the browser still takes itself for signed in');

    // Deleting the account takes it off every device and every board, and leaves this browser its record.
    await page.click('.account-delete');
    expect(await page.isVisible('.account-sure'), 'the account goes without a second question');
    await page.click('.account-delete-yes');
    await page.waitForSelector('.account-out', { state: 'visible' });
    expect((await page.textContent('.account-trouble')) === 'Your account is deleted. Your progress is still kept in this browser.', await page.textContent('.account-trouble'));
    await points(page, 60);
    await page.waitForFunction(() => document.querySelector('.boards-me') === null && document.querySelector('.boards-pick').hidden);
    await second.goto(`${origin}/me/`);
    await second.waitForSelector('.account-out', { state: 'visible' });
    for (const other of [second, student, keen]) expect(other.broken.length === 0, `errors on another device: ${other.broken.join(' | ')}`);
  } finally {
    for (const context of others) await context.close();
  }
});

await browser.close();
server.close();
stopService?.();
const report = process.argv.find((arg) => arg.startsWith('--report='))?.slice('--report='.length);
if (report) writeFileSync(report, JSON.stringify({ failed: [...failedGroups], skipped: [...skippedGroups] }));
if (failed > 0) {
  console.log(`${failed} failed`);
  process.exit(1);
}
