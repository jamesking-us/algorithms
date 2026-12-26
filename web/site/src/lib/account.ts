// An account: the same progress on every device, and a place on a leaderboard. The site works without
// one. The account lives in the service (see /live/ACCOUNTS.md in the repository); this is what the
// pages share: asking the service, checking what it answers, and keeping the browser's record and the
// account's in step.
//
// Nothing here trusts the other end: every answer is checked to be what it should be before a page acts
// on it or shows it. The session is a cookie the page cannot read. What the page remembers for itself
// is only the handle it was last told, so that it knows to keep in step without asking on every page.

import { service } from './live';
import { PROGRESS_KEY, change, clean, load, merge, type Progress } from './progress';
import type { Standing as Earned } from './score';

/**
 * Where an account stands with the service. The service counts a point when it first sees it, by its own
 * clock, and no more than so many a day: `waiting` is what the record holds that is not counted yet.
 */
export interface Standing extends Earned {
  waiting: number;
}

export const PROVIDERS = ['google', 'github'] as const;
export type Provider = (typeof PROVIDERS)[number];
export const PROVIDER_NAMES: Record<Provider, string> = { google: 'Google', github: 'GitHub' };

export type Span = 'week' | 'all';

export interface Rank {
  all: number | null;
  week: number | null;
}

/** A class: a private board, joined with a code. */
export interface Klass {
  code: string;
  name: string;
  owner: boolean;
  members: number;
}

export interface Me {
  handle: string;
  since: number;
  standing: Standing;
  rank: Rank;
  classes: Klass[];
}

export interface Row {
  rank: number;
  handle: string;
  points: number;
  passed: number;
  level: number;
  you: boolean;
}

export interface Board {
  span: Span;
  weekStart: number;
  players: number;
  top: Row[];
  you: { rank: number; points: number } | null;
}

// -- checking what the service says ----------------------------------------------------------------

const CODE = /^[A-HJ-NP-Z2-9]{6}$/;
/** Handles are made by the service from words and a number: letters, digits and single spaces, nothing else. */
const HANDLE = /^[A-Za-z0-9]+(?: [A-Za-z0-9]+){0,4}$/;
const count = (value: unknown, most = 1e9): value is number => typeof value === 'number' && Number.isInteger(value) && value >= 0 && value <= most;
const record = (value: unknown): Record<string, unknown> => (value && typeof value === 'object' && !Array.isArray(value) ? (value as Record<string, unknown>) : {});
const handle = (value: unknown): string | null => (typeof value === 'string' && value.length <= 40 && HANDLE.test(value) ? value : null);
const rank = (value: unknown): number | null => (count(value) && value >= 1 ? value : null);
/** A class's name is typed by whoever started it. It is only ever shown as text, and cut to a line. */
const name = (value: unknown): string | null => {
  if (typeof value !== 'string') return null;
  const tidy = value.replace(/[\u0000-\u001f\u007f\u2028\u2029]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 60);
  return tidy === '' ? null : tidy;
};

export function cleanStanding(value: unknown): Standing | null {
  const { points, week, watched, passed, level, waiting } = record(value);
  return count(points) && count(week) && count(watched) && count(passed) && count(level) && level >= 1 && week <= points
    ? { points, week, watched, passed, level, waiting: count(waiting) ? waiting : 0 }
    : null;
}

export function cleanRank(value: unknown): Rank {
  const { all, week } = record(value);
  return { all: rank(all), week: rank(week) };
}

export function cleanClass(value: unknown): Klass | null {
  const { code, name: called, owner, members } = record(value);
  const tidy = name(called);
  return typeof code === 'string' && CODE.test(code) && tidy !== null ? { code, name: tidy, owner: owner === true, members: count(members) ? members : 0 } : null;
}

/** The account as the service describes it, or null when it says nobody is signed in (or says anything else). */
export function cleanMe(value: unknown): Me | null {
  const raw = record(value);
  const [called, standing] = [handle(raw.handle), cleanStanding(raw.standing)];
  if (raw.signedIn !== true || called === null || standing === null) return null;
  const classes = Array.isArray(raw.classes) ? raw.classes.flatMap((entry) => cleanClass(entry) ?? []).slice(0, 60) : [];
  return { handle: called, since: count(raw.since, 8.64e15) ? raw.since : 0, standing, rank: cleanRank(raw.rank), classes };
}

