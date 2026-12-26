// Accounts, leaderboards and classes, held to ACCOUNTS.md against a copy running on this machine.
//
//   npm test                           this and the tests of lecture rooms, against one server
//   node test/accounts.test.mjs        this alone; starts the server if nothing answers on port 8787, and stops it again
//
// What the server keeps outlives a run, so every account here has a name of its own and is deleted at the end.

import assert from 'node:assert/strict';
import { randomBytes } from 'node:crypto';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { createServer, request as plainRequest } from 'node:http';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { DAILY_POINTS, creditable, keyOf } from '../src/credits.js';
import { ADMIN_KEY, BARE, HTTP, PROVIDER, serve } from './server.mjs';

const ORIGIN = 'http://127.0.0.1:4321';
const BACK = `${ORIGIN}/progress/?a=1`;
const DAY = 86_400_000;
const RUN = randomBytes(5).toString('hex');
const TOPICS = JSON.parse(readFileSync(new URL('../src/topics.json', import.meta.url), 'utf-8'));
const HANDLE = /^[A-Z][a-z]+ [A-Z][a-z]+ [1-9]\d{3}$/;

const stop = await serve();
const ways = await (await fetch(`${HTTP}/accounts`)).json().catch(() => ({}));
assert.ok(ways.dev && ways.providers.length === 2, 'the server that is running is not set up for these tests: stop it, and they will start their own');

/** A browser: it keeps cookies, and says which page it is on. */
function browser(at = HTTP) {
  const jar = new Map();
  const ask = async (method, path, body, headers = {}) => {
    const answer = await fetch(`${at}${path}`, {
      method,
      redirect: 'manual',
      headers: { Origin: ORIGIN, Cookie: [...jar].map(([name, value]) => `${name}=${value}`).join('; '), ...headers },
      body: body === undefined ? undefined : typeof body === 'string' ? body : JSON.stringify(body),
    });
    for (const line of answer.headers.getSetCookie()) {
      const [, name, value] = /^([^=]+)=([^;]*)/.exec(line);
      if (/Max-Age=0/.test(line)) jar.delete(name);
      else jar.set(name, value);
    }
    const text = await answer.text();
    let said = text;
    try {
      said = JSON.parse(text);
    } catch { /* not JSON */ }
    return { status: answer.status, headers: answer.headers, said };
  };
  /** Ask, and expect it to be granted. */
  const get = async (method, path, body) => {
    const { status, said } = await ask(method, path, body);
    assert.equal(status, 200, `${method} ${path} answered ${status} ${JSON.stringify(said)}`);
    return said;
  };
  const refused = async (status, error, method, path, body) => {
    const answer = await ask(method, path, body);
    assert.deepEqual([answer.status, answer.said], [status, { error }], `${method} ${path}`);
  };
  return { jar, ask, get, refused };
}

const made = [];
/** Someone signed in, under a name of this run. */
async function person(name) {
  const one = browser();
  await one.get('POST', '/auth/dev', { as: `${RUN} ${name}` });
  made.push(one);
  return one;
}

const good = (at) => [{ at, right: 5, asked: 5 }];
/** A record with this many topics passed at a moment. */
const passes = (count, at) => ({ watched: {}, quizzes: Object.fromEntries(TOPICS.slice(0, count).map((id) => [id, good(at)])) });
const send = (one, record) => one.get('PUT', '/me/progress', record);

/** Set the service's clock this far ahead of the real one. */
const setClock = (ahead) => browser().get('POST', '/dev/clock', { ahead });
/** A test that moves the service's clock, which is put right again however it ends. */
const timed = (name, body) => test(name, () => body().finally(() => setClock(0)));
/** How far ahead noon is, some days from now: far from midnight, so that a slow run stays within its day. */
const noon = (days) => (Math.floor(Date.now() / DAY) + days) * DAY + DAY / 2 - Date.now();

/** What the site's owner sends from a terminal: a key, and no page. */
async function owner(what, body, key = ADMIN_KEY, at = HTTP) {
  const answer = await fetch(`${at}/admin/${what}`, { method: 'POST', headers: key === null ? {} : { Authorization: `Bearer ${key}` }, body: typeof body === 'string' ? body : JSON.stringify(body) });
  return [answer.status, await answer.json()];
}

const tests = [];
const test = (name, body) => tests.push({ name, body });

test('says how one can sign in, to the page that asks', async () => {
  const { said, headers } = await browser().ask('GET', '/accounts');
  assert.deepEqual(said, { providers: ['google', 'github'], dev: true });
  assert.equal(headers.get('Access-Control-Allow-Origin'), ORIGIN);
  assert.equal(headers.get('Access-Control-Allow-Credentials'), 'true');
  assert.equal(headers.get('Vary'), 'Origin');
  assert.equal(headers.get('Cache-Control'), 'no-store');
  const before = await browser().ask('OPTIONS', '/me/progress', undefined, { 'Access-Control-Request-Method': 'PUT' });
  assert.equal(before.status, 204);
  for (const method of ['GET', 'POST', 'PUT', 'DELETE']) assert.ok(before.headers.get('Access-Control-Allow-Methods').includes(method));
  assert.equal(before.headers.get('Access-Control-Allow-Headers'), 'Content-Type');
});

