// Live lectures: a room passes the step on a lecturer's screen to the phones of the class, and
// counts the class's answers when the lecturer's player asks what happens next.
//
// A room is a Durable Object named by a six-letter code. The lecturer's page opens it with a secret
// it made up; everyone else joins with the code alone. Nothing is asked of anyone: no names, no
// accounts. A room keeps one thing in storage, a hash of the lecturer's secret; the step on screen
// and the votes live with the connections, and go when they do.
//
// Messages are JSON text. From the lecturer:
//   {t:'state', topic, input, step, lang}   what is on screen
//   {t:'poll', step, choices}               a question is being asked
//   {t:'reveal', step, answer}              the question was answered
//   {t:'end'}                               the lecture is over
// To the lecturer:   {t:'people', n}   {t:'tally', step, counts, n}
// From a follower:   {t:'vote', step, choice}
// To a follower:     state, poll and reveal (with counts) as above, {t:'wait'} while the lecturer is
//                    away, and {t:'end'}.

//
// Accounts and leaderboards are the other half of the service: accounts.js and ledger.js, and ACCOUNTS.md.

import { DurableObject } from 'cloudflare:workers';
import { accounts, forAccounts } from './accounts.js';

export { Ledger } from './ledger.js';

const CODE = /^[A-HJ-NP-Z2-9]{6}$/;
const KEY = /^[0-9a-f]{32,64}$/;
const TOPIC = /^[a-z0-9-]{1,40}\/[a-z0-9-]{1,80}$/;
const INPUT = /^[A-Za-z0-9_-]{0,80}$/;
const LANGS = new Set(['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c']);
/** The most followers one room takes. */
const ROOM = 400;
/** A room with no lecturer is closed after this long. */
const IDLE_MS = 8 * 60 * 60 * 1000;
/** The longest message read, in characters. */
const LONGEST = 4000;

// Why a connection was closed, for the page to put into words.
const CLOSED = { none: 4404, full: 4429, key: 4403, ended: 4410, misuse: 4400, replaced: 4409 };

function allowed(request, env) {
  const origin = request.headers.get('Origin') ?? '';
  const list = (env.ALLOWED_ORIGINS ?? '').split(',').map((entry) => entry.trim());
  return list.includes('*') || list.includes(origin) ? origin || '*' : null;
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const origin = allowed(request, env);
    if (url.pathname === '/health') {
      return new Response('ok', { headers: { 'Access-Control-Allow-Origin': origin ?? 'null', 'Cache-Control': 'no-store', Vary: 'Origin' } });
    }
    if (forAccounts(url.pathname)) return accounts(request, url, env);
    const room = /^\/room\/([A-Z0-9]{6})$/.exec(url.pathname);
    if (!room || !CODE.test(room[1])) return new Response('Not found', { status: 404 });
    if (request.headers.get('Upgrade') !== 'websocket') return new Response('A WebSocket is expected here', { status: 426 });
    if (!origin) return new Response('This page may not use the service', { status: 403 });
    return env.ROOMS.get(env.ROOMS.idFromName(room[1])).fetch(request);
  },
};

async function sha256(text) {
  const digest = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(text));
  return Array.from(new Uint8Array(digest), (byte) => byte.toString(16).padStart(2, '0')).join('');
}

/** What a lecturer says is on screen, if it is well formed. */
function cleanState(message) {
  const { topic, input = '', step, lang = 'python' } = message;
  if (typeof topic !== 'string' || !TOPIC.test(topic)) return null;
  if (typeof input !== 'string' || !INPUT.test(input)) return null;
  if (!Number.isInteger(step) || step < 0 || step > 1_000_000) return null;
  if (!LANGS.has(lang)) return null;
  return { topic, input, step, lang };
}

function cleanPoll(message) {
  const { step, choices } = message;
  if (!Number.isInteger(step) || step < 0 || step > 1_000_000) return null;
  if (!Array.isArray(choices) || choices.length < 2 || choices.length > 6) return null;
  if (!choices.every((choice) => typeof choice === 'string' && choice.length > 0 && choice.length <= 240)) return null;
  return { step, choices };
}

export class Room extends DurableObject {
  /** When each connection last sent something, to turn away a flood. Forgotten when the room sleeps. */
  heard = new Map();

  /** Connections still open. One that is closing is still listed for a moment, and `leaving` is one known to be going. */
  open(tag, leaving = null) {
    return this.ctx.getWebSockets(tag).filter((socket) => socket !== leaving && socket.readyState === WebSocket.OPEN);
  }

  host(leaving = null) {
    return this.open('host', leaving).at(-1) ?? null;
  }

  followers(leaving = null) {
    return this.open('follower', leaving);
  }

  /** What the lecturer's connection carries: the step on screen and the question being asked. */
  shown() {
    return this.host()?.deserializeAttachment() ?? {};
  }

  send(socket, message) {
    try {
      socket.send(JSON.stringify(message));
    } catch { /* it has gone; its close will follow */ }
  }

  toAll(message) {
    const text = JSON.stringify(message);
    for (const socket of this.followers()) {
      try {
        socket.send(text);
      } catch { /* gone */ }
    }
  }

  counts(poll) {
    const counts = poll.choices.map(() => 0);
    let n = 0;
    for (const socket of this.followers()) {
      const vote = socket.deserializeAttachment()?.vote;
      if (vote && vote.step === poll.step && vote.choice < counts.length) {
        counts[vote.choice]++;
        n++;
      }
    }
    return { counts, n };
  }

