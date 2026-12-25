// The worker that counts what a topic's TypeScript does, off the main thread. The page sends
// { inputs, source } and gets the counts back. If a run never finishes, or the reader has seen
// enough, the page simply terminates this worker.

import { byModule, countTypeScript } from './ts-record';

self.onmessage = async (event: MessageEvent<{ inputs: unknown[]; source: string }>) => {
  self.postMessage(await countTypeScript(event.data.inputs, event.data.source, byModule));
};