export function cleanBoard(value: unknown, most = 500): Board | null {
  const raw = record(value);
  if ((raw.span !== 'week' && raw.span !== 'all') || !Array.isArray(raw.top)) return null;
  const top = raw.top.slice(0, most).flatMap((entry): Row[] => {
    const row = record(entry);
    const [place, called] = [rank(row.rank), handle(row.handle)];
    return place !== null && called !== null && count(row.points) && count(row.passed) && count(row.level)
      ? [{ rank: place, handle: called, points: row.points, passed: row.passed, level: Math.max(1, row.level), you: row.you === true }]
      : [];
  });
  const you = record(raw.you);
  const yours = rank(you.rank);
  return {
    span: raw.span,
    weekStart: count(raw.weekStart, 8.64e15) ? raw.weekStart : 0,
    players: count(raw.players) ? raw.players : top.length,
    top,
    you: yours !== null && count(you.points) ? { rank: yours, points: you.points } : null,
  };
}

/** The ways of signing in the service has been given, of the ones this site knows. */
export function cleanWays(value: unknown): { providers: Provider[]; dev: boolean } {
  const raw = record(value);
  const listed = Array.isArray(raw.providers) ? raw.providers : [];
  return { providers: PROVIDERS.filter((provider) => listed.includes(provider)), dev: raw.dev === true };
}

/** A code as someone typed it: any case, with or without a space. Null if it is not one. */
export function readClassCode(typed: string): string | null {
  const code = typed.toUpperCase().replace(/[^A-Z0-9]/g, '');
  return CODE.test(code) ? code : null;
}

/** Where the code of a link is kept while its reader is away signing in. */
export const INVITE_KEY = 'algoviz.join';

/**
 * The code of a class board this reader was sent, in a link that ends #join=ABCDEF. Signing in is a visit
 * to another site and back, and the address that comes back has lost its end: so the code is kept for the
 * tab, until `forgetInvite`.
 */
export function invite(hash: string, kept: Pick<Storage, 'getItem' | 'setItem'> | null): string | null {
  const given = readClassCode(/^#join=(.+)$/.exec(hash)?.[1] ?? '');
  try {
    if (given) kept?.setItem(INVITE_KEY, given);
    return given ?? readClassCode(kept?.getItem(INVITE_KEY) ?? '');
  } catch {
    return given;
  }
}

export function forgetInvite(kept: Pick<Storage, 'removeItem'> | null): void {
  try {
    kept?.removeItem(INVITE_KEY);
  } catch {
    // Storage that refuses has nothing to forget.
  }
}

/** "1st", "2nd", "23rd". */
export function place(n: number): string {
  const tens = n % 100;
  const suffix = tens >= 11 && tens <= 13 ? 'th' : ['th', 'st', 'nd', 'rd'][n % 10] ?? 'th';
  return `${n.toLocaleString('en')}${suffix}`;
}

// -- asking the service ------------------------------------------------------------------------------

/** What came back: the status, and the JSON if there was any. Status 0 is no answer at all. */
interface Answer {
  status: number;
  data: unknown;
}

async function ask(path: string, method = 'GET', body?: unknown): Promise<Answer> {
  try {
    const response = await fetch(`${service()}${path}`, {
      method,
      credentials: 'include',
      cache: 'no-store',
      signal: AbortSignal.timeout(12000),
      ...(body === undefined ? {} : { headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) }),
    });
    return { status: response.status, data: await response.json().catch(() => null) };
  } catch {
    return { status: 0, data: null };
  }
}

/** Why something asked of the service did not happen, in words for the page. */
export function trouble(status: number): string {
  if (status === 0) return 'The service did not answer. Your progress is still kept in this browser; try again in a while.';
  if (status === 401) return 'You are signed out. Sign in again to carry on.';
  if (status === 403) return 'That is not open to this account.';
  if (status === 404) return 'There is nothing with that code.';
  if (status === 429) return 'That is the most the service allows for now.';
  return 'The service could not do that.';
}

