// The worker that runs a reader's TypeScript off the main thread. The page sends
// { topic, data, source } and gets the recording back. If the code never finishes, the page
// simply terminates this worker.

import { recordTypeScript } from './ts-record';

self.onmessage = (event: MessageEvent<{ topic: string; data: unknown; source: string }>) => {
  const { topic, data, source } = event.data;
  self.postMessage(recordTypeScript(topic, data, source));
};
