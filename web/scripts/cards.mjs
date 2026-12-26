// After the build: the picture shown when a link to a page is shared (its "card"), one per topic and one per badge.
//
// A card is 1200 x 630: the topic's stage part of the way through its first input, over a bar with
// the topic's title. It is a screenshot of the built site, taken in a headless browser, and written
// to dist/og/<topic id>.png, where the page's og:image tag points. dist/og/site.png, a card for the
// pages that are not topics, is made from two of them.
//
// Drawing every card takes half an hour, so each is kept in .cache/cards/ under a key made of what
// it shows: the recording, the title and the card's own layout. Only the cards whose key has changed
// are drawn again. The player's code is not part of the key, because most changes to it (a new
// button, a fix to the editor) leave the stage as it was: when the stage itself is drawn differently,
// add one to STAGE below, and every card is drawn again.
//
// A badge's card is drawn by its own page, on a canvas (site/src/lib/card.ts), and taken from there to
// dist/og/badge/<badge id>.png. All of them take a few seconds. They are kept in the same way, under a key
// made of the badge's words and the text of card.ts.
//
//   node scripts/cards.mjs            every topic and badge
//   node scripts/cards.mjs badge/     only the badges
//   node scripts/cards.mjs quicksort  only the topics whose id contains "quicksort"

