// Turns the measurements of scripts/audit.mjs into findings: what is wrong with which picture, on
// which screen, worst first. Prints a summary, and writes .cache/audit/findings.json and a page of
// pictures, .cache/audit/report.html, to look through.
//
//   node scripts/audit-report.mjs            the summary and the 40 worst
//   node scripts/audit-report.mjs --check    exit with an error if a picture has a finding that must not ship

import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const web = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const out = join(web, '.cache', 'audit');

/** What each finding weighs when pictures are ranked. Those marked `must` fail --check. */
export const KINDS = {
  error: { weight: 10, must: true, says: 'an error in the console' },
  unopened: { weight: 10, must: true, says: 'the page could not be opened' },
  empty: { weight: 8, must: true, says: 'nothing on the stage in the middle of the run' },
  offstage: { weight: 5, says: 'the drawing runs off the edge of the stage' },
  clipped: { weight: 4, says: 'labels cut off at the edge of the stage' },
  gone: { weight: 3, says: 'labels wholly outside the stage' },
  overlap: { weight: 3, says: 'labels on top of one another' },
  tiny: { weight: 3, says: 'text too small to read' },
  cut: { weight: 2, says: 'text cut short' },
  sparse: { weight: 2, says: 'the drawing fills little of the stage' },
  legend: { weight: 2, says: 'the key covers labels or much of the stage' },
  caption: { weight: 1, says: 'a caption of many lines' },
  wide: { weight: 4, must: true, says: 'the page is wider than the screen' },
};

/** The findings of one topic on one screen: [kind, how bad from 0 to 1, a few words]. */
export function findings(row) {
  const found = [];
  const add = (kind, degree, note) => found.push({ kind, degree: Math.max(0.1, Math.min(1, degree)), note });
  if (row.failed) {
    add('unopened', 1, row.errors[0] ?? '');
    return found;
  }
  if (row.errors.length > 0) add('error', 1, row.errors[0]);
  const running = row.samples.filter((sample) => sample.step > 0);
  const worst = (measure) => running.reduce((most, sample) => Math.max(most, measure(sample)), 0);
  const where = (measure) => running.reduce((best, sample) => (measure(sample) > measure(best) ? sample : best), running[0]);
  if (running.length === 0) return found;

  // A run may fairly end with nothing left (everything freed, everything popped); it may not be empty on the way.
  if (running.some((sample) => sample.step < row.length && sample.ink < 0.002 && sample.labels === 0 && !sample.waiting)) add('empty', 1, '');
  const edge = worst((s) => Math.max(s.edge.left, s.edge.right, s.edge.top, s.edge.bottom));
  if (edge > 0.04) add('offstage', edge * 3, `${Math.round(edge * 100)}% of an edge`);
  const clipped = worst((s) => s.clippedCount);
  if (clipped > 0) add('clipped', clipped / 4, where((s) => s.clippedCount).clipped.slice(0, 3).join(' | '));
  const gone = worst((s) => s.gone);
  if (gone > 0) add('gone', gone / 4, `${gone} labels`);
  const overlap = worst((s) => s.overlapCount);
  if (overlap > 0) add('overlap', overlap / 6, where((s) => s.overlapCount).overlaps.slice(0, 2).map((pair) => `${pair[0]} / ${pair[1]}`).join(' | '));
  // A phone's stage is small whatever is drawn; there only text below the least size counts.
  const least = row.screen === 'phone' ? 7.5 : 9.5;
  const share = worst((s) => (s.labels > 0 && s.fontMin !== null && s.fontMin < least ? s.small / s.labels : 0));
  if (share > 0.25) add('tiny', share, `${Math.round(share * 100)}% of labels under ${least}px`);
  const cut = worst((s) => s.cutCount);
  if (cut > 0) add('cut', cut / 6, where((s) => s.cutCount).cut.slice(0, 3).join(' | '));
  // How much of the stage the drawing reaches across, at its fullest.
  const reach = worst((s) => (s.all ? Math.max((s.all.right - s.all.left) / s.stage.width, (s.all.bottom - s.all.top) / s.stage.height) : 0));
  const area = worst((s) => (s.all ? ((s.all.right - s.all.left) * (s.all.bottom - s.all.top)) / (s.stage.width * s.stage.height) : 0));
  if (reach < 0.55 || area < 0.18) add('sparse', 1 - area * 3, `reaches ${Math.round(reach * 100)}% across, ${Math.round(area * 100)}% of the area`);
  const under = worst((s) => s.underLegend);
  const tall = worst((s) => s.legendHeight / s.stage.height);
  if (under > 0 || tall > 0.22) add('legend', Math.max(under / 4, tall * 2), under > 0 ? `${under} labels under the key` : `the key is ${Math.round(tall * 100)}% of the stage's height`);
  const lines = worst((s) => s.captionLines);
  if (lines > (row.screen === 'phone' ? 5 : 3)) add('caption', lines / 8, `${lines} lines`);
  const wide = worst((s) => s.pageOverflow);
  if (wide > 2) add('wide', wide / 100, `${Math.round(wide)}px too wide`);
  return found;
}

