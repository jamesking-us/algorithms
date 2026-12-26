// The ledger: every account, its progress and its points, and the classes. ACCOUNTS.md says what it promises.
//
// It is one Durable Object, so everything here happens one thing at a time. None of the methods waits for
// anything between reading and writing, and so none of them can be interrupted half way by another.
//
// The worker (accounts.js) speaks HTTP and calls these methods. A reader is known here by the hash of the
// token in their cookie. A method answers with what the reader is to be told, or with { error: '<word>' }.

import { DurableObject } from 'cloudflare:workers';
import { clean, merge } from '../../web/site/src/lib/progress.ts';
import { gains, level, weekStart } from '../../web/site/src/lib/score.ts';
import { DAILY_POINTS, creditable, keyOf } from './credits.js';
import { handle } from './handles.js';
import topics from './topics.json';

export const SESSION_MS = 60 * 24 * 60 * 60 * 1000;
/** The largest record kept, in bytes: the same as the largest body read, so a browser can always send back what it was given. */
export const LARGEST = 512 * 1024;
const DAY_MS = 24 * 60 * 60 * 1000;
/** How far ahead of the service a reader's clock may be. What is dated later earns nothing yet. */
const AHEAD_MS = 5 * 60 * 1000;
/** Rows on the world board. */
const TOP = 50;
const HANDLES_A_DAY = 20;
const CLASSES_STARTED = 20;
const CLASSES_JOINED = 30;
const CLASS_SIZE = 500;
/** The letters and digits of lecture rooms: none that is easily taken for another. There are 32, so a byte picks one evenly. */
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';

const KNOWN = new Set(topics);
const known = (id) => KNOWN.has(id);

/** `tally` keeps the board of all time under this, and the board of a week under the moment the week began. */
const ALL_TIME = 0;

const SCHEMA = `
  CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    who TEXT NOT NULL UNIQUE,
    handle TEXT NOT NULL UNIQUE,
    since INTEGER NOT NULL,
    progress TEXT NOT NULL,
    points INTEGER NOT NULL DEFAULT 0,
    week INTEGER NOT NULL DEFAULT 0,
    week_start INTEGER NOT NULL DEFAULT 0,
    watched INTEGER NOT NULL DEFAULT 0,
    passed INTEGER NOT NULL DEFAULT 0,
    level INTEGER NOT NULL DEFAULT 1,
    -- Points in the record that are not credited yet, and how many gains the record held when that was worked out.
    waiting INTEGER NOT NULL DEFAULT 0,
    counted INTEGER NOT NULL DEFAULT 0,
    -- The day credits were last worked out, and the points credited on it.
    day INTEGER NOT NULL DEFAULT 0,
    day_points INTEGER NOT NULL DEFAULT 0,
    -- 1 when the site's owner has taken the account off the world boards.
    hidden INTEGER NOT NULL DEFAULT 0,
    renamed_on INTEGER NOT NULL DEFAULT 0,
    renamed INTEGER NOT NULL DEFAULT 0
  );
  CREATE INDEX IF NOT EXISTS users_all ON users (hidden, points DESC, handle);
  CREATE INDEX IF NOT EXISTS users_week ON users (hidden, week_start, week DESC, handle);
  -- What each account was credited with, once each, at the service's own time.
  CREATE TABLE IF NOT EXISTS credits (
    user INTEGER NOT NULL, kind TEXT NOT NULL, id TEXT NOT NULL, n INTEGER NOT NULL,
    points INTEGER NOT NULL, at INTEGER NOT NULL, PRIMARY KEY (user, kind, id, n)
  ) WITHOUT ROWID;
  CREATE TABLE IF NOT EXISTS sessions (token TEXT PRIMARY KEY, user INTEGER NOT NULL, expires INTEGER NOT NULL) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS sessions_user ON sessions (user);
  CREATE INDEX IF NOT EXISTS sessions_expires ON sessions (expires);
  CREATE TABLE IF NOT EXISTS classes (code TEXT PRIMARY KEY, name TEXT NOT NULL, owner INTEGER NOT NULL, made INTEGER NOT NULL) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS classes_owner ON classes (owner);
  CREATE TABLE IF NOT EXISTS members (code TEXT NOT NULL, user INTEGER NOT NULL, joined INTEGER NOT NULL, PRIMARY KEY (code, user)) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS members_user ON members (user);
  -- Who was taken out of a class by its owner, and so cannot join it again.
  CREATE TABLE IF NOT EXISTS removed (code TEXT NOT NULL, user INTEGER NOT NULL, PRIMARY KEY (code, user)) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS removed_user ON removed (user);
  -- How many accounts have each number of points, without the hidden ones. Cloudflare charges for every row read, and a place on the
  -- board would otherwise be found by counting everyone above it, on every visit.
  CREATE TABLE IF NOT EXISTS tally (board INTEGER NOT NULL, points INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (board, points)) WITHOUT ROWID;
`;

