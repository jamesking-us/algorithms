// Which browser checks a change touches, so that a build runs those and no others.
//
// The checks (scripts/smoke.mjs, and the look at a sample of the animations in scripts/audit.mjs) take
// about 25 minutes of a build together. Each belongs to a group, named by the word before the colon in
// its name, and each group depends on some of the files of the repository: RULES says which. A group's
// fingerprint is taken from the contents of those files. When a group passes, its fingerprint is written
// down; a later build runs a group only if its fingerprint is not the one written down. So what decides
// is what the files hold, not which commit came before: a build that failed wrote nothing down, and its
// checks are run again.
//
// A file no rule names counts for every group, so a new file is never overlooked. Two files are read more
// closely: of smoke.mjs, a group depends on its own checks and on what all of them share, and of the
// lessons, the audit depends on those of the topics it looks at.
//
//   node scripts/checks.mjs plan [passed.json]     say what would run, and why
//   node scripts/checks.mjs run [passed.json]      run it, and write down what passed
//   CHECKS=all node scripts/checks.mjs run ...     run everything all the same

import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { appendFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

/** The groups of scripts/smoke.mjs, and `audit` for the look at a sample of the animations. */
export const GROUPS = [
  'editor', 'lecture', 'compare', 'race', 'growth', 'phone', 'predict', 'handout', 'invariant',
  'sound', 'voice', 'film', 'progress', 'map', 'review', 'me', 'share', 'account', 'today', 'challenge', 'choose', 'agents', 'live', 'audit',
];

/** Raise this to have every group run once more, whatever has been written down. */
const VERSION = 1;

/** A build looks at every 25th topic on three screens; `npm run audit` looks at all of them. */
export const SAMPLE = 25;

/** Every nth of these topics, in the order of their ids: the ones a build looks at. */
export function sampled(ids, n = SAMPLE) {
  return [...ids].sort((a, b) => a.localeCompare(b)).filter((_, k) => k % n === 0);
}

const ALL = GROUPS;
const NONE = [];
const but = (...left) => GROUPS.filter((group) => !left.includes(group));
/** The checks that run code a reader wrote, or count the work of a run, in the browser. */
const RUNS_CODE = ['editor', 'invariant', 'phone', 'race', 'growth'];
/** The pages that show what a reader has watched, answered and earned. */
const KEPT = ['map', 'progress', 'review', 'me', 'share', 'challenge', 'phone'];
const MEASURED = ['race', 'growth', 'phone'];

/**
 * The first rule that matches a path decides. Only the folders in ROOTS are looked at: a change anywhere
 * else (the README, the roadmap, the live service) touches no check.
 */
export const ROOTS = ['web', 'catalog', 'impl', 'spec', 'tools', 'live'];
export const RULES = [
  // The service of live lectures, accounts and leaderboards.
  [/^live\//, ['live', 'account']],
  // Tests that run without a browser, and scripts that draw no page.
  [/^web\/(site|player)\/test\//, NONE],
  [/^web\/scripts\/(cards|offline-manifest)\.mjs$/, NONE],
  [/^web\/scripts\/audit-report\.mjs$/, ['audit']],
  // The checks themselves, when their text is not at hand to be read group by group (see `shares`).
  [/^web\/scripts\/smoke\.mjs$/, but('audit')],
  [/^web\/scripts\/copy-pyodide\.mjs$/, RUNS_CODE],

  // The player: a part with one job touches the checks of that job, the rest touches everything.
  [/^web\/player\/src\/(film\.ts|gifenc\.d\.ts)$/, ['film']],
  [/^web\/player\/src\/sound\.ts$/, ['sound', 'film']],
  [/^web\/player\/src\/speech\.ts$/, ['voice', 'film']],
  [/^web\/player\/src\/invariant\.ts$/, ['invariant']],
  [/^web\/player\/src\/quiz\.ts$/, ['predict', 'review', 'me', 'live']],
  [/^web\/player\/src\/(editor|keyboard)\.ts$/, ['editor', 'invariant', 'phone']],
  [/^web\/player\/src\/(python|sandbox|typescript|ts-record|ts-worker|count-worker)\.ts$/, RUNS_CODE],
  [/^web\/site\/public\/py-worker\.js$/, RUNS_CODE],

  // Pages and what belongs to one of them. Topic pages and the embedded player are in every check.
  [/^web\/site\/src\/pages\/race\//, MEASURED],
  [/^web\/site\/src\/pages\/arena\.json\.ts$/, MEASURED],
  [/^web\/site\/src\/lib\/(arena|complexity|growth-chart|growth|race-presets)\.ts$/, MEASURED],
  [/^web\/site\/src\/components\/Growth\.astro$/, ['growth', 'phone']],
  [/^web\/site\/src\/pages\/map\//, ['map', 'progress', 'phone']],
  [/^web\/site\/src\/lib\/(map|mapview)\.ts$/, ['map', 'phone']],
  [/^web\/site\/src\/pages\/review\//, ['review', 'phone']],
  [/^web\/site\/src\/pages\/me\//, ['me', 'share', 'account', 'challenge', 'phone']],
  // Sharing a badge, from the progress page, and the pages the links lead to.
  [/^web\/site\/src\/components\/Share\.astro$/, ['share', 'me', 'account', 'phone']],
  [/^web\/site\/src\/lib\/card\.ts$/, ['share', 'me']],
  [/^web\/site\/src\/pages\/badge\//, ['share']],
  // Signing in and the leaderboards, and the service they talk to.
  [/^web\/site\/src\/components\/(Account|Boards)\.astro$/, ['account', 'me', 'phone']],
  // On every page, and it changes what is kept.
  [/^web\/site\/src\/(components\/Sync\.astro|lib\/account\.ts)$/, [...KEPT, 'account']],
  [/^web\/scripts\/service\.mjs$/, ['account', 'live']],
  [/^web\/site\/src\/lib\/(progress|score)\.ts$/, [...KEPT, 'account']],
  [/^web\/site\/src\/lib\/(badges|notice)\.ts$/, KEPT],
  [/^web\/site\/src\/components\/(Place|Ticks|Due|Keep)\.astro$/, KEPT],
  [/^web\/site\/src\/pages\/index\.astro$/, ['progress', 'review', 'me', 'today', 'challenge', 'choose', 'phone']],
  // The week's challenge is on the home page and the progress page, and a topic page finishes it.
  [/^web\/site\/src\/(components\/Challenge\.astro|lib\/challenges?\.ts|pages\/challenge\/)/, ['challenge', 'progress', 'review', 'me', 'today', 'phone']],
  // The algorithm of the day is on the home page, which the checks of progress, of reviews and of points open too.
  [/^web\/site\/src\/(components\/Today\.astro|lib\/today\.ts|pages\/today\/)/, ['today', 'progress', 'review', 'me', 'phone']],
  [/^web\/site\/src\/pages\/lecture\//, ['lecture', 'live']],
  [/^web\/site\/src\/lib\/lecture\.ts$/, ['lecture', 'live']],
  [/^web\/site\/src\/lib\/live\.ts$/, ['lecture', 'live', 'account']],
  [/^web\/site\/src\/pages\/join\//, ['live']],
  [/^web\/site\/src\/pages\/compare\//, ['compare']],
  [/^web\/site\/src\/pages\/handout\//, ['handout']],
  // Which one should I use: the page, its search, and the same data for programs.
  [/^web\/site\/src\/(lib\/choose\.ts|pages\/choose(\/|\.json\.ts$))/, ['choose']],
  // Pages no check opens. Their words are looked at by the unit tests.
  [/^web\/site\/src\/pages\/(about\.astro|404\.astro|robots\.txt\.ts|sitemap\.xml\.ts|lab\/|concepts\/|courses\/)/, NONE],
  // What every page wears. It can move things on a page, which the checks of sound and video do not look at.
  [/^web\/site\/src\/(styles|layouts)\//, but('film', 'sound', 'voice')],

  // The catalog: words on a topic page touch the checks that measure pages; the data of one feature, its checks.
  // (The audit depends on the lessons of the topics it looks at: see `fingerprints`.)
  [/^catalog\/[^/]+\/[^/]+\/lesson\.md$/, ['phone', 'handout', 'audit']],
  [/^catalog\/practice\//, ['phone', 'audit']],
  [/^catalog\/concepts\.json$/, ['phone', 'audit']],
  [/^catalog\/keywords\.json$/, NONE],
  [/^catalog\/invariants\.json$/, ['invariant', 'phone', 'audit']],
  [/^catalog\/prerequisites\.json$/, ['map', 'progress', 'phone']],
  [/^catalog\/courses\.json$/, ['lecture', 'live', 'map', 'me', 'share', 'phone']],
  [/^catalog\/lab\.json$/, MEASURED],
  [/^catalog\/choose\.json$/, ['choose']],
  // The catalog for programs and AI agents: the page that says how, and the files it names. The server in mcp/
  // has tests of its own, which no page takes part in.
  [/^web\/site\/src\/(lib\/agents\.ts|pages\/agents\/|pages\/llms\.txt\.ts$)/, ['agents']],
  [/^mcp\//, NONE],
  [/^catalog\/experiments\.json$/, ['editor', 'phone']],
  // Everything else (the rest of the player and the site, the algorithms and their recordings): every group.
];

/** The groups a path counts for. */
export function touches(path) {
  if (!ROOTS.some((root) => path.startsWith(`${root}/`))) return NONE;
  for (const [pattern, groups] of RULES) if (pattern.test(path)) return groups;
  return ALL;
}

const SMOKE = 'web/scripts/smoke.mjs';
const NAMED = /(?:check|wanted)\(\s*[`'"]([a-z]+): /g;

/**
 * The text of smoke.mjs, shared out: for each of its groups, the statements that hold a check of that group,
 * and under `shared` every other statement (what is imported, the helpers, what is set up and taken down).
 * A statement starts at a line that begins in the first column with something other than a closing bracket;
 * a comment above it belongs to it. A check can use nothing of another check, so a group depends on its
 * own statements and on the shared ones.
 */
export function shares(text) {
  const statements = [];
  let comment = false;
  for (const line of text.split('\n')) {
    const starts = line !== '' && !/^[\s})\]]/.test(line);
    if (starts && !comment) statements.push([]);
    if (statements.length === 0) statements.push([]);
    statements.at(-1).push(line);
    if (starts) comment = line.startsWith('//');
  }
  const out = { shared: '' };
  for (const lines of statements) {
    const statement = `${lines.join('\n')}\n`;
    const groups = [...new Set([...statement.matchAll(NAMED)].map((match) => match[1]))];
    if (groups.length === 0) out.shared += statement;
    for (const group of groups) out[group] = (out[group] ?? '') + statement;
  }
  return out;
}

/**
 * A fingerprint for each group, from the files of the commit: lines of `git ls-tree -r`, "mode type hash\tpath".
 * With the text of smoke.mjs, that file is read group by group.
 */
export function fingerprints(tree, smoke = null) {
  const hashes = new Map(GROUPS.map((group) => [group, createHash('sha256').update(`checks ${VERSION}\n`)]));
  const lines = tree.split('\n').filter((line) => line.includes('\t'));
  const path = (line) => line.slice(line.indexOf('\t') + 1);
  const looked = new Set(sampled(lines.flatMap((line) => /^catalog\/([^/]+\/[^/]+)\/topic\.json$/.exec(path(line))?.[1] ?? [])));
  for (const line of lines) {
    const file = path(line);
    if (file === SMOKE && smoke !== null) continue;
    const lesson = /^catalog\/([^/]+\/[^/]+)\/lesson\.md$/.exec(file);
    for (const group of touches(file)) {
      if (group === 'audit' && lesson && !looked.has(lesson[1])) continue;
      hashes.get(group).update(`${line}\n`);
    }
  }
  if (smoke !== null) {
    const { shared, ...own } = shares(smoke);
    for (const group of touches(SMOKE)) hashes.get(group).update(`smoke\n${shared}\n${own[group] ?? ''}`);
    // A group smoke.mjs has and this file does not list is refused by smoke.mjs itself.
  }
  return Object.fromEntries([...hashes].map(([group, hash]) => [group, hash.digest('hex')]));
}

/** The groups whose files are not as they were when the group last passed. */
export function due(now, passed, everything = false) {
  return GROUPS.filter((group) => everything || passed[group] !== now[group]);
}

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');

function read(file) {
  if (!file || !existsSync(file)) return {};
  try {
    const kept = JSON.parse(readFileSync(file, 'utf8'));
    return kept && typeof kept === 'object' && !Array.isArray(kept) ? kept : {};
  } catch {
    return {};
  }
}

function write(file, passed) {
  if (!file) return;
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, `${JSON.stringify(Object.fromEntries(GROUPS.filter((group) => passed[group]).map((group) => [group, passed[group]])), null, 2)}\n`);
}

function say(text) {
  console.log(text);
  if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, `${text}\n`);
}

async function main([command, file]) {
  if (command !== 'plan' && command !== 'run') {
    console.error('usage: node scripts/checks.mjs plan|run [passed.json]');
    return 2;
  }
  const tree = execFileSync('git', ['ls-tree', '-r', 'HEAD', ...ROOTS], { cwd: resolve(web, '..'), encoding: 'utf8', maxBuffer: 1 << 28 });
  const git = (...args) => execFileSync('git', args, { cwd: resolve(web, '..'), encoding: 'utf8', maxBuffer: 1 << 28 });
  const now = fingerprints(tree, git('show', `HEAD:${SMOKE}`));
  const passed = read(file);
  const todo = due(now, passed, process.env.CHECKS === 'all');
  // The live lecture and the accounts are tried only where a copy of their service can run beside the site
  // (see smoke.mjs). Elsewhere they are passed over, and not written down as passed.
  const smoke = todo.filter((group) => group !== 'audit');
  const audit = todo.includes('audit');
  const rest = GROUPS.filter((group) => !todo.includes(group));
  say(todo.length > 0 ? `Browser checks to run: ${todo.join(', ')}.` : 'Browser checks to run: none.');
  if (rest.length > 0) say(`Not run, because nothing they depend on has changed since they passed: ${rest.join(', ')}.`);
  if (command === 'plan') return 0;

  let failed = 0;
  const node = (...args) => spawnSync(process.execPath, args, { cwd: web, stdio: 'inherit' }).status === 0;
  if (smoke.length > 0) {
    // smoke.mjs says which groups had a check that failed. A group that passed is written down even so,
    // and is not run again because another failed. With nothing said (it stopped early), none is.
    const report = resolve(web, '.cache', 'checks', 'smoke.json');
    mkdirSync(dirname(report), { recursive: true });
    rmSync(report, { force: true });
    const fine = node('scripts/smoke.mjs', `--groups=${smoke.join(',')}`, `--report=${report}`);
    const said = read(report);
    const broken = Array.isArray(said.failed) ? [...said.failed, ...(Array.isArray(said.skipped) ? said.skipped : [])] : smoke;
    if (Array.isArray(said.skipped) && said.skipped.length > 0) say(`Passed over, with no service to try them against: ${said.skipped.join(', ')}.`);
    rmSync(report, { force: true });
    for (const group of smoke) if (!broken.includes(group)) passed[group] = now[group];
    write(file, passed);
    if (!fine || (Array.isArray(said.failed) ? said.failed.length > 0 : true)) failed += 1;
  }
  if (audit) {
    if (node('scripts/audit.mjs', '--fresh', `--sample=${SAMPLE}`) && node('scripts/audit-report.mjs', '--check')) {
      passed.audit = now.audit;
      write(file, passed);
    } else failed += 1;
  }
  return failed > 0 ? 1 : 0;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) process.exit(await main(process.argv.slice(2)));
