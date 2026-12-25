// Writes live/src/topics.json, the topics that earn points: every one with an entry in the catalog.
//
//   node live/scripts/topics.mjs      from anywhere, after a topic is added or removed

import { globSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const ROOT = join(import.meta.dirname, '..', '..');
const ids = globSync('catalog/*/*/topic.json', { cwd: ROOT }).map((path) => JSON.parse(readFileSync(join(ROOT, path), 'utf-8')).id);
writeFileSync(join(ROOT, 'live/src/topics.json'), `${JSON.stringify(ids.sort(), null, 1)}\n`);
console.log(`${ids.length} topics`);