export function score(found) {
  return found.reduce((sum, finding) => sum + KINDS[finding.kind].weight * (0.5 + finding.degree / 2), 0);
}

if (import.meta.url === `file://${process.argv[1]}`) {
  const path = join(out, 'measures.jsonl');
  if (!existsSync(path)) {
    console.error('audit-report: run scripts/audit.mjs first');
    process.exit(1);
  }
  // A picture measured again has a later line: the last one counts.
  const latest = new Map();
  for (const line of readFileSync(path, 'utf-8').split('\n')) {
    if (!line.trim()) continue;
    const row = JSON.parse(line);
    latest.set(`${row.topic} ${row.screen}`, row);
  }
  const rows = [...latest.values()];
  const judged = rows.map((row) => ({ topic: row.topic, screen: row.screen, found: findings(row) })).map((row) => ({ ...row, score: score(row.found) }));

  const screens = [...new Set(judged.map((row) => row.screen))];
  console.log(`${new Set(judged.map((row) => row.topic)).size} topics, ${judged.length} pictures\n`);
  console.log(`${'finding'.padEnd(10)} ${screens.map((screen) => screen.padStart(8)).join('')}   topics`);
  for (const kind of Object.keys(KINDS)) {
    const counts = screens.map((screen) => judged.filter((row) => row.screen === screen && row.found.some((f) => f.kind === kind)).length);
    const topics = new Set(judged.filter((row) => row.found.some((f) => f.kind === kind)).map((row) => row.topic)).size;
    console.log(`${kind.padEnd(10)} ${counts.map((count) => String(count).padStart(8)).join('')}   ${String(topics).padStart(6)}   ${KINDS[kind].says}`);
  }

  // A topic's score is that of its worst screen plus a part of the others.
  const byTopic = new Map();
  for (const row of judged) byTopic.set(row.topic, [...(byTopic.get(row.topic) ?? []), row]);
  const ranked = [...byTopic.entries()]
    .map(([topic, list]) => {
      const scores = list.map((row) => row.score).sort((a, b) => b - a);
      return { topic, score: scores[0] + scores.slice(1).reduce((sum, value) => sum + value, 0) / 3, list };
    })
    .sort((a, b) => b.score - a.score);
  writeFileSync(join(out, 'findings.json'), JSON.stringify(ranked, null, 1));

  const clean = ranked.filter((entry) => entry.score === 0).length;
  console.log(`\n${clean} topics have no finding on any screen. The worst:`);
  for (const entry of ranked.slice(0, 40)) {
    const words = entry.list.flatMap((row) => row.found.map((f) => `${row.screen}:${f.kind}`)).join(' ');
    console.log(`${entry.score.toFixed(1).padStart(6)}  ${entry.topic.padEnd(52)} ${words}`);
  }

  const cell = (row) => `<td><img loading="lazy" src="shots/${row.screen}/${row.topic}.jpg"><div>${row.found.map((f) => `<b>${f.kind}</b> ${f.note.replace(/</g, '&lt;')}`).join('<br>') || 'no finding'}</div></td>`;
  writeFileSync(join(out, 'report.html'), `<!doctype html><meta charset="utf-8"><title>Audit</title><style>
    body { font: 13px system-ui; background: #111; color: #ddd; } table { border-collapse: collapse; } td { vertical-align: top; padding: 6px; border-bottom: 1px solid #333; }
    img { display: block; max-width: 420px; max-height: 260px; } b { color: #f0b040; } h2 { font-size: 15px; margin: 0; }
  </style><table>${ranked.filter((entry) => entry.score > 0).map((entry) => `<tr><td><h2>${entry.topic}</h2>${entry.score.toFixed(1)}</td>${entry.list.map(cell).join('')}</tr>`).join('\n')}</table>`);

  if (process.argv.includes('--check')) {
    const bad = judged.filter((row) => row.found.some((f) => KINDS[f.kind].must));
    for (const row of bad) console.error(`audit: ${row.topic} on a ${row.screen}: ${row.found.filter((f) => KINDS[f.kind].must).map((f) => `${KINDS[f.kind].says} (${f.note})`).join('; ')}`);
    if (bad.length > 0) process.exit(1);
  }
}
