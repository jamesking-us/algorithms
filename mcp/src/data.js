// What the server knows, it reads from the site: the index of topics, the needs of the "Which one should
// I use?" page, and one file a topic. Nothing is kept here but a copy for a few minutes, so the site can
// change without this being put up again.

const KEEP_MS = 10 * 60 * 1000;

export function catalog(site, fetcher = fetch) {
  const held = new Map();

  async function read(path) {
    const address = `${site}${path}`;
    const answer = await fetcher(address, { headers: { Accept: 'application/json' }, cf: { cacheTtl: 600, cacheEverything: true } });
    if (!answer.ok) throw new Error(`${address} answered ${answer.status}`);
    return answer.json();
  }

  /** A file of the site, read at most once in a while. A failed read is not remembered. */
  function get(path) {
    const now = Date.now();
    const kept = held.get(path);
    if (kept && now - kept.at < KEEP_MS) return kept.value;
    const value = read(path);
    held.set(path, { at: now, value });
    value.catch(() => held.get(path)?.value === value && held.delete(path));
    // Topics are many: keep the two files everyone needs, and only the latest of the rest.
    if (held.size > 60) for (const key of held.keys()) if (key.startsWith('/agents/topics/') && held.size > 40) held.delete(key);
    return value;
  }

  return {
    site,
    /** Every topic: { id, title, module, moduleName, summary, complexity, also, languages, url, data }. */
    topics: async () => (await get('/agents/topics.json')).topics,
    /** The needs, flat, each knowing its group. None if the site has no such file yet. */
    needs: async () => {
      const file = await get('/choose.json').catch(() => null);
      if (!file) return [];
      // The same list each time, for as long as the file is held: what is worked out for a search is kept with it.
      file.flat ??= (file.groups ?? []).flatMap((group) => group.needs.map((need) => ({ ...need, also: need.also ?? [], group: group.title })));
      return file.flat;
    },
    /** One topic with its lesson and code, or null if there is none by that id. */
    topic: async (id) => (/^[a-z0-9-]{1,40}\/[a-z0-9-]{1,80}$/.test(id) ? get(`/agents/topics/${id}.json`).catch(() => null) : null),
  };
}