test('signs in and out, and the session is dead once signed out', async () => {
  const one = browser();
  assert.deepEqual(await one.get('GET', '/me'), { signedIn: false });
  const { headers } = await one.ask('POST', '/auth/dev', { as: `${RUN} in and out` });
  const [line] = headers.getSetCookie();
  assert.match(line, /^va_session=[0-9a-f]{64}; HttpOnly; Path=\/; SameSite=Lax; Max-Age=5184000$/);
  const me = await one.get('GET', '/me');
  assert.match(me.handle, HANDLE);
  assert.ok(Math.abs(me.since - Date.now()) < 60_000);
  assert.deepEqual({ ...me, handle: '', since: 0, rank: { ...me.rank, all: 0 } }, {
    signedIn: true, handle: '', since: 0, standing: { points: 0, week: 0, watched: 0, passed: 0, level: 1, waiting: 0 }, rank: { all: 0, week: null }, classes: [],
  });
  assert.ok(me.rank.all >= 1);
  const token = one.jar.get('va_session');
  assert.deepEqual(await one.get('POST', '/auth/signout'), { signedIn: false });
  assert.equal(one.jar.has('va_session'), false);
  const thief = browser();
  thief.jar.set('va_session', token);
  assert.deepEqual(await thief.get('GET', '/me'), { signedIn: false });
  // The same name is the same account.
  const again = await person('in and out');
  assert.equal((await again.get('GET', '/me')).handle, me.handle);
});

test('a change is refused unless a page of the site asks for it', async () => {
  const one = await person('origin');
  const cookie = `va_session=${one.jar.get('va_session')}`;
  for (const [method, path] of [['POST', '/auth/dev'], ['POST', '/auth/signout'], ['PUT', '/me/progress'], ['POST', '/me/handle'], ['DELETE', '/me'], ['POST', '/classes'], ['POST', '/classes/ABCDEF/remove'], ['POST', '/dev/clock']]) {
    const answer = await fetch(`${HTTP}${path}`, { method, headers: { Cookie: cookie }, body: '{}' });
    assert.deepEqual([answer.status, await answer.json()], [403, { error: 'forbidden' }], path);
  }
  assert.equal((await one.get('GET', '/me')).signedIn, true);
});

test('someone signed out has no account to change and no classes to see', async () => {
  const one = browser();
  for (const [method, path, body] of [
    ['PUT', '/me/progress', {}], ['POST', '/me/handle'], ['DELETE', '/me'], ['POST', '/classes', { name: 'x' }], ['GET', '/classes/ABCDEF'],
    ['POST', '/classes/ABCDEF/join'], ['POST', '/classes/ABCDEF/leave'], ['POST', '/classes/ABCDEF/remove', { handle: 'x' }], ['DELETE', '/classes/ABCDEF'], ['GET', '/classes/ABCDEF/board?span=all'],
  ]) {
    await one.refused(401, 'signed-out', method, path, body);
    // The same with a cookie that opens nothing.
    one.jar.set('va_session', '0'.repeat(64));
    await one.refused(401, 'signed-out', method, path, body);
    one.jar.clear();
  }
});

test('records are merged, in either order and any number of times, and earn what the site says they do', async () => {
  const now = Date.now();
  const [a, b] = TOPICS;
  const phone = { watched: { [a]: { at: now - 1000 } }, quizzes: { [a]: good(now - 900) } };
  const laptop = { watched: { [b]: { at: now - 800 } }, quizzes: { [a]: [{ at: now - 2000, right: 1, asked: 5 }] } };
  const both = {
    watched: { [a]: { at: now - 1000 }, [b]: { at: now - 800 } },
    quizzes: { [a]: [{ at: now - 2000, right: 1, asked: 5 }, { at: now - 900, right: 5, asked: 5 }] },
  };
  const one = await person('merge');
  const first = await send(one, phone);
  assert.deepEqual(first.progress, phone);
  assert.equal(first.standing.points, 40);
  const second = await send(one, laptop);
  assert.deepEqual(second.progress, both);
  assert.equal(second.standing.points, 50);
  assert.deepEqual([second.standing.watched, second.standing.passed], [2, 1]);
  assert.deepEqual(await send(one, laptop), second);
  assert.deepEqual(await send(one, second.progress), second);
  const { standing, rank } = await one.get('GET', '/me');
  assert.deepEqual({ standing, rank }, { standing: second.standing, rank: second.rank });
  const other = await person('merge the other way');
  await send(other, laptop);
  assert.deepEqual((await send(other, phone)).progress, both);
});

test('a week\'s challenge is credited in its own week, and one from long ago is not', async () => {
  const now = Date.now();
  // Monday at midnight, universal time: 1 January 1970 was a Thursday.
  const monday = (Math.floor(now / DAY) - ((Math.floor(now / DAY) + 3) % 7)) * DAY;
  const five = (from, until) => Object.fromEntries(TOPICS.slice(0, 5).map((id, k) => [id, good(Math.min(from + k, until - 1))]));
  const thisWeek = { watched: {}, quizzes: five(monday, now), challenges: { [monday]: now } };
  const one = await person('challenge');
  const first = await send(one, thisWeek);
  assert.deepEqual(first.progress, thisWeek);
  // Five passed, and the fifty of the week.
  assert.equal(first.standing.points, 5 * 30 + 50);
  assert.equal(first.standing.waiting, 0);
  assert.equal((await send(one, thisWeek)).standing.points, 200);
  // Four passed is not the challenge, whatever the record says.
  const four = await person('challenge of four');
  assert.equal((await send(four, { ...thisWeek, quizzes: Object.fromEntries(Object.entries(thisWeek.quizzes).slice(1)) })).standing.points, 4 * 30);
  // A week of last month: its passes are paid for, the challenge is not, and nothing is left waiting for it.
  const old = monday - 4 * 7 * DAY;
  const late = await person('challenge of long ago');
  const then = await send(late, { watched: {}, quizzes: five(old, old + DAY), challenges: { [old]: old + DAY } });
  assert.deepEqual([then.standing.points, then.standing.waiting], [150, 0]);
});

