// The server as its clients see it: the SDK's current client speaking the 2026-07-28 revision of the
// protocol (no handshake, no session), the same client speaking the 2025 revision, the earlier SDK most
// agents still carry, and plain requests for what none of them lets through.

import assert from 'node:assert/strict';
import { Client, StreamableHTTPClientTransport } from '@modelcontextprotocol/client';
import { Client as OldClient } from '@modelcontextprotocol/sdk/client/index.js';
import { StreamableHTTPClientTransport as OldTransport } from '@modelcontextprotocol/sdk/client/streamableHttp.js';
import { HTTP } from './server.mjs';

const AT = new URL(`${HTTP}/mcp`);
const tests = [];
const test = (name, body) => tests.push({ name, body });

const KINDS = {
  'a client of the 2026 revision': () => [new Client({ name: 'test', version: '1.0.0' }, { versionNegotiation: { mode: { pin: '2026-07-28' } } }), new StreamableHTTPClientTransport(AT)],
  'a client of the 2025 revision': () => [new Client({ name: 'test', version: '1.0.0' }, { versionNegotiation: { mode: 'legacy' } }), new StreamableHTTPClientTransport(AT)],
  'a client built on the earlier SDK': () => [new OldClient({ name: 'test', version: '1.0.0' }), new OldTransport(AT)],
};

async function connect(kind = 'a client of the 2026 revision') {
  const [client, transport] = KINDS[kind]();
  await client.connect(transport);
  return client;
}
const said = (result) => result.content.map((part) => part.text).join('\n');
const call = async (client, name, args) => client.callTool({ name, arguments: args });

