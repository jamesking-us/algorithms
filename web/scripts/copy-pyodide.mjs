// Copies the Python runtime (Pyodide) into the site, so that "Try your own input" can run the Python
// implementation of a topic in the reader's browser without any server or third-party host.
import { cpSync, existsSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const web = join(dirname(fileURLToPath(import.meta.url)), '..');
const from = join(web, 'node_modules', 'pyodide');
const to = join(web, 'site', 'public', 'pyodide');

if (!existsSync(from)) {
  console.warn('pyodide is not installed; "Try your own input" will be unavailable in this build');
  process.exit(0);
}
mkdirSync(to, { recursive: true });
for (const file of ['pyodide.mjs', 'pyodide.asm.mjs', 'pyodide.asm.wasm', 'python_stdlib.zip', 'pyodide-lock.json']) {
  cpSync(join(from, file), join(to, file));
}
console.log(`copied the Python runtime to ${to}`);