let asked: Promise<{ providers: Provider[]; dev: boolean }> | null = null;
/** The ways of signing in, asked once for a page. None when the service has no accounts, or is not there. */
export function ways(): Promise<{ providers: Provider[]; dev: boolean }> {
  asked ??= ask('/accounts').then(({ status, data }) => (status === 200 ? cleanWays(data) : { providers: [], dev: false }));
  return asked;
}

/** Where to send the browser to sign in. It comes back to `back`, with `#signed-in` or `#sign-in-failed` added. */
export function signInAddress(provider: Provider, back: string): string {
  return `${service()}/auth/${provider}/start?return=${encodeURIComponent(back.split('#')[0])}`;
}

export type Who = { state: 'in'; me: Me } | { state: 'out' } | { state: 'down'; status: number };

export async function whoAmI(): Promise<Who> {
  const { status, data } = await ask('/me');
  if (status !== 200) return { state: 'down', status };
  const me = cleanMe(data);
  if (me) remember(me.handle);
  else forgetLocal();
  return me ? { state: 'in', me } : { state: 'out' };
}

export async function signOut(): Promise<boolean> {
  const { status } = await ask('/auth/signout', 'POST', {});
  if (status === 200 || status === 401) forgetLocal();
  return status === 200 || status === 401;
}

/** Signs in as a made-up account, on a service started for tests on this machine. */
export async function signInForTest(as: string): Promise<boolean> {
  return (await ask('/auth/dev', 'POST', { as })).status === 200;
}

/** Deletes the account and all the service keeps of it. What this browser keeps stays. */
export async function deleteAccount(): Promise<number> {
  const { status } = await ask('/me', 'DELETE');
  if (status === 200) forgetLocal();
  return status;
}

export async function newHandle(): Promise<{ handle: string } | { status: number }> {
  const { status, data } = await ask('/me/handle', 'POST', {});
  const called = status === 200 ? handle(record(data).handle) : null;
  if (called === null) return { status: status === 200 ? 500 : status };
  remember(called);
  return { handle: called };
}

export async function board(span: Span, code?: string): Promise<Board | { status: number }> {
  const { status, data } = await ask(`${code ? `/classes/${code}` : ''}/board?span=${span}`);
  const clean = status === 200 ? cleanBoard(data) : null;
  return clean ?? { status: status === 200 ? 500 : status };
}

async function classCall(path: string, method: string, body?: unknown): Promise<Klass | { status: number }> {
  const { status, data } = await ask(path, method, body);
  // The answers to starting, joining and looking up name the class; who owns it and how many are in it follow from /me.
  const raw = record(data);
  const clean = status === 200 ? cleanClass({ owner: false, members: 0, ...raw }) : null;
  return clean ?? { status: status === 200 ? 500 : status };
}

export const startClass = (called: string) => classCall('/classes', 'POST', { name: called });
export const lookUpClass = (code: string) => classCall(`/classes/${code}`, 'GET');
export const joinClass = (code: string) => classCall(`/classes/${code}/join`, 'POST', {});
export const leaveClass = async (code: string): Promise<number> => (await ask(`/classes/${code}/leave`, 'POST', {})).status;
export const endClass = async (code: string): Promise<number> => (await ask(`/classes/${code}`, 'DELETE')).status;
/** For the one who started a class: take a member out of it, for good. */
export const removeMember = async (code: string, called: string): Promise<number> => (await ask(`/classes/${code}/remove`, 'POST', { handle: called })).status;

// -- what this browser remembers, and keeping in step ------------------------------------------------

/** Under this key: the handle last heard, when the record was last sent, and what was sent. */
export const ACCOUNT_KEY = 'algoviz.account';

interface Note {
  handle: string;
  at: number;
  sent: string;
}