test('topics that do not exist and dates to come earn nothing', async () => {
  const now = Date.now();
  const one = await person('made up');
  const { standing } = await send(one, {
    watched: { 'sorting/no-such-sort': { at: now }, [TOPICS[0]]: { at: now + DAY }, 'not a topic': { at: now } },
    quizzes: { 'sorting/no-such-sort': good(now), [TOPICS[1]]: good(now + 10 * 60_000) },
  });
  assert.deepEqual(standing, { points: 0, week: 0, watched: 0, passed: 0, level: 1, waiting: 0 });
});

test('what is not a record is refused, and so is one too large', async () => {
  const one = await person('misuse');
  for (const bad of ['', '{', 'null', '[]', '7']) await one.refused(400, 'bad-request', 'PUT', '/me/progress', bad);
  await one.refused(413, 'too-large', 'PUT', '/me/progress', JSON.stringify({ pad: 'x'.repeat(512 * 1024) }));
  // Two that fit, and do not fit together: the first stays.
  const sittings = (from) => ({ quizzes: Object.fromEntries(Array.from({ length: 20 }, (_, k) => [TOPICS[from + k], Array.from({ length: 400 }, (_, n) => ({ at: 1e12 + n, right: 1, asked: 5 }))])) });
  const kept = await send(one, sittings(0));
  assert.equal(Object.keys(kept.progress.quizzes).length, 20);
  await one.refused(413, 'too-large', 'PUT', '/me/progress', sittings(20));
  assert.deepEqual((await send(one, {})).progress, kept.progress);
});

test('a handle can be changed twenty times a day', async () => {
  const one = await person('handle');
  let before = (await one.get('GET', '/me')).handle;
  for (let k = 0; k < 20; k++) {
    const { handle } = await one.get('POST', '/me/handle');
    assert.match(handle, HANDLE);
    assert.notEqual(handle, before);
    before = handle;
  }
  await one.refused(429, 'too-many', 'POST', '/me/handle');
  assert.equal((await one.get('GET', '/me')).handle, before);
});

test('the world board: most points first, equal points equal places, and the reader wherever they stand', async () => {
  const now = Date.now();
  const people = [await person('first'), await person('second'), await person('also second'), await person('last')];
  const before = { all: await browser().get('GET', '/board?span=all'), week: await browser().get('GET', '/board?span=week') };
  // More than anyone else here has, so that all of them are among those shown.
  const above = Math.ceil((before.all.top[0]?.points ?? 0) / 30);
  assert.ok((above + 4) * 30 <= DAILY_POINTS, 'the accounts of earlier runs fill the board: delete live/.wrangler');
  for (const [k, count] of [4, 3, 3, 2].entries()) await send(people[k], passes(above + count, now));

  const expected = [1, 2, 2, 4];
  for (const [k, one] of people.entries()) {
    const board = await one.get('GET', '/board?span=all');
    const { handle, rank } = await one.get('GET', '/me');
    const points = (above + [4, 3, 3, 2][k]) * 30;
    assert.deepEqual(board.you, { rank: expected[k], points });
    assert.equal(rank.all, expected[k]);
    const mine = board.top.filter((row) => row.you);
    assert.equal(mine.length, 1);
    assert.deepEqual({ ...mine[0], level: 0 }, { rank: expected[k], handle, points, passed: points / 30, level: 0, you: true });
    assert.equal(board.players, before.all.players + 4);
    assert.ok(board.top.length <= 50);
    assert.ok(board.top.every((row, n) => n === 0 || row.points <= board.top[n - 1].points));
  }

  // What was done long ago counts from when the service first hears of it.
  const old = await person('long ago');
  const { standing, rank } = await send(old, passes(above + 1, now - 400 * DAY));
  assert.deepEqual([standing.points, standing.week, rank.all], [(above + 1) * 30, (above + 1) * 30, 5]);
  const week = await old.get('GET', '/board?span=week');
  assert.deepEqual(week.you, { rank: rank.week, points: standing.week });
  assert.equal(week.players, before.week.players + 5);
  assert.equal(new Date(week.weekStart).getUTCDay(), 1);
  assert.equal(week.weekStart % DAY, 0);
  assert.ok(week.weekStart <= now && now < week.weekStart + 7 * DAY);
  const all = await old.get('GET', '/board?span=all');
  assert.equal(all.you.rank, 5);

  // Anyone may read it, and is told nothing about themselves.
  const stranger = await browser().get('GET', '/board?span=all');
  assert.equal(stranger.you, null);
  assert.ok(stranger.top.every((row) => Object.keys(row).join() === 'rank,handle,points,passed,level'));
  await browser().refused(400, 'bad-request', 'GET', '/board?span=year');

  // A mark taken back keeps its points, earns nothing a second time, and leaves nobody counted twice.
  await send(people[3], { watched: { [TOPICS[600]]: { at: now } } });
  await send(people[3], { watched: { [TOPICS[600]]: { at: now + 1, gone: true } } });
  await send(people[3], { watched: { [TOPICS[600]]: { at: now + 2 } } });
  assert.deepEqual((await people[3].get('GET', '/board?span=all')).you, { rank: 4, points: (above + 2) * 30 + 10 });
  assert.equal((await people[3].get('GET', '/board?span=all')).players, before.all.players + 5);
  for (const one of [...people, old]) await one.get('DELETE', '/me');
  const after = await browser().get('GET', '/board?span=all');
  assert.deepEqual([after.players, after.top], [before.all.players, before.all.top]);
  assert.equal((await browser().get('GET', '/board?span=week')).players, before.week.players);
});