  people(leaving = null) {
    const host = this.host();
    if (host) this.send(host, { t: 'people', n: this.followers(leaving).length });
  }

  async fetch(request) {
    const url = new URL(request.url);
    const key = url.searchParams.get('key');
    const leading = url.searchParams.get('role') === 'host';
    const stored = await this.ctx.storage.get('key');
    const pair = new WebSocketPair();
    const [client, server] = Object.values(pair);
    const refuse = (why, reason) => {
      // A browser is told nothing about a refused upgrade, so the connection is made and then closed with the reason.
      server.accept();
      server.close(CLOSED[why], reason);
      return new Response(null, { status: 101, webSocket: client });
    };

    if (leading) {
      if (!key || !KEY.test(key)) return refuse('key', 'A room is opened with a key');
      const hashed = await sha256(key);
      if (stored && stored !== hashed) return refuse('key', 'This room belongs to another lecture');
      if (!stored) await this.ctx.storage.put('key', hashed);
      await this.ctx.storage.setAlarm(Date.now() + IDLE_MS);
      // The same lecturer in a new tab, or back after a reload: the newer page leads.
      const before = this.host();
      const carried = before?.deserializeAttachment() ?? {};
      if (before) before.close(CLOSED.replaced, 'The lecture was opened in another tab');
      this.ctx.acceptWebSocket(server, ['host']);
      server.serializeAttachment(carried);
      this.send(server, { t: 'people', n: this.followers().length });
      return new Response(null, { status: 101, webSocket: client });
    }

    if (!stored) return refuse('none', 'There is no lecture with this code');
    if (this.followers().length >= ROOM) return refuse('full', 'The room is full');
    this.ctx.acceptWebSocket(server, ['follower']);
    server.serializeAttachment({});
    const { state, poll } = this.shown();
    if (state) this.send(server, { t: 'state', ...state });
    else this.send(server, { t: 'wait' });
    if (poll) this.send(server, { t: 'poll', ...poll });
    this.people();
    return new Response(null, { status: 101, webSocket: client });
  }

  async webSocketMessage(socket, data) {
    if (typeof data !== 'string' || data.length > LONGEST) return socket.close(CLOSED.misuse, 'Not a message of this service');
    let message;
    try {
      message = JSON.parse(data);
    } catch {
      return socket.close(CLOSED.misuse, 'Not a message of this service');
    }
    if (!message || typeof message !== 'object') return;
    const leading = this.ctx.getTags(socket).includes('host');

    // A lecturer's player moves a few times a second at most; a follower votes once in a while.
    const now = Date.now();
    const last = this.heard.get(socket) ?? { at: 0, early: 0 };
    const early = now - last.at < (leading ? 15 : 200);
    this.heard.set(socket, { at: now, early: early ? last.early + 1 : 0 });
    if (early && last.early > 60) return socket.close(CLOSED.misuse, 'Too many messages');
    if (early && !leading) return;

    if (!leading) {
      if (message.t !== 'vote') return;
      const { poll } = this.shown();
      if (!poll || message.step !== poll.step || !Number.isInteger(message.choice) || message.choice < 0 || message.choice >= poll.choices.length) return;
      socket.serializeAttachment({ vote: { step: poll.step, choice: message.choice } });
      const host = this.host();
      if (host) this.send(host, { t: 'tally', step: poll.step, ...this.counts(poll) });
      return;
    }

    const carried = socket.deserializeAttachment() ?? {};
    if (message.t === 'state') {
      const state = cleanState(message);
      if (!state) return;
      // A question belongs to the step it was asked at: moving anywhere else withdraws it.
      const poll = carried.poll && carried.poll.step === state.step && carried.state?.topic === state.topic ? carried.poll : undefined;
      socket.serializeAttachment({ state, poll });
      this.toAll({ t: 'state', ...state });
    } else if (message.t === 'poll') {
      const poll = cleanPoll(message);
      if (!poll) return;
      socket.serializeAttachment({ ...carried, poll });
      this.toAll({ t: 'poll', ...poll });
      this.send(socket, { t: 'tally', step: poll.step, ...this.counts(poll) });
    } else if (message.t === 'reveal') {
      const poll = carried.poll;
      if (!poll || message.step !== poll.step || !Number.isInteger(message.answer) || message.answer < 0 || message.answer >= poll.choices.length) return;
      const { counts, n } = this.counts(poll);
      socket.serializeAttachment({ ...carried, poll: undefined });
      this.toAll({ t: 'reveal', step: poll.step, answer: message.answer, counts, n });
    } else if (message.t === 'end') {
      await this.shut('The lecture has ended');
    }
  }

  async webSocketClose(socket) {
    this.heard.delete(socket);
    if (this.ctx.getTags(socket).includes('host')) {
      // Followers keep the picture they have, and are told the lecturer is away.
      if (!this.host(socket)) this.toAll({ t: 'wait' });
    } else {
      this.people(socket);
    }
    try {
      socket.close(1000, 'Closed');
    } catch { /* already closed */ }
  }

  async webSocketError(socket) {
    await this.webSocketClose(socket);
  }

  /** Close the room: everyone is told, and nothing of it is kept. */
  async shut(reason) {
    this.toAll({ t: 'end' });
    for (const socket of this.ctx.getWebSockets()) {
      try {
        socket.close(CLOSED.ended, reason);
      } catch { /* gone */ }
    }
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
  }

  async alarm() {
    // A lecturer who is still here keeps the room; one long gone gives the code back.
    if (this.host()) await this.ctx.storage.setAlarm(Date.now() + IDLE_MS);
    else await this.shut('The lecture has ended');
  }
}
