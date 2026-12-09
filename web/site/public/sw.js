// Service worker: keeps what has been visited so the site works without a network, and can save the
// whole site on request. Pages come from the network when there is one, so they are never stale
// while online; everything else is answered from the cache at once and refreshed in the background.

const CACHE = 'algoviz-1';
const scope = self.registration.scope;

self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys()
      .then((names) => Promise.all(names.filter((name) => name !== CACHE && name.startsWith('algoviz-')).map((name) => caches.delete(name))))
      .then(() => self.clients.claim()),
  );
});

async function fromNetwork(request, cache) {
  const response = await fetch(request);
  if (response.ok && response.type === 'basic') await cache.put(request, response.clone());
  return response;
}

async function page(request) {
  const cache = await caches.open(CACHE);
  try {
    return await fromNetwork(request, cache);
  } catch (error) {
    const kept = await cache.match(request, { ignoreSearch: true });
    if (kept) return kept;
    return new Response(
      '<!doctype html><meta charset="utf-8"><title>Offline</title><body style="font: 16px system-ui; padding: 2rem">' +
        '<h1>Not saved for offline use</h1><p>This page has not been opened on this device before, and there is no network now.</p>' +
        `<p><a href="${scope}">Back to the catalog</a></p>`,
      { status: 503, headers: { 'Content-Type': 'text/html; charset=utf-8' } },
    );
  }
}

async function asset(request) {
  const cache = await caches.open(CACHE);
  const kept = await cache.match(request);
  if (kept) {
    // Answer at once; fetch a fresh copy for next time.
    fromNetwork(request, cache).catch(() => {});
    return kept;
  }
  return fromNetwork(request, cache);
}

self.addEventListener('fetch', (event) => {
  const request = event.request;
  if (request.method !== 'GET' || !request.url.startsWith(scope)) return;
  event.respondWith(request.mode === 'navigate' ? page(request) : asset(request));
});

/** Save every file listed in offline.json, a few at a time, reporting progress to the page that asked. */
async function saveAll(client) {
  const tell = (message) => client.postMessage({ offline: message });
  try {
    const list = await (await fetch(`${scope}offline.json`, { cache: 'no-store' })).json();
    const cache = await caches.open(CACHE);
    let done = 0;
    let failed = 0;
    const queue = [...list.files];
    const worker = async () => {
      for (let name = queue.shift(); name !== undefined; name = queue.shift()) {
        try {
          const response = await fetch(scope + name, { cache: 'no-cache' });
          if (!response.ok) throw new Error(String(response.status));
          await cache.put(scope + name, response);
        } catch (error) {
          failed++;
        }
        done++;
        if (done % 10 === 0 || done === list.files.length) tell({ done, total: list.files.length });
      }
    };
    await Promise.all(Array.from({ length: 6 }, worker));
    tell({ done, total: list.files.length, failed, finished: true, version: list.version });
  } catch (error) {
    tell({ error: String(error) });
  }
}

self.addEventListener('message', (event) => {
  if (event.data === 'save-all' && event.source) event.waitUntil(saveAll(event.source));
});