test('a class: started, found by its code, joined, left and deleted', async () => {
  const lecturer = await person('lecturer');
  const student = await person('student');
  const { code, name } = await lecturer.get('POST', '/classes', { name: '  Algo\u0000rithms\u202e 101\n ' });
  assert.match(code, /^[A-HJ-NP-Z2-9]{6}$/);
  assert.equal(name, 'Algorithms 101');
  assert.deepEqual((await lecturer.get('GET', '/me')).classes, [{ code, name, owner: true, members: 1 }]);
  assert.deepEqual(await student.get('GET', `/classes/${code}`), { code, name, members: 1, member: false, owner: false });
  await student.refused(403, 'forbidden', 'GET', `/classes/${code}/board?span=all`);
  assert.deepEqual(await student.get('POST', `/classes/${code}/join`), { code, name });
  assert.deepEqual(await student.get('POST', `/classes/${code}/join`), { code, name });
  assert.deepEqual(await student.get('GET', `/classes/${code}`), { code, name, members: 2, member: true, owner: false });
  assert.deepEqual((await student.get('GET', '/me')).classes, [{ code, name, owner: false, members: 2 }]);

  await send(student, passes(2, Date.now() - 10 * DAY));
  const all = await student.get('GET', `/classes/${code}/board?span=all`);
  const names = [(await student.get('GET', '/me')).handle, (await lecturer.get('GET', '/me')).handle];
  assert.deepEqual([all.span, all.players, all.you], ['all', 2, { rank: 1, points: 60 }]);
  assert.deepEqual(all.top, [
    { rank: 1, handle: names[0], points: 60, passed: 2, level: 2, you: true }, { rank: 2, handle: names[1], points: 0, passed: 0, level: 1 },
  ]);
  const week = await student.get('GET', `/classes/${code}/board?span=week`);
  assert.deepEqual([week.players, week.top.map((row) => [row.rank, row.points]), week.you], [2, [[1, 60], [2, 0]], { rank: 1, points: 60 }]);
  assert.deepEqual(Object.keys(week), Object.keys(await student.get('GET', '/board?span=week')));

  await lecturer.refused(403, 'forbidden', 'POST', `/classes/${code}/leave`);
  await student.refused(403, 'forbidden', 'DELETE', `/classes/${code}`);
  assert.deepEqual(await student.get('POST', `/classes/${code}/leave`), { left: true });
  await student.refused(403, 'forbidden', 'GET', `/classes/${code}/board?span=all`);
  await student.get('POST', `/classes/${code}/join`);
  assert.deepEqual(await lecturer.get('DELETE', `/classes/${code}`), { deleted: true });
  await student.refused(404, 'not-found', 'GET', `/classes/${code}`);
  assert.deepEqual((await student.get('GET', '/me')).classes, []);
  await student.refused(404, 'not-found', 'GET', '/classes/lowercase');
  await student.refused(404, 'not-found', 'PUT', '/classes/ABCDEF', {});
  for (const bad of [undefined, 7, '', ' \u0007 ', 'x'.repeat(61)]) await lecturer.refused(400, 'bad-request', 'POST', '/classes', { name: bad });
  assert.equal((await lecturer.get('POST', '/classes', { name: '\u{1F333}'.repeat(60) })).name.length, 120);
});

test('the one who started a class takes a member out of it, for good', async () => {
  const lecturer = await person('removes');
  const student = await person('is removed');
  const other = await person('is not removed');
  const { code } = await lecturer.get('POST', '/classes', { name: 'Removing' });
  const second = await lecturer.get('POST', '/classes', { name: 'Another' });
  for (const one of [student, other]) await one.get('POST', `/classes/${code}/join`);
  const { handle } = await student.get('GET', '/me');
  const own = (await lecturer.get('GET', '/me')).handle;
  await other.refused(403, 'forbidden', 'POST', `/classes/${code}/remove`, { handle });
  await student.refused(403, 'forbidden', 'POST', `/classes/${code}/remove`, { handle });
  await lecturer.refused(400, 'bad-request', 'POST', `/classes/${code}/remove`, { handle: own });
  for (const bad of [{}, { handle: 7 }, { handle: '' }, '{']) await lecturer.refused(400, 'bad-request', 'POST', `/classes/${code}/remove`, bad);
  await lecturer.refused(404, 'not-found', 'POST', `/classes/${code}/remove`, { handle: 'Nobody Here 1000' });
  // An account that exists, and is not in that class.
  await lecturer.refused(404, 'not-found', 'POST', `/classes/${second.code}/remove`, { handle });
  await lecturer.refused(404, 'not-found', 'POST', '/classes/222222/remove', { handle });

  assert.deepEqual(await lecturer.get('POST', `/classes/${code}/remove`, { handle }), { removed: true });
  await lecturer.refused(404, 'not-found', 'POST', `/classes/${code}/remove`, { handle });
  assert.deepEqual((await student.get('GET', '/me')).classes, []);
  await student.refused(403, 'forbidden', 'GET', `/classes/${code}/board?span=all`);
  await student.refused(403, 'forbidden', 'POST', `/classes/${code}/join`);
  // Another name does not help, and other classes are open as before.
  await student.get('POST', '/me/handle');
  await student.refused(403, 'forbidden', 'POST', `/classes/${code}/join`);
  await student.get('POST', `/classes/${second.code}/join`);
  assert.equal((await lecturer.get('GET', `/classes/${code}/board?span=all`)).players, 2);
});