import { createHash } from 'node:crypto';
import { copyFileSync, existsSync, mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { availableParallelism } from 'node:os';
import { dirname, extname, join, normalize, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const dist = join(web, 'dist');
const catalog = resolve(web, '..', 'catalog');
const cache = join(web, '.cache', 'cards');
const WIDTH = 1200;
const HEIGHT = 630;
const BAR = 118;
/** How far through the recording the picture is taken: far enough for the structure to have taken shape. */
const AT = 0.6;
/** The topics on the site's own card. */
const SITE_CARD = ['graphs/dijkstra', 'sorting/quicksort'];

const filter = process.argv[2] ?? '';

function walk(dir) {
  return readdirSync(dir).sort().flatMap((name) => {
    const path = join(dir, name);
    return statSync(path).isDirectory() ? walk(path) : [path];
  });
}

const modules = new Map(JSON.parse(readFileSync(join(catalog, 'modules.json'), 'utf-8')).modules.map((m) => [m.letter, m.name]));
const topics = walk(catalog)
  .filter((path) => path.endsWith('topic.json'))
  .map((path) => JSON.parse(readFileSync(path, 'utf-8')))
  .sort((a, b) => a.id.localeCompare(b.id));

/** Everything a topic's card shows, as one key. */
function keyOf(topic) {
  const trace = readFileSync(join(dist, 'traces', topic.id, `${topic.inputs[0].id}.json`));
  return createHash('sha256')
    .update(LOOK).update(topic.title).update(modules.get(topic.module) ?? '').update(trace)
    .digest('hex').slice(0, 20);
}

// -- the built site, served to the browser ---------------------------------------------------------

const TYPES = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
  '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.woff2': 'font/woff2',
  '.wasm': 'application/wasm', '.webmanifest': 'application/manifest+json',
};

function serve() {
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

// -- one card --------------------------------------------------------------------------------------

const BRAND = `<svg viewBox="0 0 32 32" width="44" height="44" aria-hidden="true">
  <rect x="3" y="17" width="5" height="12" rx="1.5" fill="#56B4E9"/><rect x="10" y="9" width="5" height="20" rx="1.5" fill="#E69F00"/>
  <rect x="17" y="13" width="5" height="16" rx="1.5" fill="#009E73"/><rect x="24" y="4" width="5" height="25" rx="1.5" fill="#CC79A7"/></svg>`;

/** Rearranges the embed page into a card: the stage on top, a bar with the title under it. */
const CARD_STYLE = `
  html, body { margin: 0; overflow: hidden; }
  body.bare main { padding: 0; }
  algo-player { display: block !important; }
  algo-player .ap-main > :not(.ap-stage), algo-player .ap-divider, algo-player .ap-side,
  algo-player .ap-message, algo-player .ap-quiz { display: none !important; }
  algo-player .ap-stage {
    position: fixed; left: 0; top: 0; width: ${WIDTH}px; height: ${HEIGHT - BAR}px;
    aspect-ratio: auto; min-height: 0; max-height: none; border: 0; border-radius: 0; box-shadow: none;
  }
  .card-bar {
    position: fixed; left: 0; top: ${HEIGHT - BAR}px; width: ${WIDTH}px; height: ${BAR}px; box-sizing: border-box;
    display: flex; align-items: center; gap: 28px; padding: 0 40px;
    background: var(--panel, #0d1424); border-top: 1px solid var(--border, #1f2a44); color: var(--text, #e8edf7);
    font-family: var(--font-ui, system-ui, sans-serif);
  }
  .card-words { flex: 1; min-width: 0; }
  .card-module { font-size: 21px; color: var(--muted, #94a3b8); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .card-title { font-weight: 700; letter-spacing: -0.02em; line-height: 1.1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .card-brand { display: flex; align-items: center; gap: 12px; font-size: 25px; font-weight: 650; white-space: nowrap; }
`;

/** The layout of a card, as part of its key. Change DRAWN when draw() changes in a way these do not show. */
const DRAWN = 1;
/** How the player draws a stage. Add one when that changes in a way a card would show. */
const STAGE = 1;
const LOOK = JSON.stringify([DRAWN, STAGE, WIDTH, HEIGHT, BAR, AT, BRAND, CARD_STYLE]);

async function draw(context, origin, topic) {
  const page = await context.newPage();
  try {
    await page.goto(`${origin}/embed/${topic.id}/#input=${topic.inputs[0].id}`, { waitUntil: 'load' });
    await page.addStyleTag({ content: CARD_STYLE });
    await page.evaluate(({ title, module, brand }) => {
      const bar = document.createElement('div');
      bar.className = 'card-bar';
      bar.innerHTML = `<div class="card-words"><div class="card-module"></div><div class="card-title"></div></div><div class="card-brand">${brand}<span>Visual Algorithms</span></div>`;
      bar.querySelector('.card-module').textContent = module;
      const heading = bar.querySelector('.card-title');
      heading.textContent = title;
      // A long title is set smaller, so it is cut short only when it is very long.
      heading.style.fontSize = `${title.length > 44 ? 30 : title.length > 30 ? 38 : 48}px`;
      document.body.append(bar);
    }, { title: topic.title, module: modules.get(topic.module) ?? '', brand: BRAND });
    // The recording has arrived when the slider knows how many steps there are.
    await page.waitForFunction(() => Number(document.querySelector('.ap-scrub')?.max) > 0, null, { timeout: 30000 });
    await page.evaluate((at) => {
      const scrub = document.querySelector('.ap-scrub');
      scrub.value = String(Math.max(1, Math.round(Number(scrub.max) * at)));
      scrub.dispatchEvent(new Event('input', { bubbles: true }));
    }, AT);
    await page.evaluate(() => document.fonts.ready);
    // The stage has been given a new size and a new step: let it lay itself out and settle.
    await page.waitForTimeout(700);
    return await page.screenshot({ type: 'png', clip: { x: 0, y: 0, width: WIDTH, height: HEIGHT } });
  } finally {
    await page.close();
  }
}

/** The card for the pages that are not topics: the site's name beside two stages. */
async function drawSiteCard(context, pictures) {
  const page = await context.newPage();
  const stages = pictures.map((png) => `<div class="tile" style="background-image:url(data:image/png;base64,${png.toString('base64')})"></div>`);
  await page.setContent(`<!doctype html><style>
    html, body { margin: 0; }
    body { width: ${WIDTH}px; height: ${HEIGHT}px; display: flex; background: #070b16; color: #e8edf7; font-family: Inter, system-ui, sans-serif; }
    .words { flex: 0 0 470px; box-sizing: border-box; padding: 0 20px 0 56px; display: flex; flex-direction: column; justify-content: center; }
    .brand { display: flex; align-items: center; gap: 14px; font-size: 30px; font-weight: 650; }
    h1 { margin: 34px 0 20px; font-size: 62px; line-height: 1.04; letter-spacing: -0.03em; }
    p { margin: 0; font-size: 25px; line-height: 1.4; color: #94a3b8; }
    .tiles { flex: 1; display: grid; grid-template-rows: 1fr 1fr; gap: 14px; padding: 36px 40px 36px 0; }
    /* Each tile shows the stage of a topic's card, without the bar under it. */
    .tile { border-radius: 14px; border: 1px solid #1f2a44; background-size: 100% auto; background-position: center top; background-repeat: no-repeat; background-color: #0b1020; }
  </style><div class="words"><div class="brand">${BRAND}<span>Visual Algorithms</span></div>
  <h1>Watch the code run.</h1><p>${topics.length} algorithms and data structures, animated, as real code in eight languages.</p></div>
  <div class="tiles">${stages.join('')}</div>`);
  const png = await page.screenshot({ type: 'png', clip: { x: 0, y: 0, width: WIDTH, height: HEIGHT } });
  await page.close();
  return png;
}

// -- all of them -----------------------------------------------------------------------------------

if (!existsSync(join(dist, 'index.html'))) {
  console.error('cards: build the site first (npm run build)');
  process.exit(1);
}
mkdirSync(cache, { recursive: true });
const indexPath = join(cache, 'index.json');
const index = existsSync(indexPath) ? JSON.parse(readFileSync(indexPath, 'utf-8')) : {};
const cached = (topic) => join(cache, `${topic.id.replace('/', '--')}.png`);
// Keys once took in the player's built files, so every change to the player drew every card again.
// Cards kept under those keys were up to date when the keys changed, and are taken over as they are.
const KEYS = 2;
if (index['keys'] !== KEYS) {
  for (const topic of topics) if (index[topic.id] && existsSync(cached(topic))) index[topic.id] = keyOf(topic);
  index['keys'] = KEYS;
  writeFileSync(indexPath, JSON.stringify(Object.fromEntries(Object.entries(index).sort()), null, 1));
}
const published = (topic) => join(dist, 'og', `${topic.id}.png`);

const wanted = topics.filter((topic) => topic.id.includes(filter));
const stale = wanted.filter((topic) => index[topic.id] !== keyOf(topic) || !existsSync(cached(topic)));
const failed = [];

// Pages of one site in one browser share a process, and so take turns. A browser each lets them draw at once.
async function open() {
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_PATH || undefined });
  const context = await browser.newContext({ viewport: { width: WIDTH, height: HEIGHT }, deviceScaleFactor: 1, serviceWorkers: 'block' });
  return { browser, context };
}

