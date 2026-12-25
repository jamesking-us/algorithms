// The service, held to its promises against a copy running on this machine.
//
//   npm test          starts `wrangler dev` if nothing answers on port 8787, and stops it again
//
// Node 22 or later, for its WebSocket.

import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { randomBytes } from 'node:crypto';

const HTTP = process.env.LIVE_SERVER ?? 'http://127.0.0.1:8787';
const WS = HTTP.replace(/^http/, 'ws');
const ORIGIN = 'http://127.0.0.1:4321';

async function up() {
  try {
    return (await fetch(`${HTTP}/health`, { signal: AbortSignal.timeout(1500) })).ok;
  } catch {
    return false;
  }
}

let started = null;
if (!(await up())) {
  started = spawn('npx', ['wrangler', 'dev', '--port', '8787', '--var', 'ALLOWED_ORIGINS:*'], { stdio: 'ignore', detached: true });
  for (let tries = 0; tries < 60 && !(await up()); tries++) await new Promise((done) => setTimeout(done, 500));
  assert.ok(await up(), 'the service did not start');
}

const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
const code = () => Array.from(randomBytes(6), (byte) => ALPHABET[byte % ALPHABET.length]).join('');
const key = () => randomBytes(16).toString('hex');

/** A connection that keeps what it is sent, and can wait for a message or for its close. */
function connect(room, host) {
  const socket = new WebSocket(`${WS}/room/${room}${host ? `?role=host&key=${host}` : ''}`, { headers: { Origin: ORIGIN } });
  const got = [];
  const waiting = [];
  let closed = null;
  const settle = () => {
    for (const wait of waiting.splice(0)) {
      const k = got.findIndex(wait.test);
      if (k >= 0) wait.done(got.splice(k, 1)[0]);
      else if (closed) wait.fail(new Error(`closed (${closed.code} ${closed.reason}) while waiting for ${wait.what}`));
      else waiting.push(wait);
    }
  };
  socket.addEventListener('message', (event) => { got.push(JSON.parse(event.data)); settle(); });
  const ended = new Promise((done) => socket.addEventListener('close', (event) => { closed = { code: event.code, reason: event.reason }; settle(); done(closed); }));
  return {
    socket, got, ended,
    opened: new Promise((done, fail) => { socket.addEventListener('open', done); socket.addEventListener('error', () => fail(new Error('could not connect'))); }),
    send: (message) => socket.send(typeof message === 'string' ? message : JSON.stringify(message)),
    next: (t, more = () => true) => new Promise((done, fail) => {
      const timer = setTimeout(() => fail(new Error(`no "${t}" message came`)), 4000);
      waiting.push({ what: t, test: (m) => m.t === t && more(m), done: (m) => { clearTimeout(timer); done(m); }, fail: (e) => { clearTimeout(timer); fail(e); } });
      settle();
    }),
    quiet: async (ms = 300) => { await new Promise((done) => setTimeout(done, ms)); return got.splice(0); },
    close: () => socket.close(),
  };
}

const tests = [];
const test = (name, body) => tests.push({ name, body });
const STATE = { t: 'state', topic: 'sorting/bubble-sort', input: 'random-12', step: 7, lang: 'python' };

test('answers a health check, and nothing else over plain requests', async () => {
  assert.equal(await (await fetch(`${HTTP}/health`)).text(), 'ok');
  assert.equal((await fetch(`${HTTP}/room/${code()}`)).status, 426);
  assert.equal((await fetch(`${HTTP}/room/lowercase`)).status, 404);
  assert.equal((await fetch(`${HTTP}/anything`)).status, 404);
});

test('a code nobody opened is not a lecture', async () => {
  const stray = connect(code());
  assert.deepEqual(await stray.ended, { code: 4404, reason: 'There is no lecture with this code' });
});

test('followers get the step on screen, on joining and as it changes', async () => {
  const room = code();
  const host = connect(room, key());
  assert.equal((await host.next('people')).n, 0);
  const early = connect(room);
  await early.next('wait');
  assert.equal((await host.next('people')).n, 1);
  host.send(STATE);
  assert.deepEqual(await early.next('state'), STATE);
  const late = connect(room);
  assert.deepEqual(await late.next('state'), STATE);
  assert.equal((await host.next('people')).n, 2);
  host.send({ ...STATE, step: 8 });
  assert.equal((await early.next('state')).step, 8);
  assert.equal((await late.next('state')).step, 8);
  late.close();
  assert.equal((await host.next('people')).n, 1);
  host.close(); early.close();
});

test('what a lecturer sends is checked before anyone else sees it', async () => {
  const room = code();
  const host = connect(room, key());
  await host.next('people');
  const follower = connect(room);
  await follower.next('wait');
  for (const bad of [
    { ...STATE, topic: '../../etc/passwd' }, { ...STATE, topic: 'https://example.com/x' }, { ...STATE, step: -1 }, { ...STATE, step: 1.5 },
    { ...STATE, lang: 'cobol' }, { ...STATE, input: '<script>' }, { t: 'poll', step: 1, choices: ['only one'] }, { t: 'poll', step: 1, choices: ['a', 7] },
    { t: 'nonsense' }, [1, 2, 3], 'null',
  ]) {
    host.send(bad);
    await new Promise((done) => setTimeout(done, 30));
  }
  assert.deepEqual(await follower.quiet(), []);
  host.send(STATE);
  assert.deepEqual(await follower.next('state'), STATE);
  host.close(); follower.close();
});