test('the site\'s owner takes an account off the world boards, and puts it back', async () => {
  const one = await person('hidden');
  const other = await person('not hidden');
  await send(one, passes(3, Date.now()));
  await send(other, passes(2, Date.now()));
  const { code } = await other.get('POST', '/classes', { name: 'Hiding' });
  await one.get('POST', `/classes/${code}/join`);
  const me = await one.get('GET', '/me');
  const { handle } = me;
  const boards = async (who) => Promise.all(['all', 'week'].map((span) => who.get('GET', `/board?span=${span}`)));
  const before = await boards(one);
  const rank = (await other.get('GET', '/me')).rank;

  for (const key of ['wrong', '', `${ADMIN_KEY}x`, ADMIN_KEY.slice(1), null]) assert.deepEqual(await owner('hide', { handle }, key), [403, { error: 'forbidden' }]);
  for (const bad of ['', '{', {}, { handle: 7 }]) assert.deepEqual(await owner('hide', bad), [400, { error: 'bad-request' }]);
  for (const what of ['hide', 'show']) assert.deepEqual(await owner(what, { handle: 'Nobody Here 1000' }), [404, { error: 'not-found' }]);
  assert.deepEqual(await boards(one), before);

  const unseen = async () => {
    for (const [k, board] of (await boards(one)).entries()) {
      assert.deepEqual([board.players, board.you], [before[k].players - 1, null]);
      assert.ok(board.top.every((row) => row.handle !== handle && !row.you));
    }
  };
  // Asking twice is the same as asking once.
  for (let k = 0; k < 2; k++) assert.deepEqual(await owner('hide', { handle }), [200, { hidden: true }]);
  await unseen();
  assert.deepEqual(await one.get('GET', '/me'), { ...me, rank: { all: null, week: null } });
  assert.deepEqual((await other.get('GET', '/me')).rank, { all: rank.all - 1, week: rank.week - 1 });
  // Points still come, and the class still sees them.
  const more = await send(one, passes(4, Date.now()));
  assert.deepEqual([more.standing.points, more.rank], [120, { all: null, week: null }]);
  await unseen();
  assert.deepEqual((await one.get('GET', `/classes/${code}/board?span=all`)).you, { rank: 1, points: 120 });

  for (let k = 0; k < 2; k++) assert.deepEqual(await owner('show', { handle }), [200, { hidden: false }]);
  const after = await boards(one);
  assert.deepEqual(after.map((board) => [board.players, board.you.points]), before.map((board) => [board.players, 120]));
  assert.ok((await one.get('GET', '/me')).rank.all >= 1);
  // One deleted while hidden is not taken off the count a second time.
  await owner('hide', { handle });
  await one.get('DELETE', '/me');
  assert.deepEqual((await boards(other)).map((board) => board.players), before.map((board) => board.players - 1));
});

test('what is credited, of any kind: once each, oldest first, and no more than is left', () => {
  const gain = (kind, id, at, points) => ({ kind, id, at, points });
  const all = [gain('kept', 'b', 5, 10), gain('challenge', '1767571200000', 3, 50), gain('kept', 'b', 4, 10), gain('kept', 'a', 4, 10), gain('new', 'a', 4, 5)];
  const none = creditable(all, () => false, 0);
  assert.deepEqual(none, { credited: [], waiting: 85 });
  const some = creditable(all, () => false, 74);
  assert.deepEqual([some.credited.map(keyOf), some.waiting], [['challenge 1767571200000 1', 'kept a 1', 'kept b 1'], 15]);
  // The same whatever order they come in.
  assert.deepEqual(creditable([...all].reverse(), () => false, 74), some);
  const had = new Set(some.credited.map(keyOf));
  const rest = creditable(all, (key) => had.has(key), 1000);
  assert.deepEqual([rest.credited.map(keyOf), rest.waiting], [['new a 1', 'kept b 2'], 0]);
});