if (stale.length > 0) {
  const server = await serve();
  const origin = `http://127.0.0.1:${server.address().port}`;
  const queue = [...stale];
  let done = 0;
  const worker = async () => {
    if (queue.length === 0) return;
    const { browser, context } = await open();
    for (let topic = queue.shift(); topic; topic = queue.shift()) {
      let png = null;
      for (let attempt = 1; attempt <= 2 && !png; attempt++) {
        try {
          png = await draw(context, origin, topic);
        } catch (error) {
          if (attempt === 2) failed.push(`${topic.id}: ${String(error).split('\n')[0]}`);
        }
      }
      if (png) {
        writeFileSync(cached(topic), png);
        index[topic.id] = keyOf(topic);
      }
      if (++done % 50 === 0) console.log(`cards: ${done} of ${stale.length} drawn`);
    }
    await browser.close();
  };
  await Promise.all(Array.from({ length: Math.min(stale.length, availableParallelism()) }, worker));
  writeFileSync(indexPath, JSON.stringify(Object.fromEntries(Object.entries(index).sort()), null, 1));

  server.close();
}

for (const line of failed) console.error(`cards: could not draw ${line}`);
if (failed.length > 0) process.exit(1);

// The site's own card, drawn again when either of its two stages or its words change.
if (filter === '') {
  const chosen = SITE_CARD.map((id) => topics.find((topic) => topic.id === id)).filter(Boolean);
  const two = [...chosen, ...topics].slice(0, 2).map((topic) => readFileSync(cached(topic)));
  const key = createHash('sha256').update(drawSiteCard.toString()).update(BRAND).update(String(topics.length)).update(two[0]).update(two[1]).digest('hex').slice(0, 20);
  if (index['site'] !== key || !existsSync(join(cache, 'site.png'))) {
    const { browser, context } = await open();
    writeFileSync(join(cache, 'site.png'), await drawSiteCard(context, two));
    await browser.close();
    index['site'] = key;
    writeFileSync(indexPath, JSON.stringify(Object.fromEntries(Object.entries(index).sort()), null, 1));
  }
  mkdirSync(join(dist, 'og'), { recursive: true });
  copyFileSync(join(cache, 'site.png'), join(dist, 'og', 'site.png'));
}

// The badges' cards. The pages of the site say which badges there are, and what each card says.
const badgePages = join(dist, 'badge');
const drawing = readFileSync(join(web, 'site', 'src', 'lib', 'card.ts'));
const badges = (existsSync(badgePages) ? readdirSync(badgePages).sort() : []).map((name) => ({ id: `badge/${name}` })).filter((badge) => badge.id.includes(filter));
for (const badge of badges) {
  const canvas = /<canvas class="badge-card"[^>]*>/.exec(readFileSync(join(dist, badge.id, 'index.html'), 'utf-8'));
  if (!canvas) throw new Error(`cards: the page of ${badge.id} has no card on it`);
  badge.key = createHash('sha256').update(drawing).update(canvas[0]).digest('hex').slice(0, 20);
}
const staleBadges = badges.filter((badge) => index[badge.id] !== badge.key || !existsSync(cached(badge)));
if (staleBadges.length > 0) {
  const server = await serve();
  const { browser, context } = await open();
  const page = await context.newPage();
  for (const badge of staleBadges) {
    await page.goto(`http://127.0.0.1:${server.address().port}/${badge.id}/`, { waitUntil: 'load' });
    await page.waitForSelector('.badge-card[data-drawn]', { timeout: 30000 });
    const png = await page.evaluate(() => document.querySelector('.badge-card').toDataURL('image/png'));
    writeFileSync(cached(badge), Buffer.from(png.slice(png.indexOf(',') + 1), 'base64'));
    index[badge.id] = badge.key;
  }
  await browser.close();
  server.close();
  writeFileSync(indexPath, JSON.stringify(Object.fromEntries(Object.entries(index).sort()), null, 1));
}

for (const topic of [...wanted, ...badges]) {
  mkdirSync(dirname(published(topic)), { recursive: true });
  copyFileSync(cached(topic), published(topic));
}
const drawn = stale.length + staleBadges.length;
console.log(`cards: ${wanted.length + badges.length} in dist/og (${drawn} drawn, ${wanted.length + badges.length - drawn} from the cache)`);
