// Visual Algorithms for AI agents: a Model Context Protocol server over the site's catalog.
//
// It has four tools and all of them only read: recommend (which algorithm or structure for a problem),
// search_topics, get_topic (lesson, costs, tested code) and compare_topics. What they say comes from files
// the site publishes for programs (/agents/topics.json, /agents/topics/<id>.json, /choose.json), so this
// holds no data of its own and asks nobody to sign in.
//
// The protocol is the SDK's business. `createMcpHandler` serves the 2026-07-28 revision, which has no
// handshake and no sessions, and answers clients of the 2025 revisions too, each request on its own.

import { McpServer, createMcpHandler } from '@modelcontextprotocol/server';
import { catalog } from './data.js';
import { INSTRUCTIONS, register } from './tools.js';

const VERSION = '1.0.0';
const SITE = 'https://visualalgorithms.org';

// Any page and any program may call: there is nothing here that is not on the site for all to read.
const OPEN = {
  'Access-Control-Allow-Origin': '*',
  'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
  'Access-Control-Allow-Headers': '*',
  'Access-Control-Expose-Headers': '*',
  'Access-Control-Max-Age': '86400',
};

/** One handler for each site it is asked to read: one, outside of tests. */
const handlers = new Map();
function handlerFor(site) {
  if (!handlers.has(site)) {
    const data = catalog(site);
    handlers.set(site, createMcpHandler(() => {
      const server = new McpServer(
        { name: 'visual-algorithms', title: 'Visual Algorithms', version: VERSION, websiteUrl: SITE },
        { instructions: INSTRUCTIONS },
      );
      register(server, data);
      return server;
    }));
  }
  return handlers.get(site);
}

const ABOUT = (at) => `Visual Algorithms for AI agents

This is a Model Context Protocol (MCP) server. Point an MCP client at:

  ${at}/mcp

Tools: recommend, search_topics, get_topic, compare_topics. All of them only read, and no sign-in is needed.
The site for people: ${SITE}
`;

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === 'OPTIONS') return new Response(null, { status: 204, headers: OPEN });
    if (url.pathname === '/health') return new Response('ok', { headers: { ...OPEN, 'Cache-Control': 'no-store' } });
    if (url.pathname === '/' && request.method === 'GET') {
      return new Response(ABOUT(url.origin), { headers: { ...OPEN, 'Content-Type': 'text/plain; charset=utf-8' } });
    }
    if (url.pathname !== '/mcp' && url.pathname !== '/') return new Response('Not found', { status: 404, headers: OPEN });

    // No more than so many calls a minute from one address, where the account has the means to count them.
    if (env.CALLS && request.method === 'POST') {
      const { success } = await env.CALLS.limit({ key: request.headers.get('CF-Connecting-IP') ?? 'unknown' });
      if (!success) {
        return new Response(JSON.stringify({ jsonrpc: '2.0', id: null, error: { code: -32000, message: 'Too many calls from this address. Wait a minute.' } }), {
          status: 429, headers: { ...OPEN, 'Content-Type': 'application/json', 'Retry-After': '60' },
        });
      }
    }

    const answer = await handlerFor((env.SITE || SITE).replace(/\/$/, '')).fetch(request);
    const headers = new Headers(answer.headers);
    for (const [name, value] of Object.entries(OPEN)) headers.set(name, value);
    return new Response(answer.body, { status: answer.status, statusText: answer.statusText, headers });
  },
};