timed('no more than 2000 points a day: the rest waits, and comes oldest first', async () => {
  await setClock(noon(1));
  const then = Date.now() - 40 * DAY;
  // Oldest to newest: 190 watched, 5 passed, 20 watched. Sent newest first.
  const list = [...Array(190).fill('watched'), ...Array(5).fill('passed'), ...Array(20).fill('watched')].map((kind, k) => [TOPICS[k], kind, then + k * 1000]).reverse();
  const record = {
    watched: Object.fromEntries(list.filter(([, kind]) => kind === 'watched').map(([id, , at]) => [id, { at }])),
    quizzes: Object.fromEntries(list.filter(([, kind]) => kind === 'passed').map(([id, , at]) => [id, good(at)])),
  };
  const one = await person('in a hurry');
  const first = await send(one, record);
  const { points, watched, passed, waiting } = first.standing;
  // The fourth pass would go over, and nothing newer goes ahead of it.
  assert.deepEqual({ points, watched, passed, waiting }, { points: 1990, watched: 190, passed: 3, waiting: 260 });
  assert.deepEqual(await send(one, record), first);
  assert.deepEqual((await one.get('GET', '/me')).standing, first.standing);
  // Something new and small, later the same day, waits its turn.
  assert.deepEqual((await send(one, { watched: { [TOPICS[300]]: { at: then + DAY } } })).standing, { ...first.standing, waiting: 270 });

  // A new day alone changes nothing. The next save does, though the record is the same.
  await setClock(noon(2));
  assert.equal((await one.get('GET', '/me')).standing.waiting, 270);
  const second = (await send(one, {})).standing;
  assert.deepEqual([second.points, second.watched, second.passed, second.waiting], [2260, 211, 5, 0]);
  // What was credited today counts towards today.
  const everything = { watched: Object.fromEntries(TOPICS.map((id) => [id, { at: then }])), quizzes: passes(TOPICS.length, then).quizzes };
  const third = (await send(one, everything)).standing;
  assert.ok(third.points <= 2260 + DAILY_POINTS - 270 && third.points > 2260 + DAILY_POINTS - 270 - 30, `${third.points}`);
  // Nobody is at the top of a board at once by claiming everything.
  const total = third.points + third.waiting;
  assert.ok(total >= TOPICS.length * 40);
  await setClock(noon(3));
  const fourth = (await send(one, {})).standing;
  assert.ok(fourth.points - third.points <= DAILY_POINTS && fourth.points - third.points > DAILY_POINTS - 30);
  assert.equal(fourth.points + fourth.waiting, total);
  // Deleted while the clock is here, so that the count of players in this week is left as it was.
  await one.get('DELETE', '/me');
});

timed('a week is over on Monday, and points are of the week they were credited in', async () => {
  const one = await person('two weeks');
  const idle = await person('one week');
  const { code } = await one.get('POST', '/classes', { name: 'Weeks' });
  await idle.get('POST', `/classes/${code}/join`);
  for (const who of [one, idle]) assert.equal((await send(who, passes(2, Date.now()))).standing.week, 60);
  const { weekStart } = await one.get('GET', '/board?span=week');
  // Noon of a Monday five weeks on, which no other test has been to.
  await setClock(weekStart + 35.5 * DAY - Date.now());
  assert.equal((await one.get('GET', '/board?span=week')).weekStart, weekStart + 35 * DAY);
  for (const who of [one, idle]) {
    // The same record again earns nothing in the new week.
    const { standing, rank } = await send(who, passes(2, Date.now()));
    assert.deepEqual([standing.points, standing.week, rank.week], [60, 0, null]);
  }
  assert.deepEqual([(await one.get('GET', '/board?span=week')).players, (await one.get('GET', '/board?span=week')).you], [0, null]);
  // Hiding and showing someone whose week is over puts them on no board of this one.
  const { handle } = await idle.get('GET', '/me');
  await owner('hide', { handle });
  await owner('show', { handle });
  // The record dates it weeks before: it counts when the service hears of it.
  const { standing, rank } = await send(one, passes(3, Date.now()));
  assert.deepEqual([standing.points, standing.week, rank.week], [90, 30, 1]);
  const week = await one.get('GET', '/board?span=week');
  assert.deepEqual([week.players, week.you, week.top.length], [1, { rank: 1, points: 30 }, 1]);
  const mine = await one.get('GET', `/classes/${code}/board?span=week`);
  assert.deepEqual(mine.top.map((row) => row.points), [30, 0]);
  // Deleted while the clock is here, so that the count of players in this week is left as it was.
  for (const who of [one, idle]) await who.get('DELETE', '/me');
  assert.equal((await browser().get('GET', '/board?span=week')).players, 0);
});

timed('coming back to a topic is credited up to four times, and what is dated ahead once its time comes', async () => {
  const one = await person('comes back');
  const start = Date.now() - 30 * DAY;
  const days = (count) => ({ quizzes: { [TOPICS[0]]: Array.from({ length: count }, (_, k) => good(start + k * DAY)[0]) } });
  const worth = [];
  for (const count of [1, 2, 3, 3, 6]) worth.push((await send(one, days(count))).standing.points);
  assert.deepEqual(worth, [30, 40, 50, 50, 70]);
  const ahead = { watched: { [TOPICS[1]]: { at: Date.now() + DAY } } };
  assert.deepEqual((({ points, waiting }) => [points, waiting])((await send(one, ahead)).standing), [70, 0]);
  await setClock(DAY + 60_000);
  assert.equal((await send(one, ahead)).standing.points, 80);
});

test('twenty classes started, thirty joined', async () => {
  const one = await person('starts many');
  const two = await person('joins many');
  const codes = [];
  for (let k = 0; k < 20; k++) codes.push((await one.get('POST', '/classes', { name: `Class ${k}` })).code);
  await one.refused(429, 'too-many', 'POST', '/classes', { name: 'One more' });
  for (let k = 0; k < 11; k++) await two.get('POST', '/classes', { name: `Class ${k}` });
  for (const code of codes.slice(0, 19)) await two.get('POST', `/classes/${code}/join`);
  await two.refused(429, 'too-many', 'POST', `/classes/${codes[19]}/join`);
  // One already joined can still be joined again.
  await two.get('POST', `/classes/${codes[0]}/join`);
  assert.equal((await two.get('GET', '/me')).classes.length, 30);
});

