// The worker that runs a reader's TypeScript off the main thread. The page sends
// { topic, data, source } and gets { ready } and then the recording back. If the code never
// finishes, the page simply terminates this worker.

import { byModule, recordTypeScript } from './ts-record';

self.onmessage = async (event: MessageEvent<{ topic: string; data: unknown; source: string }>) => {
  const { topic, data, source } = event.data;
  self.postMessage({ ready: true });
  self.postMessage(await recordTypeScript(topic, data, source, byModule));
};
