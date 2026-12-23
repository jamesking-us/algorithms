// Python in the browser: runs a topic's Python, whether on an input of the reader's own or from
// source the reader has edited. Without a `source` the site's own is run.

import { Sandbox, type CodeResult, type CodeRun } from './sandbox';

const sandbox = new Sandbox('Python', (base) => new Worker(`${base}py-worker.js`, { type: 'module' }));

/** Whether Python is loaded already: the first run takes a few seconds longer than the rest. */
export function pythonLoaded(): boolean {
  return sandbox.loaded;
}

export function runPython(base: string, run: CodeRun): Promise<CodeResult> {
  return sandbox.run(base, run);
}