for (const kind of Object.keys(KINDS)) {
  test(`${kind} connects, and is told what the server is and what it has`, async () => {
    const client = await connect(kind);
    const about = client.getServerVersion();
    assert.equal(about.name, 'visual-algorithms');
    if (kind.includes('2026')) assert.equal(client.getProtocolEra(), 'modern');
    if (kind.includes('2025')) assert.equal(client.getProtocolEra(), 'legacy');
    assert.match(client.getInstructions() ?? '', /recommend/);
    const { tools } = await client.listTools();
    assert.deepEqual(tools.map((tool) => tool.name).sort(), ['compare_topics', 'get_topic', 'recommend', 'search_topics']);
    for (const tool of tools) {
      assert.equal(tool.annotations?.readOnlyHint, true, `${tool.name} does not say that it only reads`);
      assert.ok(tool.description.length > 60, `${tool.name} is hardly described`);
      assert.equal(tool.inputSchema.type, 'object');
    }
    await client.close();
  });

  test(`${kind} searches, reads a topic with its code, compares and asks what to use`, async () => {
    const client = await connect(kind);
    const found = said(await call(client, 'search_topics', { query: 'dijkstra' }));
    assert.match(found, /graphs\/dijkstra/);
    assert.match(found, /\/topics\/graphs\/dijkstra\//);

    const topic = said(await call(client, 'get_topic', { id: 'sorting/quicksort', language: 'rust' }));
    assert.match(topic, /^# Quicksort/);
    assert.match(topic, /```rust\n[\s\S]*fn /);
    assert.match(topic, /Code is available in: python, cpp, csharp, java, typescript, go, rust, c\./);

    const compared = said(await call(client, 'compare_topics', { ids: ['sorting/quicksort', 'sorting/merge-sort'] }));
    assert.match(compared, /\| Quicksort \|/);
    assert.match(compared, /\| Merge sort \|/i);

    const advice = said(await call(client, 'recommend', { problem: 'I need the ten largest values from a stream of numbers' }));
    assert.match(advice, /trees\/binary-heap|trees\/priority-queue/);
    assert.match(advice, /What decides:/);
    await client.close();
  });
}

test('a topic can be read without its lesson and without code', async () => {
  const client = await connect();
  const whole = said(await call(client, 'get_topic', { id: 'searching/binary-search' }));
  const bare = said(await call(client, 'get_topic', { id: 'searching/binary-search', language: 'none', lesson: false }));
  assert.match(whole, /```python/);
  assert.doesNotMatch(bare, /```/);
  assert.ok(bare.length < whole.length / 2, 'leaving out the lesson and the code hardly shortened it');
  await client.close();
});

test('mistakes are answered in words the agent can act on', async () => {
  const client = await connect();
  const none = await call(client, 'get_topic', { id: 'sorting/quick-sort' });
  assert.equal(none.isError, true);
  assert.match(said(none), /Did you mean: .*sorting\/quicksort/);

  const module = await call(client, 'search_topics', { query: 'x', module: 'nowhere' });
  assert.equal(module.isError, true);
  assert.match(said(module), /The modules are: .*graphs/);

  const pair = await call(client, 'compare_topics', { ids: ['sorting/quicksort', 'sorting/no-such'] });
  assert.equal(pair.isError, true);
  assert.match(said(pair), /"sorting\/no-such"/);

  const same = await call(client, 'compare_topics', { ids: ['sorting/quicksort', 'Sorting/Quicksort'] });
  assert.equal(same.isError, true);

  assert.match(said(await call(client, 'search_topics', { query: 'zzqx' })), /No topic matches/);
  assert.match(said(await call(client, 'recommend', { problem: 'zzqx wvvk' })), /Nothing in the catalog matches/);
  assert.match(said(await call(client, 'recommend', { problem: 'how should I do it' })), /does not say what the problem is/);

  // An id that is no id at all is not looked for on the site.
  const odd = await call(client, 'get_topic', { id: '../../etc/passwd' });
  assert.equal(odd.isError, true);

  const long = await call(client, 'recommend', { problem: 'x'.repeat(700) });
  assert.equal(long.isError, true);
  await client.close();
});

test('a module is listed, and the catalog says what modules it has', async () => {
  const client = await connect();
  const listed = said(await call(client, 'search_topics', { module: 'sorting' }));
  assert.match(listed, /topics in Sorting/);
  assert.match(listed, /sorting\/quicksort/);
  assert.match(said(await call(client, 'search_topics', {})), /The catalog has \d{3} topics in these modules/);
  await client.close();
});

test('plain requests: the page that says what this is, and what is not allowed', async () => {
  const about = await fetch(`${HTTP}/`);
  assert.equal(about.status, 200);
  assert.match(await about.text(), /Model Context Protocol[\s\S]*\/mcp/);
  assert.equal((await fetch(`${HTTP}/health`)).status, 200);
  assert.equal((await fetch(`${HTTP}/elsewhere`)).status, 404);
  assert.equal((await fetch(AT)).status, 405);
  assert.equal((await fetch(AT, { method: 'DELETE' })).status, 405);

  // A page in a browser may ask first whether it may call.
  const asked = await fetch(AT, { method: 'OPTIONS', headers: { Origin: 'https://example.com', 'Access-Control-Request-Method': 'POST' } });
  assert.equal(asked.status, 204);
  assert.equal(asked.headers.get('access-control-allow-origin'), '*');

  const garbled = await fetch(AT, { method: 'POST', headers: { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream' }, body: '{not json' });
  assert.equal(garbled.status, 400);
  assert.equal(garbled.headers.get('access-control-allow-origin'), '*');

  const unknown = await fetch(AT, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream', 'MCP-Protocol-Version': '2025-06-18' },
    body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'tools/call', params: { name: 'delete_everything', arguments: {} } }),
  });
  assert.match(await unknown.text(), /-32602|not found|Unknown tool/i);
});

let failed = 0;
for (const { name, body } of tests) {
  try {
    await Promise.race([body(), new Promise((_, no) => setTimeout(() => no(new Error('no answer in 30 seconds')), 30000))]);
    console.log(`ok    ${name}`);
  } catch (error) {
    failed += 1;
    console.log(`FAIL  ${name}\n      ${String(error.stack ?? error.message).split('\n').slice(0, 8).join('\n      ')}`);
  }
}
console.log(failed ? `${failed} failed` : `all ${tests.length} passed`);
process.exit(failed ? 1 : 0);
