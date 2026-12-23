// TypeScript in the browser: runs a topic's TypeScript from source the reader has edited.

import { Sandbox, type CodeResult, type CodeRun } from './sandbox';

const sandbox = new Sandbox('TypeScript', () => new Worker(new URL('./ts-worker.ts', import.meta.url), { type: 'module' }));

export function runTypeScript(base: string, run: CodeRun & { source: string }): Promise<CodeResult> {
  return sandbox.run(base, run);
}