test('a class takes five hundred', async () => {
  const lecturer = await person('large class');
  const { code } = await lecturer.get('POST', '/classes', { name: 'Large' });
  const crowd = [];
  for (let k = 0; k < 500; k += 20) crowd.push(...await Promise.all(Array.from({ length: 20 }, (_, n) => person(`crowd ${k + n}`))));
  const last = crowd.pop();
  for (let k = 0; k < crowd.length; k += 20) await Promise.all(crowd.slice(k, k + 20).map((one) => one.get('POST', `/classes/${code}/join`)));
  await last.refused(429, 'too-many', 'POST', `/classes/${code}/join`);
  const board = await lecturer.get('GET', `/classes/${code}/board?span=all`);
  assert.deepEqual([board.players, board.top.length], [500, 500]);
  assert.equal(new Set(board.top.map((row) => row.handle)).size, 500);
});

test('deleting an account takes everything of it, on every device', async () => {
  const one = await person('gone');
  const tablet = await person('gone');
  const other = await person('stays');
  const record = passes(3, Date.now());
  await send(one, record);
  const mine = await one.get('POST', '/classes', { name: 'Mine' });
  const theirs = await other.get('POST', '/classes', { name: 'Theirs' });
  await other.get('POST', `/classes/${mine.code}/join`);
  await one.get('POST', `/classes/${theirs.code}/join`);
  const { players } = await other.get('GET', '/board?span=all');
  assert.deepEqual(await one.get('DELETE', '/me'), { signedIn: false });
  assert.equal(one.jar.has('va_session'), false);
  assert.deepEqual(await tablet.get('GET', '/me'), { signedIn: false });
  assert.deepEqual((await other.get('GET', '/me')).classes, [{ ...theirs, owner: true, members: 1 }]);
  await other.refused(404, 'not-found', 'GET', `/classes/${mine.code}`);
  assert.equal((await other.get('GET', '/board?span=all')).players, players - 1);
  // Signing in again begins from nothing.
  const back = await person('gone');
  const { standing, classes } = await back.get('GET', '/me');
  assert.deepEqual([standing.points, classes], [0, []]);
  assert.equal((await send(back, record)).standing.points, 90);
});

// -- signing in with a provider ---------------------------------------------------------------

/** What the stand-in was asked, and what it will say. */
const asked = [];
const say = { token: { access_token: 'let-me-in' }, account: {} };
const stand = createServer(async (request, answer) => {
  let body = '';
  for await (const part of request) body += part;
  asked.push({ path: request.url, method: request.method, form: Object.fromEntries(new URLSearchParams(body)), authorization: request.headers.authorization });
  answer.setHeader('Content-Type', 'application/json');
  answer.end(JSON.stringify(request.url.endsWith('/token') ? say.token : say.account));
});
await new Promise((done, fail) => stand.on('error', fail).listen(new URL(PROVIDER).port, '127.0.0.1', done));

const number = Number.parseInt(RUN, 16);
for (const [name, account, scope] of [['google', { sub: `g${number}` }, 'openid'], ['github', { id: number, login: 'someone', email: 'someone@example.com' }, null]]) {
  test(`signs in with ${name}`, async () => {
    const one = browser();
    made.push(one);
    const go = async () => {
      const { status, headers } = await one.ask('GET', `/auth/${name}/start?return=${encodeURIComponent(BACK)}`);
      assert.equal(status, 302);
      return { to: new URL(headers.get('Location')), line: headers.getSetCookie()[0] };
    };
    const comes = async (query) => (await one.ask('GET', `/auth/${name}/callback?${new URLSearchParams(query)}`)).headers.get('Location');
    Object.assign(say, { token: { access_token: 'let-me-in' }, account });

    const { to, line } = await go();
    assert.equal(to.origin + to.pathname, `${PROVIDER}/${name}/authorize`);
    assert.equal(to.searchParams.get('client_id'), `${name}-id`);
    assert.equal(to.searchParams.get('redirect_uri'), `${HTTP}/auth/${name}/callback`);
    assert.equal(to.searchParams.get('scope'), scope);
    assert.match(line, /^va_state=.*; HttpOnly; .*Max-Age=600/);
    const state = to.searchParams.get('state');

    // A state that is not the one given out: nothing is asked of the provider, and the right one is spent too.
    asked.length = 0;
    assert.equal(await comes({ code: 'c', state: '0'.repeat(64) }), `${BACK}#sign-in-failed`);
    assert.equal(asked.length, 0);
    assert.equal(one.jar.has('va_state'), false);
    // With no cookie, and any page allowed, there is nowhere to go back to.
    assert.equal(await comes({ code: 'c', state }), null);
    assert.deepEqual(await one.get('GET', '/me'), { signedIn: false });

    const right = (await go()).to.searchParams.get('state');
    asked.length = 0;
    assert.equal(await comes({ code: 'the-code', state: right }), `${BACK}#signed-in`);
    assert.deepEqual(asked[0], {
      path: `/${name}/token`, method: 'POST', authorization: undefined,
      form: { grant_type: 'authorization_code', client_id: `${name}-id`, client_secret: `${name}-secret`, code: 'the-code', redirect_uri: `${HTTP}/auth/${name}/callback` },
    });
    assert.deepEqual([asked[1].path, asked[1].authorization], [`/${name}/account`, 'Bearer let-me-in']);
    const { signedIn, handle } = await one.get('GET', '/me');
    assert.equal(signedIn, true);

    // The same account number is the same account.
    await one.get('POST', '/auth/signout');
    assert.equal(await comes({ code: 'c', state: (await go()).to.searchParams.get('state') }), `${BACK}#signed-in`);
    assert.equal((await one.get('GET', '/me')).handle, handle);
    await one.get('DELETE', '/me');

    // The reader said no, the code was not good, or the answer makes no sense.
    assert.equal(await comes({ error: 'access_denied', state: (await go()).to.searchParams.get('state') }), `${BACK}#sign-in-failed`);
    say.token = { error: 'bad_verification_code' };
    assert.equal(await comes({ code: 'c', state: (await go()).to.searchParams.get('state') }), `${BACK}#sign-in-failed`);
    Object.assign(say, { token: { access_token: 'let-me-in' }, account: { message: 'hello' } });
    assert.equal(await comes({ code: 'c', state: (await go()).to.searchParams.get('state') }), `${BACK}#sign-in-failed`);
    assert.deepEqual(await one.get('GET', '/me'), { signedIn: false });
  });
}

