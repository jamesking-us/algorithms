// The ledger: every account, its progress and its points, and the classes. ACCOUNTS.md says what it promises.
//
// It is one Durable Object, so everything here happens one thing at a time. None of the methods waits for
// anything between reading and writing, and so none of them can be interrupted half way by another.
//
// The worker (accounts.js) speaks HTTP and calls these methods. A reader is known here by the hash of the
// token in their cookie. A method answers with what the reader is to be told, or with { error: '<word>' }.

import { DurableObject } from 'cloudflare:workers';
import { clean, merge } from '../../web/site/src/lib/progress.ts';
import { standing, weekStart } from '../../web/site/src/lib/score.ts';
import { handle } from './handles.js';
import topics from './topics.json';

export const SESSION_MS = 60 * 24 * 60 * 60 * 1000;
/** The largest record kept, in bytes: the same as the largest body read, so a browser can always send back what it was given. */
export const LARGEST = 512 * 1024;
const DAY_MS = 24 * 60 * 60 * 1000;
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
    renamed_on INTEGER NOT NULL DEFAULT 0,
    renamed INTEGER NOT NULL DEFAULT 0
  );
  CREATE INDEX IF NOT EXISTS users_all ON users (points DESC, handle);
  CREATE INDEX IF NOT EXISTS users_week ON users (week_start, week DESC, handle);
  CREATE TABLE IF NOT EXISTS sessions (token TEXT PRIMARY KEY, user INTEGER NOT NULL, expires INTEGER NOT NULL) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS sessions_user ON sessions (user);
  CREATE INDEX IF NOT EXISTS sessions_expires ON sessions (expires);
  CREATE TABLE IF NOT EXISTS classes (code TEXT PRIMARY KEY, name TEXT NOT NULL, owner INTEGER NOT NULL, made INTEGER NOT NULL) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS classes_owner ON classes (owner);
  CREATE TABLE IF NOT EXISTS members (code TEXT NOT NULL, user INTEGER NOT NULL, joined INTEGER NOT NULL, PRIMARY KEY (code, user)) WITHOUT ROWID;
  CREATE INDEX IF NOT EXISTS members_user ON members (user);
  -- How many accounts have each number of points. Cloudflare charges for every row read, and a place on the
  -- board would otherwise be found by counting everyone above it, on every visit.
  CREATE TABLE IF NOT EXISTS tally (board INTEGER NOT NULL, points INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (board, points)) WITHOUT ROWID;
`;

export class Ledger extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(SCHEMA);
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
      `SELECT id, handle, since, points, week, week_start, watched, passed, level, renamed_on, renamed
       FROM users WHERE id = (SELECT user FROM sessions WHERE token = ? AND expires > ?)`,
      token, Date.now(),
    );
  }

  // -- signing in ---------------------------------------------------------------------------

  /** Start a session for an account, which is made if there is none yet. `before` is the session it takes the place of. */
  signIn(who, token, before) {
    const now = Date.now();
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
    return user.week_start === weekStart(Date.now()) ? user.week : 0;
  }

  place(user) {
    const week = this.weekOf(user);
    return {
      standing: { points: user.points, week, watched: user.watched, passed: user.passed, level: user.level },
      rank: { all: this.rank(ALL_TIME, user.points), week: week > 0 ? this.rank(weekStart(Date.now()), week) : null },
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

  save(token, sent) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    const { progress: kept } = this.first('SELECT progress FROM users WHERE id = ?', user.id);
    const progress = merge(clean(JSON.parse(kept)), clean(sent));
    const text = JSON.stringify(progress);
    // Topic ids are plain ASCII, so characters are bytes.
    if (text.length > LARGEST) return { error: 'too-large' };

    const now = Date.now();
    const start = weekStart(now);
    const score = standing(progress, now, known);
    const same = user.week_start === start && ['points', 'week', 'watched', 'passed', 'level'].every((part) => user[part] === score[part]);
    // Browsers send their record often and mostly with nothing new in it. Writing is what costs, so that writes nothing.
    if (text !== kept || !same) {
      this.ctx.storage.transactionSync(() => {
        this.sql.exec('DELETE FROM tally WHERE board <> ? AND board < ?', ALL_TIME, start);
        this.count(ALL_TIME, user.points, -1);
        this.count(ALL_TIME, score.points, 1);
        if (user.week_start === start) this.count(start, user.week, -1);
        this.count(start, score.week, 1);
        this.sql.exec(
          'UPDATE users SET progress = ?, points = ?, week = ?, week_start = ?, watched = ?, passed = ?, level = ? WHERE id = ?',
          text, score.points, score.week, start, score.watched, score.passed, score.level, user.id,
        );
      });
    }
    return { progress, ...this.place({ ...user, ...score, week_start: start }) };
  }

  rename(token) {
    const user = this.reader(token);
    if (!user) return { error: 'signed-out' };
    const today = Math.floor(Date.now() / DAY_MS);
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
      this.count(ALL_TIME, user.points, -1);
      if (user.week_start === weekStart(Date.now())) this.count(user.week_start, user.week, -1);
      this.sql.exec('DELETE FROM members WHERE user = ? OR code IN (SELECT code FROM classes WHERE owner = ?)', user.id, user.id);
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
    const start = weekStart(Date.now());
    const week = span === 'week';
    const rows = week
      ? this.all('SELECT id, handle, week AS points, passed, level FROM users WHERE week_start = ? AND week > 0 ORDER BY week DESC, handle LIMIT ?', start, TOP)
      : this.all('SELECT id, handle, points, passed, level FROM users WHERE points > 0 ORDER BY points DESC, handle LIMIT ?', TOP);
    const board = week ? start : ALL_TIME;
    const players = this.first('SELECT COALESCE(SUM(n), 0) AS n FROM tally WHERE board = ?', board).n;
    let you = null;
    if (user) {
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
    const start = weekStart(Date.now());
    const rows = this.all(
      `SELECT id, handle, passed, level, ${span === 'week' ? 'CASE WHEN week_start = ? THEN week ELSE 0 END' : 'points + 0 * ?'} AS points
       FROM members JOIN users ON users.id = members.user WHERE members.code = ? ORDER BY 5 DESC, handle`,
      start, code,
    );
    const top = this.ranked(rows, found.user);
    const { rank, points } = top.find((row) => row.you);
    return { span, weekStart: start, players: rows.length, top, you: { rank, points } };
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
    const now = Date.now();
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
      if (this.joined(user) >= CLASSES_JOINED || this.size(code) >= CLASS_SIZE) return { error: 'too-many' };
      this.sql.exec('INSERT INTO members (code, user, joined) VALUES (?, ?, ?)', code, user.id, Date.now());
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

  endClass(token, code) {
    const { error, owner } = this.findClass(token, code);
    if (error) return { error };
    if (!owner) return { error: 'forbidden' };
    this.ctx.storage.transactionSync(() => {
      this.sql.exec('DELETE FROM members WHERE code = ?', code);
      this.sql.exec('DELETE FROM classes WHERE code = ?', code);
    });
    return { deleted: true };
  }
}