test('a question is put to the class, counted for the lecturer, and revealed to all', async () => {
  const room = code();
  const host = connect(room, key());
  await host.next('people');
  const class_ = [connect(room), connect(room), connect(room)];
  for (const one of class_) await one.next('wait');
  host.send(STATE);
  const poll = { t: 'poll', step: 7, choices: ['Swap them', 'Leave them', 'Mark it final'] };
  host.send(poll);
  for (const one of class_) assert.deepEqual(await one.next('poll'), poll);
  assert.deepEqual(await host.next('tally'), { t: 'tally', step: 7, counts: [0, 0, 0], n: 0 });
  class_[0].send({ t: 'vote', step: 7, choice: 0 });
  await host.next('tally', (m) => m.n === 1);
  class_[1].send({ t: 'vote', step: 7, choice: 1 });
  await host.next('tally', (m) => m.n === 2);
  class_[2].send({ t: 'vote', step: 7, choice: 0 });
  assert.deepEqual((await host.next('tally', (m) => m.n === 3)).counts, [2, 1, 0]);
  // A change of mind moves a vote; it does not add one. Votes on another question, or outside the choices, do nothing.
  await new Promise((done) => setTimeout(done, 250));
  class_[1].send({ t: 'vote', step: 7, choice: 2 });
  assert.deepEqual((await host.next('tally', (m) => m.counts[2] === 1)).counts, [2, 0, 1]);
  await new Promise((done) => setTimeout(done, 250));
  class_[1].send({ t: 'vote', step: 6, choice: 0 });
  class_[0].send({ t: 'vote', step: 7, choice: 9 });
  assert.deepEqual((await host.quiet()).filter((m) => m.t === 'tally'), []);
  // Someone who joins part way through sees the question too.
  const late = connect(room);
  await late.next('state');
  assert.deepEqual(await late.next('poll'), poll);
  host.send({ t: 'reveal', step: 7, answer: 0 });
  for (const one of [...class_, late]) assert.deepEqual(await one.next('reveal'), { t: 'reveal', step: 7, answer: 0, counts: [2, 0, 1], n: 3 });
  // A follower cannot lead: none of this reaches anyone.
  class_[0].send({ ...STATE, step: 99 });
  class_[0].send({ t: 'end' });
  assert.deepEqual((await class_[1].quiet()).filter((m) => m.t === 'end' || m.step === 99), []);
  host.close(); late.close();
  for (const one of class_) one.close();
});

test('only the lecturer who opened a room can lead it, from one page at a time', async () => {
  const room = code();
  const mine = key();
  const host = connect(room, mine);
  await host.next('people');
  host.send(STATE);
  const thief = connect(room, key());
  assert.equal((await thief.ended).code, 4403);
  assert.equal((await connect(room, 'short').ended).code, 4403);
  // The same lecturer after a reload: the new page leads, and the step on screen is still known.
  const again = connect(room, mine);
  await again.next('people');
  assert.equal((await host.ended).code, 4409);
  const follower = connect(room);
  assert.deepEqual(await follower.next('state'), STATE);
  again.close(); follower.close();
});

test('followers are told when the lecturer is away, and when the lecture ends', async () => {
  const room = code();
  const mine = key();
  const host = connect(room, mine);
  await host.next('people');
  const follower = connect(room);
  await follower.next('wait');
  host.send(STATE);
  await follower.next('state');
  host.close();
  await follower.next('wait');
  const back = connect(room, mine);
  await back.next('people');
  back.send({ t: 'end' });
  await follower.next('end');
  assert.equal((await follower.ended).code, 4410);
  await back.ended;
  // The code is free again: it is no longer a lecture.
  assert.equal((await connect(room).ended).code, 4404);
});

test('a flood from one follower closes that follower only', async () => {
  const room = code();
  const host = connect(room, key());
  await host.next('people');
  const calm = connect(room);
  const loud = connect(room);
  await calm.next('wait');
  await loud.next('wait');
  await loud.opened;
  for (let k = 0; k < 200; k++) loud.send({ t: 'vote', step: 1, choice: 0 });
  assert.equal((await loud.ended).code, 4400);
  host.send(STATE);
  assert.deepEqual(await calm.next('state'), STATE);
  const huge = connect(room);
  await huge.next('state');
  huge.send('x'.repeat(5000));
  assert.equal((await huge.ended).code, 4400);
  host.close(); calm.close();
});

let failed = 0;
for (const { name, body } of tests) {
  try {
    await body();
    console.log(`ok    ${name}`);
  } catch (error) {
    failed++;
    console.log(`FAIL  ${name}: ${error.message}`);
  }
}
if (started) process.kill(-started.pid);
console.log(failed ? `${failed} failed` : `all ${tests.length} passed`);
process.exit(failed ? 1 : 0);