test('a state given out for one provider is no good for the other', async () => {
  const one = browser();
  const { headers } = await one.ask('GET', `/auth/google/start?return=${encodeURIComponent(BACK)}`);
  const state = new URL(headers.get('Location')).searchParams.get('state');
  assert.equal((await one.ask('GET', `/auth/github/callback?code=c&state=${state}`)).headers.get('Location'), `${BACK}#sign-in-failed`);
});

test('a copy set up for tests is still closed to anyone who does not reach it on this machine', async () => {
  // The address asked for is the one in the Host header, which fetch does not let one choose.
  const post = (host, path, body) => new Promise((done, fail) => {
    const { hostname, port } = new URL(HTTP);
    plainRequest({ hostname, port, path, method: 'POST', headers: { Host: host, Origin: ORIGIN } }, (answer) => { answer.resume(); done(answer.statusCode); }).on('error', fail).end(JSON.stringify(body));
  });
  assert.equal(await post(new URL(HTTP).host, '/dev/clock', { ahead: 0 }), 200);
  for (const [path, body] of [['/dev/clock', { ahead: DAY }], ['/auth/dev', { as: 'anyone' }]]) assert.equal(await post('live.visualalgorithms.org', path, body), 404, path);
  for (const bad of [{}, { ahead: 'x' }, { ahead: 0.5 }]) await browser().refused(400, 'bad-request', 'POST', '/dev/clock', bad);
});

test('as it is put up, with no secrets and for its own pages, it takes no made-up names and lets no other page in', async () => {
  const at = BARE;
  const state = mkdtempSync(join(tmpdir(), 'live-'));
  // DEV_PROVIDER alone does nothing, and GitHub has no secret, so it is not offered.
  const vars = { ALLOWED_ORIGINS: ORIGIN, DEV_PROVIDER: PROVIDER, ACCOUNT_PEPPER: 'test', GOOGLE_CLIENT_ID: 'g', GOOGLE_CLIENT_SECRET: 's', GITHUB_CLIENT_ID: 'h' };
  const halt = await serve(at, vars, ['--persist-to', state]);
  try {
    const one = browser(at);
    assert.deepEqual(await one.get('GET', '/accounts'), { providers: ['google'], dev: false });
    await one.refused(404, 'not-found', 'POST', '/auth/dev', { as: 'anyone' });
    // No one moves its clock, and with no key set there is no owner to be.
    await one.refused(404, 'not-found', 'POST', '/dev/clock', { ahead: DAY });
    for (const key of ['', 'undefined', ADMIN_KEY, null]) assert.deepEqual(await owner('hide', { handle: 'x' }, key, at), [404, { error: 'not-found' }]);
    await one.refused(404, 'not-found', 'GET', `/auth/github/start?return=${encodeURIComponent(BACK)}`);
    const { headers } = await one.ask('GET', `/auth/google/start?return=${encodeURIComponent(BACK)}`);
    assert.equal(new URL(headers.get('Location')).origin, 'https://accounts.google.com');
    for (const elsewhere of ['', 'nonsense', '/progress/', 'https://example.com/', `${ORIGIN}.example.com/`, `${ORIGIN}@example.com/`, 'javascript:alert(1)']) {
      await one.refused(400, 'bad-request', 'GET', `/auth/google/start?return=${encodeURIComponent(elsewhere)}`);
    }
    const lost = await browser(at).ask('GET', '/auth/google/callback?code=c&state=s');
    assert.equal(lost.headers.get('Location'), `${ORIGIN}/#sign-in-failed`);

    const elsewhere = { Origin: 'https://example.com' };
    const answer = await one.ask('POST', '/auth/signout', undefined, elsewhere);
    assert.deepEqual([answer.status, answer.said, answer.headers.get('Access-Control-Allow-Origin')], [403, { error: 'forbidden' }, null]);
    const before = await one.ask('OPTIONS', '/me', undefined, elsewhere);
    assert.deepEqual([before.status, before.headers.get('Access-Control-Allow-Origin')], [403, null]);
    assert.equal((await one.ask('GET', '/board?span=all', undefined, elsewhere)).headers.get('Access-Control-Allow-Origin'), null);
  } finally {
    halt();
    await new Promise((done) => setTimeout(done, 500));
    rmSync(state, { recursive: true, force: true });
  }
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
for (let k = 0; k < made.length; k += 20) await Promise.all(made.slice(k, k + 20).map((one) => one.ask('DELETE', '/me')));
stand.close();
stop();
console.log(failed ? `${failed} failed` : `all ${tests.length} passed`);
process.exit(failed ? 1 : 0);