function note(): Note | null {
  try {
    const raw = record(JSON.parse(localStorage.getItem(ACCOUNT_KEY) ?? 'null'));
    const called = handle(raw.handle);
    return called === null ? null : { handle: called, at: count(raw.at, 8.64e15) ? raw.at : 0, sent: typeof raw.sent === 'string' ? raw.sent : '' };
  } catch {
    return null;
  }
}

function keep(next: Note): void {
  try {
    localStorage.setItem(ACCOUNT_KEY, JSON.stringify(next));
  } catch { /* a browser that keeps nothing asks again on the next page */ }
}

/** Where a reader's progress is, in words for a page to say. */
export const whereKept = (): string => (remembered() === null ? 'Kept in this browser only.' : 'Kept in this browser and in your account.');

/** The handle this browser was last told it is signed in as, or null. The service has the last word. */
export function remembered(): string | null {
  return note()?.handle ?? null;
}

export function remember(called: string): void {
  const before = note();
  keep({ handle: called, at: before?.at ?? 0, sent: before?.sent ?? '' });
}

export function forgetLocal(): void {
  try {
    localStorage.removeItem(ACCOUNT_KEY);
  } catch { /* nothing was kept */ }
}

const kept = (): string => {
  try {
    return localStorage.getItem(PROGRESS_KEY) ?? '';
  } catch {
    return '';
  }
};

export interface Synced {
  progress: Progress;
  standing: Standing;
  rank: Rank;
}

/**
 * Send this browser's record and keep what comes back: the two made into one. Gives what the service
 * says of the reader's standing, or the status when it would not (401: signed out).
 */
export async function sync(): Promise<Synced | { status: number }> {
  const sent = kept();
  const { status, data } = await ask('/me/progress', 'PUT', load());
  if (status === 401) forgetLocal();
  const raw = record(data);
  const standing = status === 200 ? cleanStanding(raw.standing) : null;
  if (standing === null) return { status: status === 200 ? 500 : status };
  const theirs = clean(raw.progress);
  // Something done here while the request was away has not been sent: it is, the next time round.
  const meanwhile = kept() !== sent;
  // Merged with what is kept now, not with what was sent, so that it is not lost either.
  const now = change((mine) => {
    const both = merge(mine, theirs);
    return JSON.stringify(both) === JSON.stringify(mine) ? mine : both;
  });
  const before = note();
  if (before) keep({ ...before, at: Date.now(), sent: meanwhile || now === null ? '' : kept() });
  return { progress: now ?? theirs, standing, rank: cleanRank(raw.rank) };
}

/** How long a page waits after the last change before sending it, and how often it sends with no change at all. */
const SETTLE_MS = 4000;
const STALE_MS = 10 * 60 * 1000;
const RETRY_MS = 60 * 1000;

/**
 * On any page: if this browser is signed in, keep the account in step. The record is sent when the page
 * opens with something new or after a while, a few seconds after each change, and when the page is put
 * away. Does nothing for a reader with no account. `then` hears each time the two were brought in step.
 */
export function keepInStep(then: (synced: Synced) => void = () => {}): void {
  if (remembered() === null) return;
  let timer = 0;
  let busy = false;
  /** The record as it was when the wait to send it began: a record still changing starts the wait again. */
  let waitingFor: string | null = null;
  /** After a try that failed, the next is not made at once: a service that is down is not asked every few seconds. */
  let notBefore = 0;
  const due = () => {
    const last = note();
    return last !== null && (kept() !== last.sent || Date.now() - last.at > STALE_MS);
  };
  const go = async () => {
    waitingFor = null;
    if (busy || remembered() === null) return;
    busy = true;
    const result = await sync();
    busy = false;
    if ('standing' in result) then(result);
    else notBefore = Date.now() + RETRY_MS;
  };
  if (due()) void go();
  // The record changes through lib/progress.ts in this tab, and through other tabs.
  window.setInterval(() => {
    if (busy || !due() || Date.now() < notBefore) return;
    const now = kept();
    if (now === waitingFor) return;
    waitingFor = now;
    window.clearTimeout(timer);
    timer = window.setTimeout(() => void go(), SETTLE_MS);
  }, 2000);
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'hidden' && due()) void go();
  });
}
