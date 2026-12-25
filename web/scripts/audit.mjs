// Looks at every topic's animation the way a reader's screen shows it, and measures what can go
// wrong with a picture: text too small to read, labels on top of one another or cut off at the
// edge of the stage, a drawing that fills little of the stage or runs off it, an empty stage in the
// middle of a run, a caption or a key that takes too much room, a page wider than a phone, and
// errors in the browser's console.
//
// Each topic's page of the built site is opened at three screen sizes and stepped to five points of
// its first input. The measurements go to .cache/audit/measures.jsonl, one line per topic and
// screen, with a picture of the stage half way through beside them. A run that is interrupted
// picks up where it stopped. `node scripts/audit-report.mjs` turns the measurements into a list.
//
//   node scripts/audit.mjs                 every topic (about 40 minutes)
//   node scripts/audit.mjs sorting/        only the topics whose id contains "sorting/"
//   node scripts/audit.mjs --fresh ...     measure again what has been measured
//   node scripts/audit.mjs --screens=phone  only these of the three screens
//   node scripts/audit.mjs --sample=25     every 25th topic: the check that runs with every build

import { appendFileSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { availableParallelism } from 'node:os';
import { dirname, extname, join, normalize, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

import { sampled } from './checks.mjs';

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');
/** The built site; AUDIT_DIST names another copy of it, so that a long audit is not disturbed by a new build. */
const dist = process.env.AUDIT_DIST ?? join(web, 'dist');
const catalog = resolve(web, '..', 'catalog');
const out = join(web, '.cache', 'audit');
const measures = join(out, 'measures.jsonl');

export const SCREENS = {
  desktop: { width: 1920, height: 1080 },
  // What a browser's own bars leave of a 1366 by 768 screen.
  laptop: { width: 1366, height: 664 },
  phone: { width: 390, height: 844, isMobile: true, hasTouch: true },
};
/** The points of the recording that are looked at, as parts of its length. */
const POINTS = [0, 0.25, 0.5, 0.75, 1];

const args = process.argv.slice(2);
const fresh = args.includes('--fresh');
const filter = args.find((arg) => !arg.startsWith('--')) ?? '';
/** With --topics=a/b,c/d only those topics are looked at. */
const chosen = args.find((arg) => arg.startsWith('--topics='))?.split('=')[1].split(',') ?? null;
const screens = args.find((arg) => arg.startsWith('--screens='))?.split('=')[1].split(',') ?? Object.keys(SCREENS);
/** With --sample=N, only every Nth topic is looked at: a check short enough to run with every build. */
const sample = Number(args.find((arg) => arg.startsWith('--sample='))?.split('=')[1] ?? 1) || 1;

function walk(dir) {
  return readdirSync(dir).sort().flatMap((name) => {
    const path = join(dir, name);
    return statSync(path).isDirectory() ? walk(path) : [path];
  });
}

const TYPES = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
  '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.woff2': 'font/woff2',
  '.wasm': 'application/wasm', '.webmanifest': 'application/manifest+json',
};

export function serve() {
  const server = createServer((request, response) => {
    let path = normalize(decodeURIComponent(new URL(request.url, 'http://localhost').pathname));
    if (path.endsWith('/')) path += 'index.html';
    const file = join(dist, path);
    if (!file.startsWith(dist) || !existsSync(file) || statSync(file).isDirectory()) {
      response.writeHead(404).end();
      return;
    }
    response.writeHead(200, { 'Content-Type': TYPES[extname(file)] ?? 'application/octet-stream' }).end(readFileSync(file));
  });
  return new Promise((done) => server.listen(0, '127.0.0.1', () => done(server)));
}

/**
 * Runs in the page: go to a step, let the picture settle, and measure it. Everything is in CSS pixels
 * of the stage. The stage is also drawn with nothing on it, to tell the drawing from the backdrop.
 */
function measureInPage(step) {
  const player = document.querySelector('algo-player');
  const stage = player.stage;
  const host = player.el.stage;
  const scrub = player.el.scrub;
  scrub.value = String(step);
  scrub.dispatchEvent(new Event('input', { bubbles: true }));
  // Two frames at an endless rate: the first sets every target, the second finds everything there.
  stage.render(0, Infinity);
  stage.render(0, Infinity);

  // What a label is on its way to is what counts, not where it is in the middle of its move.
  if (!document.getElementById('audit-still')) {
    const still = document.createElement('style');
    still.id = 'audit-still';
    still.textContent = 'algo-player .ap-label { transition: none !important; }';
    document.head.append(still);
  }

  const box = host.getBoundingClientRect();
  const W = Math.max(1, Math.round(box.width / 2));
  const H = Math.max(1, Math.round(box.height / 2));
  // The glow around bright things is switched off while measuring: it tints the backdrop far from what is drawn.
  const bloom = stage.bloom.enabled;
  stage.bloom.enabled = false;
  const grab = () => {
    stage.render(0, Infinity);
    const copy = new OffscreenCanvas(W, H);
    const context = copy.getContext('2d', { willReadFrequently: true });
    context.drawImage(stage.renderer.domElement, 0, 0, W, H);
    return context.getImageData(0, 0, W, H).data;
  };
  // A structure the run has not made yet is hidden, and has to stay so.
  const present = stage.views.map((view) => view.group.visible);
  for (const view of stage.views) view.group.visible = false;
  const blank = grab();
  stage.views.forEach((view, k) => { view.group.visible = present[k]; });
  const drawn = grab();
  stage.bloom.enabled = bloom;
  stage.render(0, Infinity);
  let count = 0;
  let left = W, right = -1, top = H, bottom = -1;
  const edge = { left: 0, right: 0, top: 0, bottom: 0 };
  for (let y = 0; y < H; y++) {
    for (let x = 0; x < W; x++) {
      const k = (y * W + x) * 4;
      if (Math.abs(drawn[k] - blank[k]) + Math.abs(drawn[k + 1] - blank[k + 1]) + Math.abs(drawn[k + 2] - blank[k + 2]) < 40) continue;
      count++;
      if (x < left) left = x;
      if (x > right) right = x;
      if (y < top) top = y;
      if (y > bottom) bottom = y;
      if (x === 0) edge.left++;
      if (x === W - 1) edge.right++;
      if (y === 0) edge.top++;
      if (y === H - 1) edge.bottom++;
    }
  }
  const scaleX = box.width / W;
  const scaleY = box.height / H;
  const picture = count === 0 ? null : { left: left * scaleX, top: top * scaleY, right: (right + 1) * scaleX, bottom: (bottom + 1) * scaleY };

  // The labels: the pieces of text the renderer lays over the drawing.
  const labels = [];
  for (const element of host.querySelectorAll('.ap-labels > *')) {
    const style = getComputedStyle(element);
    const text = (element.textContent ?? '').trim();
    if (style.display === 'none' || style.visibility === 'hidden' || Number(style.opacity) < 0.3 || text === '') continue;
    const r = element.getBoundingClientRect();
    if (r.width < 1 || r.height < 1) continue;
    // The smallest text inside the label is what has to be read.
    let font = parseFloat(style.fontSize);
    for (const inner of element.querySelectorAll('*')) {
      if ((inner.textContent ?? '').trim() !== '' && inner.children.length === 0) font = Math.min(font, parseFloat(getComputedStyle(inner).fontSize));
    }
    let cut = element.scrollWidth > element.clientWidth + 1 && style.overflow !== 'visible';
    for (const inner of element.querySelectorAll('*')) {
      if (inner.scrollWidth > inner.clientWidth + 1 && getComputedStyle(inner).overflow !== 'visible' && getComputedStyle(inner).display !== 'inline') cut = true;
    }
    labels.push({
      text: text.slice(0, 40), cls: element.className, font, cut,
      left: r.left - box.left, top: r.top - box.top, right: r.right - box.left, bottom: r.bottom - box.top,
    });
  }

  /** The class that says what a label is: `ap-index` of `ap-label ap-index ap-end`. */
  const kindOf = (l) => l.cls.split(' ').find((c) => c.startsWith('ap-') && c !== 'ap-label') ?? 'other';
  const inside = (l) => l.right > 0 && l.left < box.width && l.bottom > 0 && l.top < box.height;
  const shown = labels.filter(inside);
  const clipped = shown.filter((l) => l.left < -2 || l.top < -2 || l.right > box.width + 2 || l.bottom > box.height + 2);
  const gone = labels.length - shown.length;
  const overlaps = [];
  for (let a = 0; a < shown.length; a++) {
    for (let b = a + 1; b < shown.length; b++) {
      const p = shown[a];
      const q = shown[b];
      const w = Math.min(p.right, q.right) - Math.max(p.left, q.left);
      const h = Math.min(p.bottom, q.bottom) - Math.max(p.top, q.top);
      if (w <= 1 || h <= 1) continue;
      const least = Math.min((p.right - p.left) * (p.bottom - p.top), (q.right - q.left) * (q.bottom - q.top));
      if ((w * h) / least > 0.3) overlaps.push([p.text, q.text, p.cls, q.cls]);
    }
  }

  const legend = host.querySelector('.ap-legend')?.getBoundingClientRect();
  const legendBox = legend && legend.height > 0 ? { left: legend.left - box.left, top: legend.top - box.top, right: legend.right - box.left, bottom: legend.bottom - box.top } : null;
  const underLegend = legendBox
    ? shown.filter((l) => Math.min(l.right, legendBox.right) - Math.max(l.left, legendBox.left) > 2 && Math.min(l.bottom, legendBox.bottom) - Math.max(l.top, legendBox.top) > 2).length
    : 0;

  // Everything drawn, picture and labels together.
  let all = picture ? { ...picture } : null;
  for (const l of shown) {
    all ??= { left: l.left, top: l.top, right: l.right, bottom: l.bottom };
    all.left = Math.min(all.left, l.left);
    all.top = Math.min(all.top, l.top);
    all.right = Math.max(all.right, l.right);
    all.bottom = Math.max(all.bottom, l.bottom);
  }
  const fonts = shown.map((l) => l.font).sort((a, b) => a - b);
  const caption = player.querySelector('.ap-caption');
  const captionStyle = caption ? getComputedStyle(caption) : null;
  const text = player.querySelector('.ap-text');
  return {
    step,
    stage: { width: Math.round(box.width), height: Math.round(box.height) },
    ink: count / (W * H),
    picture, all,
    edge: { left: edge.left / H, right: edge.right / H, top: edge.top / W, bottom: edge.bottom / W },
    labels: shown.length, gone,
    clipped: clipped.map((l) => l.text).slice(0, 6), clippedCount: clipped.length,
    overlaps: overlaps.slice(0, 6), overlapCount: overlaps.length,
    cut: shown.filter((l) => l.cut).map((l) => l.text).slice(0, 6), cutCount: shown.filter((l) => l.cut).length,
    fontMin: fonts[0] ?? null, fontMedian: fonts[Math.floor(fonts.length / 2)] ?? null,
    small: shown.filter((l) => l.font < 9.5).length,
    // Which kinds of label the small text is in, most common first: `ap-index 12`.
    smallBy: Object.entries(shown.filter((l) => l.font < 9.5).reduce((by, l) => ({ ...by, [kindOf(l)]: (by[kindOf(l)] ?? 0) + 1 }), {}))
      .sort((a, b) => b[1] - a[1]).slice(0, 4).map(([kind, n]) => `${kind} ${n}`),
    underLegend,
    legendHeight: legendBox ? legendBox.bottom - legendBox.top : 0,
    captionLines: caption && text ? Math.round(text.getBoundingClientRect().height / (parseFloat(captionStyle.lineHeight) || parseFloat(captionStyle.fontSize) * 1.4)) : 0,
    // The stage is empty and says when the picture starts.
    waiting: !(document.querySelector('.ap-waiting')?.hidden ?? true),
    pageOverflow: document.documentElement.scrollWidth - document.documentElement.clientWidth,
  };
}

async function look(browser, origin, topic, screenName) {
  const screen = SCREENS[screenName];
  const context = await browser.newContext({
    viewport: { width: screen.width, height: screen.height }, deviceScaleFactor: 1,
    isMobile: screen.isMobile ?? false, hasTouch: screen.hasTouch ?? false, serviceWorkers: 'block',
  });
  const page = await context.newPage();
  const errors = [];
  page.on('console', (message) => {
    if (message.type() === 'error') errors.push(message.text().slice(0, 200));
  });
  page.on('pageerror', (error) => errors.push(String(error).slice(0, 200)));
  try {
    await page.goto(`${origin}/topics/${topic.id}/#input=${topic.inputs[0].id}`, { waitUntil: 'load' });
    await page.waitForFunction(() => Number(document.querySelector('.ap-scrub')?.max) > 0, null, { timeout: 30000 });
    await page.evaluate(() => document.fonts.ready);
    await page.waitForTimeout(250);
    const length = await page.evaluate(() => Number(document.querySelector('.ap-scrub').max));
    const steps = [...new Set(POINTS.map((point) => Math.round(point * length)))];
    const samples = [];
    for (const step of steps) {
      samples.push(await page.evaluate(measureInPage, step));
      if (step === Math.round(0.5 * length) || process.env.AUDIT_SHOTS === 'all') {
        const dir = join(out, 'shots', screenName, dirname(topic.id));
        mkdirSync(dir, { recursive: true });
        await page.evaluate(() => {
          const player = document.querySelector('algo-player');
          player.el.stage.scrollIntoView({ block: 'center' });
        });
        const name = step === Math.round(0.5 * length) ? '' : `@${step}`;
        await page.locator('algo-player .ap-stage').screenshot({ path: join(dir, `${topic.id.split('/')[1]}${name}.jpg`), type: 'jpeg', quality: 70 });
      }
    }
    return { topic: topic.id, screen: screenName, length, samples, errors };
  } finally {
    await context.close();
  }
}

if (import.meta.url === `file://${process.argv[1]}`) {
  if (!existsSync(join(dist, 'index.html'))) {
    console.error('audit: build the site first (npm run build)');
    process.exit(1);
  }
  mkdirSync(out, { recursive: true });
  if (fresh && filter === '' && existsSync(measures)) rmSync(measures);
  const done = new Set();
  if (existsSync(measures) && !fresh) {
    for (const line of readFileSync(measures, 'utf-8').split('\n')) {
      if (line.trim()) {
        const row = JSON.parse(line);
        done.add(`${row.topic} ${row.screen}`);
      }
    }
  }
  const found = new Map(
    walk(catalog)
      .filter((path) => path.endsWith('topic.json'))
      .map((path) => JSON.parse(readFileSync(path, 'utf-8')))
      .filter((topic) => topic.id.includes(filter) && (!chosen || chosen.includes(topic.id)))
      .map((topic) => [topic.id, topic]),
  );
  // Which topics a sample holds is also worked out by checks.mjs, from the names of the files alone.
  const topics = sampled(found.keys(), sample).map((id) => found.get(id));
  const queue = topics.flatMap((topic) => screens.map((screen) => ({ topic, screen }))).filter((job) => !done.has(`${job.topic.id} ${job.screen}`));
  const total = queue.length;
  const server = await serve();
  const origin = `http://127.0.0.1:${server.address().port}`;
  let finished = 0;
  const failed = [];
  const worker = async () => {
    if (queue.length === 0) return;
    const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_PATH || undefined });
    for (let job = queue.shift(); job; job = queue.shift()) {
      let row = null;
      for (let attempt = 1; attempt <= 2 && !row; attempt++) {
        try {
          row = await look(browser, origin, job.topic, job.screen);
        } catch (error) {
          if (attempt === 2) row = { topic: job.topic.id, screen: job.screen, length: 0, samples: [], errors: [`audit: ${String(error).split('\n')[0]}`], failed: true };
        }
      }
      if (row.failed) failed.push(`${row.topic} ${row.screen}`);
      appendFileSync(measures, `${JSON.stringify(row)}\n`);
      if (++finished % 100 === 0) console.log(`audit: ${finished} of ${total}`);
    }
    await browser.close();
  };
  await Promise.all(Array.from({ length: Math.min(total, availableParallelism()) }, worker));
  server.close();
  writeFileSync(join(out, 'failed.txt'), failed.join('\n'));
  console.log(`audit: ${total} looked at, ${failed.length} could not be opened; measurements in ${measures}`);
}
