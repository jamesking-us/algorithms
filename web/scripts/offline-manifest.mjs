// After the build: list every file of the site, so the service worker can save the whole of it for
// offline use. The Python runtime is left out: it is large, and it is kept the first time it is used.

import { createHash } from 'node:crypto';
import { readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';

const dist = join(dirname(fileURLToPath(import.meta.url)), '..', 'dist');
// The cards are for other sites to show, not for reading offline.
// The last three are for programs (see lib/agents.ts): no page a person opens reads them.
const SKIPPED = ['pyodide/', 'offline.json', 'sw.js', 'og/', 'agents/topics', 'llms.txt', 'choose.json'];

function walk(dir) {
  return readdirSync(dir).sort().flatMap((name) => {
    const path = join(dir, name);
    return statSync(path).isDirectory() ? walk(path) : [path];
  });
}

const hash = createHash('sha256');
let bytes = 0;
const files = [];
for (const path of walk(dist)) {
  const name = relative(dist, path).split('\\').join('/');
  if (SKIPPED.some((skipped) => name === skipped || name.startsWith(skipped))) continue;
  const content = readFileSync(path);
  hash.update(name).update(content);
  bytes += content.length;
  // A page is fetched by its folder address, as the browser asks for it.
  files.push(name === 'index.html' ? '' : name.endsWith('/index.html') ? name.slice(0, -'index.html'.length) : name);
}

writeFileSync(join(dist, 'offline.json'), JSON.stringify({ version: hash.digest('hex').slice(0, 16), bytes, files }));
console.log(`offline.json: ${files.length} files, ${(bytes / 1e6).toFixed(1)} MB`);
