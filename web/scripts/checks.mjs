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
// A file no rule names counts for every group, so a new file is never overlooked.
//
//   node scripts/checks.mjs plan [passed.json]     say what would run, and why
//   node scripts/checks.mjs run [passed.json]      run it, and write down what passed
//   CHECKS=all node scripts/checks.mjs run ...     run everything all the same

import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { appendFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

/** The groups of scripts/smoke.mjs, and `audit` for the look at a sample of the animations. */
export const GROUPS = [
  'editor', 'lecture', 'compare', 'race', 'growth', 'phone', 'predict', 'handout', 'invariant',
  'sound', 'voice', 'film', 'progress', 'map', 'review', 'live', 'audit',
];

/** Raise this to have every group run once more, whatever has been written down. */
const VERSION = 1;

const ALL = GROUPS;
const NONE = [];
const but = (...left) => GROUPS.filter((group) => !left.includes(group));
/** The checks that run code a reader wrote, or count the work of a run, in the browser. */
const RUNS_CODE = ['editor', 'invariant', 'phone', 'race', 'growth'];
/** The pages that show what a reader has watched and answered. */
const KEPT = ['map', 'progress', 'review', 'phone'];
const MEASURED = ['race', 'growth', 'phone'];

/**
 * The first rule that matches a path decides. Only the folders in ROOTS are looked at: a change anywhere
 * else (the README, the roadmap, the live service) touches no check.
 */
export const ROOTS = ['web', 'catalog', 'impl', 'spec', 'tools'];
export const RULES = [
  // Tests that run without a browser, and scripts that draw no page.
  [/^web\/(site|player)\/test\//, NONE],
  [/^web\/scripts\/(cards|offline-manifest)\.mjs$/, NONE],
  [/^web\/scripts\/audit-report\.mjs$/, ['audit']],
  // The checks themselves. The audit serves the built site to both, and has no part in what smoke.mjs tries.
  [/^web\/scripts\/smoke\.mjs$/, but('audit')],
  [/^web\/scripts\/copy-pyodide\.mjs$/, RUNS_CODE],

  // The player: a part with one job touches the checks of that job, the rest touches everything.
  [/^web\/player\/src\/(film\.ts|gifenc\.d\.ts)$/, ['film']],
  [/^web\/player\/src\/sound\.ts$/, ['sound', 'film']],
  [/^web\/player\/src\/speech\.ts$/, ['voice', 'film']],
  [/^web\/player\/src\/invariant\.ts$/, ['invariant']],
  [/^web\/player\/src\/quiz\.ts$/, ['predict', 'review', 'live']],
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
  [/^web\/site\/src\/lib\/progress\.ts$/, KEPT],
  [/^web\/site\/src\/components\/(Place|Ticks|Due)\.astro$/, KEPT],
  [/^web\/site\/src\/pages\/index\.astro$/, ['progress', 'review', 'phone']],
  [/^web\/site\/src\/pages\/lecture\//, ['lecture', 'live']],
  [/^web\/site\/src\/lib\/(lecture|live)\.ts$/, ['lecture', 'live']],
  [/^web\/site\/src\/pages\/join\//, ['live']],
  [/^web\/site\/src\/pages\/compare\//, ['compare']],
  [/^web\/site\/src\/pages\/handout\//, ['handout']],
  // Pages no check opens. Their words are looked at by the unit tests.
  [/^web\/site\/src\/pages\/(about\.astro|404\.astro|robots\.txt\.ts|sitemap\.xml\.ts|lab\/|concepts\/|courses\/)/, NONE],
  // What every page wears. It can move things on a page, which the checks of sound and video do not look at.
  [/^web\/site\/src\/(styles|layouts)\//, but('film', 'sound', 'voice')],

  // The catalog: words on a topic page touch the checks that measure pages; the data of one feature, its checks.
  [/^catalog\/[^/]+\/[^/]+\/lesson\.md$/, ['phone', 'handout', 'audit']],
  [/^catalog\/practice\//, ['phone', 'audit']],
  [/^catalog\/concepts\.json$/, ['phone', 'audit']],
  [/^catalog\/keywords\.json$/, NONE],
  [/^catalog\/invariants\.json$/, ['invariant', 'phone', 'audit']],
  [/^catalog\/prerequisites\.json$/, ['map', 'progress', 'phone']],
  [/^catalog\/courses\.json$/, ['lecture', 'live', 'map', 'phone']],
  [/^catalog\/lab\.json$/, MEASURED],
  [/^catalog\/experiments\.json$/, ['editor', 'phone']],
  // Everything else (the rest of the player and the site, the algorithms and their recordings): every group.
];

/** The groups a path counts for. */
export function touches(path) {
  if (!ROOTS.some((root) => path.startsWith(`${root}/`))) return NONE;
  for (const [pattern, groups] of RULES) if (pattern.test(path)) return groups;
  return ALL;
}

/** A fingerprint for each group, from the files of the commit: lines of `git ls-tree -r`, "mode type hash\tpath". */
export function fingerprints(tree) {
  const hashes = new Map(GROUPS.map((group) => [group, createHash('sha256').update(`checks ${VERSION}\n`)]));
  for (const line of tree.split('\n')) {
    const tab = line.indexOf('\t');
    if (tab < 0) continue;
    const path = line.slice(tab + 1);
    for (const group of touches(path)) hashes.get(group).update(`${line}\n`);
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

function main([command, file]) {
  if (command !== 'plan' && command !== 'run') {
    console.error('usage: node scripts/checks.mjs plan|run [passed.json]');
    return 2;
  }
  const tree = execFileSync('git', ['ls-tree', '-r', 'HEAD', ...ROOTS], { cwd: resolve(web, '..'), encoding: 'utf8', maxBuffer: 1 << 28 });
  const now = fingerprints(tree);
  const passed = read(file);
  const todo = due(now, passed, process.env.CHECKS === 'all');
  const smoke = todo.filter((group) => group !== 'audit');
  const audit = todo.includes('audit');
  const rest = GROUPS.filter((group) => !todo.includes(group));
  say(todo.length > 0 ? `Browser checks to run: ${todo.join(', ')}.` : 'Browser checks to run: none.');
  if (rest.length > 0) say(`Not run, because nothing they depend on has changed since they passed: ${rest.join(', ')}.`);
  if (command === 'plan') return 0;

  let failed = 0;
  const node = (...args) => spawnSync(process.execPath, args, { cwd: web, stdio: 'inherit' }).status === 0;
  if (smoke.length > 0) {
    if (node('scripts/smoke.mjs', `--groups=${smoke.join(',')}`)) {
      for (const group of smoke) passed[group] = now[group];
      write(file, passed);
    } else failed += 1;
  }
  if (audit) {
    if (node('scripts/audit.mjs', '--fresh', '--sample=25') && node('scripts/audit-report.mjs', '--check')) {
      passed.audit = now.audit;
      write(file, passed);
    } else failed += 1;
  }
  return failed > 0 ? 1 : 0;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) process.exit(main(process.argv.slice(2)));