export class Ledger extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(SCHEMA);
    this.ahead = 0;
  }

  /** The service's clock. Only a test can have moved it. */
  now() {
    return Date.now() + this.ahead;
  }

  /** For tests, which cannot wait for days to pass. The worker lets nobody else near it, and neither does this. */
  setClock(ahead) {
    if (this.env.DEV_SIGNIN !== '1') return { error: 'not-found' };
    this.ahead = ahead;
    return { now: this.now() };
  }

  all(query, ...values) {
    return this.sql.exec(query, ...values).toArray();
  }

  first(query, ...values) {
    return this.all(query, ...values)[0] ?? null;
  }

  /** The account a session belongs to, without its record, which can be large. */
  reader(token) {
    if (!token) return null;
    return this.first(
      `SELECT id, handle, since, points, week, week_start, watched, passed, level, waiting, counted, day, day_points, hidden, renamed_on, renamed
       FROM users WHERE id = (SELECT user FROM sessions WHERE token = ? AND expires > ?)`,
      token, this.now(),
    );
  }

  // -- signing in ---------------------------------------------------------------------------

  /** Start a session for an account, which is made if there is none yet. `before` is the session it takes the place of. */
  signIn(who, token, before) {
    const now = this.now();
    this.ctx.storage.transactionSync(() => {
      let user = this.first('SELECT id FROM users WHERE who = ?', who);
      user ??= this.first('INSERT INTO users (who, handle, since, progress) VALUES (?, ?, ?, ?) RETURNING id', who, this.freeHandle(), now, JSON.stringify(clean(null)));
      this.sql.exec('DELETE FROM sessions WHERE expires <= ?', now);
      if (before) this.sql.exec('DELETE FROM sessions WHERE token = ?', before);
      this.sql.exec('INSERT INTO sessions (token, user, expires) VALUES (?, ?, ?)', token, user.id, now + SESSION_MS);
    });
  }

  signOut(token) {
    this.sql.exec('DELETE FROM sessions WHERE token = ?', token);
  }

  freeHandle() {
    for (;;) {
      const made = handle();
      if (!this.first('SELECT id FROM users WHERE handle = ?', made)) return made;
    }
  }

  // -- the reader's own account ---------------------------------------------------------------

  me(token) {
    const user = this.reader(token);
    if (!user) return { signedIn: false };
    const classes = this.all(
      `SELECT classes.code, name, owner, (SELECT COUNT(*) FROM members WHERE code = classes.code) AS members
       FROM members AS mine JOIN classes ON classes.code = mine.code WHERE mine.user = ? ORDER BY mine.joined, classes.code`,
      user.id,
    );
    return {
      signedIn: true,
      handle: user.handle,
      since: user.since,
      ...this.place(user),
      classes: classes.map(({ code, name, owner, members }) => ({ code, name, owner: owner === user.id, members })),
    };
  }

  /** Points of this week. What is stored may be of a week that is over. */
  weekOf(user) {
    return user.week_start === weekStart(this.now()) ? user.week : 0;
  }

  place(user) {
    const week = this.weekOf(user);
    return {
      standing: { points: user.points, week, watched: user.watched, passed: user.passed, level: user.level, waiting: user.waiting },
      rank: user.hidden ? { all: null, week: null } : { all: this.rank(ALL_TIME, user.points), week: week > 0 ? this.rank(weekStart(this.now()), week) : null },
    };
  }

  rank(board, points) {
    return 1 + this.first('SELECT COALESCE(SUM(n), 0) AS n FROM tally WHERE board = ? AND points > ?', board, points).n;
  }

  /** Put an account with these points on a board, or take it off. Someone with no points is on no board. */
  count(board, points, by) {
    if (points <= 0) return;
    this.sql.exec('INSERT INTO tally (board, points, n) VALUES (?1, ?2, ?3) ON CONFLICT (board, points) DO UPDATE SET n = n + ?3', board, points, by);
    this.sql.exec('DELETE FROM tally WHERE board = ? AND points = ? AND n <= 0', board, points);
  }

  /** Put an account on the world boards it belongs on, or take it off them. */
  countAll(user, by) {
    if (user.hidden) return;
    this.count(ALL_TIME, user.points, by);
    // What is stored may be of a week that is over, whose board is gone.
    if (user.week_start === weekStart(this.now())) this.count(user.week_start, user.week, by);
  }

  /** Keep what a browser sent, together with what was kept, and credit what is new in it. */
  save(token, sent) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    const { progress: kept } = this.first('SELECT progress FROM users WHERE id = ?', user.id);
    const progress = merge(clean(JSON.parse(kept)), clean(sent));
    const text = JSON.stringify(progress);
    // Topic ids are plain ASCII, so characters are bytes.
    if (text.length > LARGEST) return { error: 'too-large' };

    const now = this.now();
    const today = Math.floor(now / DAY_MS);
    // A week's challenge is credited in its own week or the one after. A record that claims weeks long past
    // is not paid for them: the weeks of the record are the browser's word, and this clock is not.
    const all = gains(progress, known, now + AHEAD_MS).filter((gain) => gain.kind !== 'challenge' || Number(gain.id) >= weekStart(now) - 7 * DAY_MS);
    // Browsers send their record often and mostly with nothing new in it. Then nothing is read of the credits
    // and nothing is written, since both cost. What waits is looked at again once a day has passed.
    if (text === kept && all.length === user.counted && (user.waiting === 0 || user.day === today)) return { progress, ...this.place(user) };

    const before = new Set(this.all('SELECT kind, id, n FROM credits WHERE user = ?', user.id).map(keyOf));
    const spent = user.day === today ? user.day_points : 0;
    const { credited, waiting } = creditable(all, (key) => before.has(key), DAILY_POINTS - spent);
    const earned = credited.reduce((sum, gain) => sum + gain.points, 0);
    const ofKind = (kind) => credited.filter((gain) => gain.kind === kind).length;
    const start = weekStart(now);
    const points = user.points + earned;
    const after = {
      ...user,
      points,
      week: this.weekOf(user) + earned,
      week_start: start,
      watched: user.watched + ofKind('watched'),
      passed: user.passed + ofKind('passed'),
      level: level(points).level,
      waiting,
      counted: all.length,
      day: today,
      day_points: spent + earned,
    };
    this.ctx.storage.transactionSync(() => {
      this.sql.exec('DELETE FROM tally WHERE board <> ? AND board < ?', ALL_TIME, start);
      for (const { kind, id, n, points } of credited) {
        this.sql.exec('INSERT INTO credits (user, kind, id, n, points, at) VALUES (?, ?, ?, ?, ?, ?)', user.id, kind, id, n, points, now);
      }
      this.countAll(user, -1);
      this.countAll(after, 1);
      this.sql.exec(
        `UPDATE users SET progress = ?, points = ?, week = ?, week_start = ?, watched = ?, passed = ?, level = ?,
         waiting = ?, counted = ?, day = ?, day_points = ? WHERE id = ?`,
        text, points, after.week, start, after.watched, after.passed, after.level, waiting, after.counted, today, after.day_points, user.id,
      );
    });
    return { progress, ...this.place(after) };
  }

  rename(token) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    const today = Math.floor(this.now() / DAY_MS);
    const before = user.renamed_on === today ? user.renamed : 0;
    if (before >= HANDLES_A_DAY) return { error: 'too-many' };
    const made = this.freeHandle();
    this.sql.exec('UPDATE users SET handle = ?, renamed_on = ?, renamed = ? WHERE id = ?', made, today, before + 1, user.id);
    return { handle: made };
  }

  /** Forget an account and everything that was only there because of it. */
  forget(token) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    this.ctx.storage.transactionSync(() => {
      this.countAll(user, -1);
      this.sql.exec('DELETE FROM credits WHERE user = ?', user.id);
      for (const table of ['members', 'removed']) {
        this.sql.exec(`DELETE FROM ${table} WHERE user = ? OR code IN (SELECT code FROM classes WHERE owner = ?)`, user.id, user.id);
      }
      this.sql.exec('DELETE FROM classes WHERE owner = ?', user.id);
      this.sql.exec('DELETE FROM sessions WHERE user = ?', user.id);
      this.sql.exec('DELETE FROM users WHERE id = ?', user.id);
    });
    return { signedIn: false };
  }

  // -- leaderboards ---------------------------------------------------------------------------

  /** Rows from the most points to the fewest, each with its place. Equal points share one, and the next is as far down as it stands. */
  ranked(rows, reader) {
    let rank = 0;
    return rows.map(({ id, handle, points, passed, level }, k) => {
      if (k === 0 || points < rows[k - 1].points) rank = k + 1;
      return { rank, handle, points, passed, level, ...(id === reader?.id ? { you: true } : {}) };
    });
  }

  board(token, span) {
    const user = this.reader(token);
    const start = weekStart(this.now());
    const week = span === 'week';
    const rows = week
      ? this.all('SELECT id, handle, week AS points, passed, level FROM users WHERE hidden = 0 AND week_start = ? AND week > 0 ORDER BY week DESC, handle LIMIT ?', start, TOP)
      : this.all('SELECT id, handle, points, passed, level FROM users WHERE hidden = 0 AND points > 0 ORDER BY points DESC, handle LIMIT ?', TOP);
    const board = week ? start : ALL_TIME;
    const players = this.first('SELECT COALESCE(SUM(n), 0) AS n FROM tally WHERE board = ?', board).n;
    let you = null;
    if (user && !user.hidden) {
      const points = week ? this.weekOf(user) : user.points;
      // Someone with no points this week has no place on the week's board, as in `rank.week`.
      if (!week || points > 0) you = { rank: this.rank(board, points), points };
    }
    return { span, weekStart: start, players, top: this.ranked(rows, user), you };
  }

  classBoard(token, code, span) {
    const found = this.findClass(token, code);
    if (found.error) return found;
    if (!found.member) return { error: 'forbidden' };
    const start = weekStart(this.now());
    const rows = this.all(
      `SELECT id, handle, passed, level, ${span === 'week' ? 'CASE WHEN week_start = ? THEN week ELSE 0 END' : 'points + 0 * ?'} AS points
       FROM members JOIN users ON users.id = members.user WHERE members.code = ? ORDER BY 5 DESC, handle`,
      start, code,
    );
    const top = this.ranked(rows, found.user);
    const { rank, points } = top.find((row) => row.you);
    return { span, weekStart: start, players: rows.length, top, you: { rank, points } };
  }

  /** Take an account off the world boards, or put it back. For the site's owner. */
  hide(handle, hidden) {
    const user = this.first('SELECT id, points, week, week_start, hidden FROM users WHERE handle = ?', handle);
    if (!user) return { error: 'not-found' };
    this.ctx.storage.transactionSync(() => {
      this.countAll(user, -1);
      this.countAll({ ...user, hidden }, 1);
      this.sql.exec('UPDATE users SET hidden = ? WHERE id = ?', hidden ? 1 : 0, user.id);
    });
    return { hidden };
  }

  // -- classes --------------------------------------------------------------------------------

  /** The reader and the class they gave the code of, or what is wrong. */
  findClass(token, code) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    const group = this.first('SELECT code, name, owner FROM classes WHERE code = ?', code);
    if (!group) return { error: 'not-found' };
    const member = this.first('SELECT user FROM members WHERE code = ? AND user = ?', code, user.id) !== null;
    return { user, group, member, owner: group.owner === user.id };
  }

  size(code) {
    return this.first('SELECT COUNT(*) AS n FROM members WHERE code = ?', code).n;
  }

  joined(user) {
    return this.first('SELECT COUNT(*) AS n FROM members WHERE user = ?', user.id).n;
  }

  startClass(token, name) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    if (this.first('SELECT COUNT(*) AS n FROM classes WHERE owner = ?', user.id).n >= CLASSES_STARTED) return { error: 'too-many' };
    if (this.joined(user) >= CLASSES_JOINED) return { error: 'too-many' };
    let code;
    do {
      code = Array.from(crypto.getRandomValues(new Uint8Array(6)), (byte) => ALPHABET[byte % ALPHABET.length]).join('');
    } while (this.first('SELECT code FROM classes WHERE code = ?', code));
    const now = this.now();
    this.ctx.storage.transactionSync(() => {
      this.sql.exec('INSERT INTO classes (code, name, owner, made) VALUES (?, ?, ?, ?)', code, name, user.id, now);
      this.sql.exec('INSERT INTO members (code, user, joined) VALUES (?, ?, ?)', code, user.id, now);
    });
    return { code, name };
  }

  lookUp(token, code) {
    const { error, group, member, owner } = this.findClass(token, code);
    return error ? { error } : { code, name: group.name, members: this.size(code), member, owner };
  }

  join(token, code) {
    const { error, user, group, member } = this.findClass(token, code);
    if (error) return { error };
    if (!member) {
      if (this.first('SELECT user FROM removed WHERE code = ? AND user = ?', code, user.id)) return { error: 'forbidden' };
      if (this.joined(user) >= CLASSES_JOINED || this.size(code) >= CLASS_SIZE) return { error: 'too-many' };
      this.sql.exec('INSERT INTO members (code, user, joined) VALUES (?, ?, ?)', code, user.id, this.now());
    }
    return { code, name: group.name };
  }

  leave(token, code) {
    const { error, user, owner } = this.findClass(token, code);
    if (error) return { error };
    if (owner) return { error: 'forbidden' };
    this.sql.exec('DELETE FROM members WHERE code = ? AND user = ?', code, user.id);
    return { left: true };
  }

  /** Take a member out of a class for good. */
  remove(token, code, handle) {
    const { error, user, owner } = this.findClass(token, code);
    if (error) return { error };
    if (!owner) return { error: 'forbidden' };
    const member = this.first('SELECT id FROM users JOIN members ON members.user = users.id WHERE handle = ? AND code = ?', handle, code);
    if (!member) return { error: 'not-found' };
    if (member.id === user.id) return { error: 'bad-request' };
    this.ctx.storage.transactionSync(() => {
      this.sql.exec('DELETE FROM members WHERE code = ? AND user = ?', code, member.id);
      this.sql.exec('INSERT INTO removed (code, user) VALUES (?, ?)', code, member.id);
    });
    return { removed: true };
  }

  endClass(token, code) {
    const { error, owner } = this.findClass(token, code);
    if (error) return { error };
    if (!owner) return { error: 'forbidden' };
    this.ctx.storage.transactionSync(() => {
      this.sql.exec('DELETE FROM members WHERE code = ?', code);
      this.sql.exec('DELETE FROM removed WHERE code = ?', code);
      this.sql.exec('DELETE FROM classes WHERE code = ?', code);
    });
    return { deleted: true };
  }
}
