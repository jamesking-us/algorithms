// What a reader has watched, and how they did at predicting the next step. All of it is kept in their
// browser, under one key: there are no accounts and nothing is sent anywhere.
//
// The first half is pure functions over a plain object; the second half, at the end, is the thin layer
// that reads and writes `localStorage`.

/** Where progress is kept. */
export const PROGRESS_KEY = 'algoviz.progress';

/** One sitting of "predict the next step" on one topic. */
export interface Session {
  /** When the sitting began, in milliseconds: also what tells one sitting from another. */
  at: number;
  right: number;
  asked: number;
}

/** When a topic was watched. `gone` is a mark the reader took back, kept so that a merge does not bring it back. */
export interface Mark {
  at: number;
  gone?: true;
}

export interface Progress {
  watched: Record<string, Mark>;
  quizzes: Record<string, Session[]>;
  /**
   * The weekly challenges finished: for the moment a week began (in milliseconds, as text), when its last
   * topic was passed. Left out while there is none. What a week's challenge is, and what finishing one is
   * worth, are in lib/challenge.ts and lib/score.ts.
   */
  challenges?: Record<string, number>;
}

const TOPIC = /^[a-z0-9-]+\/[a-z0-9-]+$/;
/** Far more sittings than anyone will have on one topic: a limit only so that a bad file cannot fill the browser. */
const MOST_SESSIONS = 500;
/** The last moment a Date can hold. */
const LAST_TIME = 8.64e15;
/** A week, in milliseconds. Weeks are counted in universal time, so every one is this long. */
export const WEEK = 7 * 86_400_000;
/** Twenty years of them: a limit only so that a bad file cannot fill the browser. */
const MOST_WEEKS = 1040;

export function empty(): Progress {
  return { watched: {}, quizzes: {} };
}

const isTime = (value: unknown): value is number => typeof value === 'number' && value > 0 && value <= LAST_TIME;
const isCount = (value: unknown): value is number => typeof value === 'number' && Number.isInteger(value) && value >= 0 && value < 1e6;
const entries = (value: unknown): [string, unknown][] =>
  value && typeof value === 'object' && !Array.isArray(value) ? Object.entries(value).filter(([id]) => TOPIC.test(id)) : [];

/** Progress made safe to use, whatever it was read from. Anything that is not what it should be is dropped. */
export function clean(value: unknown): Progress {
  const out = empty();
  if (!value || typeof value !== 'object') return out;
  const raw = value as { watched?: unknown; quizzes?: unknown };
  for (const [id, mark] of entries(raw.watched)) {
    const { at, gone } = (mark ?? {}) as Partial<Mark>;
    if (isTime(at)) out.watched[id] = gone === true ? { at, gone } : { at };
  }
  for (const [id, list] of entries(raw.quizzes)) {
    if (!Array.isArray(list)) continue;
    const sessions = list.flatMap((entry): Session[] => {
      const { at, right, asked } = (entry ?? {}) as Partial<Session>;
      return isTime(at) && isCount(right) && isCount(asked) && asked > 0 && right <= asked ? [{ at, right, asked }] : [];
    });
    if (sessions.length > 0) out.quizzes[id] = joined(sessions);
  }
  const weeks = (value as { challenges?: unknown }).challenges;
  if (weeks && typeof weeks === 'object' && !Array.isArray(weeks)) {
    const kept = Object.entries(weeks)
      .filter(([week, at]) => /^[1-9]\d{0,15}$/.test(week) && isTime(at) && at >= Number(week) && at < Number(week) + WEEK)
      .sort((a, b) => Number(a[0]) - Number(b[0]))
      .slice(-MOST_WEEKS) as [string, number][];
    if (kept.length > 0) out.challenges = Object.fromEntries(kept);
  }
  return out;
}

/** Sittings in order of time, each once: the fuller record of a sitting wins. */
function joined(sessions: Session[]): Session[] {
  const byTime = new Map<number, Session>();
  for (const session of sessions) {
    const held = byTime.get(session.at);
    if (!held || session.asked > held.asked || (session.asked === held.asked && session.right > held.right)) byTime.set(session.at, session);
  }
  return [...byTime.values()].sort((a, b) => a.at - b.at).slice(-MOST_SESSIONS);
}

/** Two records made into one, in either order: the later word on each topic wins, and every sitting is kept. */
export function merge(a: Progress, b: Progress): Progress {
  const out = empty();
  for (const id of new Set([...Object.keys(a.watched), ...Object.keys(b.watched)])) {
    const [one, two] = [a.watched[id], b.watched[id]];
    if (!one || !two) out.watched[id] = one ?? two;
    else out.watched[id] = one.at > two.at || (one.at === two.at && one.gone) ? one : two;
  }
  for (const id of new Set([...Object.keys(a.quizzes), ...Object.keys(b.quizzes)])) {
    out.quizzes[id] = joined([...(a.quizzes[id] ?? []), ...(b.quizzes[id] ?? [])]);
  }
  // A week finished on either device is finished, at the earlier of the two moments.
  const weeks = [...Object.entries(a.challenges ?? {}), ...Object.entries(b.challenges ?? {})].sort((x, y) => Number(x[0]) - Number(y[0]) || x[1] - y[1]);
  if (weeks.length > 0) {
    out.challenges = {};
    for (const [week, at] of weeks) out.challenges[week] ??= at;
  }
  return out;
}

// -- watched ---------------------------------------------------------------------------

/** When a topic was watched, or null. */
export function watchedAt(progress: Progress, id: string): number | null {
  const mark = progress.watched[id];
  return mark && !mark.gone ? mark.at : null;
}

/** Every watched topic with when, latest first. */
export function watchedTopics(progress: Progress): [string, number][] {
  return Object.entries(progress.watched)
    .flatMap(([id, mark]): [string, number][] => (mark.gone ? [] : [[id, mark.at]]))
    .sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1));
}

/** A topic marked as watched. The first date stands: seeing it again does not change it. */
export function mark(progress: Progress, id: string, at: number): Progress {
  if (watchedAt(progress, id) !== null) return progress;
  // Later than a mark taken back, even on a clock that has been set back since.
  return { ...progress, watched: { ...progress.watched, [id]: { at: Math.max(at, (progress.watched[id]?.at ?? 0) + 1) } } };
}

/** A topic marked as not watched. */
export function unmark(progress: Progress, id: string, at: number): Progress {
  const held = watchedAt(progress, id);
  if (held === null) return progress;
  return { ...progress, watched: { ...progress.watched, [id]: { at: Math.max(at, held), gone: true } } };
}

/**
 * Follows one topic's player and says when a run has been watched: the last step is on screen and more
 * than half of the steps were reached one at a time. Jumping to the end shows the last step alone.
 */
export class Watching {
  private readonly shown = new Map<string, { length: number; steps: Set<number> }>();
  private input = '';
  private step = -1;

  /** Take in where the player is now. True if its run has been watched to the end. */
  see({ input, step, length }: { input: string; step: number; length: number }): boolean {
    // A reader's own input or code is a run of theirs, not one of the topic's.
    if (length === 0 || input === 'custom') {
      this.input = '';
      return false;
    }
    const run = this.shown.get(input) ?? { length, steps: new Set<number>() };
    this.shown.set(input, run);
    // While a run of the reader's own is being put in, the player still gives the name of the one it replaces.
    if (run.length !== length) {
      this.input = '';
      return false;
    }
    if (input === this.input && step === this.step + 1) run.steps.add(step);
    this.input = input;
    this.step = step;
    return step === length && run.steps.size * 2 > length;
  }
}

// -- predicting the next step, and when to come back to it -----------------------------------

/** How many answers in one sitting make a session worth recording. */
export const ENOUGH = 5;
/** How long without an answer ends a sitting: a page left open overnight starts a new one in the morning. */
const BREAK = 60 * 60 * 1000;

/**
 * Counts one sitting's answers across every run of a topic. The player's own score starts again with each.
 * `done` says that a sitting has reached what it was for (it passes its topic, see lib/score.ts). A sitting
 * that has is never taken back below it: the answer that would do so begins the next one.
 */
export class Sitting {
  private session: Session = { at: 0, right: 0, asked: 0 };
  private last = 0;
  private before = { right: 0, asked: 0 };

  constructor(private readonly done: (session: Session) => boolean = () => false) {}

  /** Take in the player's score after an answer, and give the sitting as it now stands. */
  answer(score: { right: number; asked: number }, now: number): Session {
    if (score.asked <= this.before.asked) this.before = { right: 0, asked: 0 };
    if (this.session.asked === 0 || now - this.last > BREAK) this.session = { at: now, right: 0, asked: 0 };
    const [right, asked] = [score.right - this.before.right, score.asked - this.before.asked];
    const more = { at: this.session.at, right: this.session.right + right, asked: this.session.asked + asked };
    this.session = this.done(this.session) && !this.done(more) ? { at: now, right, asked } : more;
    this.before = { right: score.right, asked: score.asked };
    this.last = now;
    return this.session;
  }
}

/** A sitting written down, in place of what was written earlier in the same sitting. */
export function record(progress: Progress, id: string, session: Session): Progress {
  return { ...progress, quizzes: { ...progress.quizzes, [id]: joined([...(progress.quizzes[id] ?? []), session]) } };
}

/** The Leitner boxes: how many days until a topic in each is asked about again. */
export const BOXES = [1, 3, 7, 16, 35];
/** The share of right answers that moves a topic up a box, and the share under which it goes back to the first. */
const UP = 0.8;
const DOWN = 0.6;

export interface Review {
  /** Which box the topic is in, from 1. */
  box: number;
  /** The start of the day it comes back, in the reader's own time zone. */
  due: number;
  last: Session;
}

/** The start of the day `days` after the one `at` falls on. Counted on the calendar, where a day can have 23 hours. */
export function dayAfter(at: number, days = 0): number {
  const date = new Date(at);
  return new Date(date.getFullYear(), date.getMonth(), date.getDate() + days).getTime();
}

/**
 * When a topic comes back, from its sittings in order of time. The first sitting puts it in the first
 * box. After that a good one moves it up, a poor one sends it back to the first, and one between leaves
 * it. A topic goes up at most once a day: the point of the boxes is the time that passes between them.
 */
export function review(sessions: Session[]): Review | null {
  if (sessions.length === 0) return null;
  let box = 0;
  let placed = 0;
  for (const [k, { at, right, asked }] of sessions.entries()) {
    const share = right / asked;
    if (k === 0) placed = dayAfter(at);
    else if (share < DOWN) box = 0;
    else if (share >= UP && dayAfter(at) > placed) {
      box = Math.min(box + 1, BOXES.length - 1);
      placed = dayAfter(at);
    }
  }
  const last = sessions[sessions.length - 1];
  return { box: box + 1, due: dayAfter(last.at, BOXES[box]), last };
}

/**
 * The moments a topic reached a box it had not been in before, by the rules of `review`: what a reader
 * earns for coming back to a topic days later and still knowing it.
 */
export function climbs(sessions: Session[]): number[] {
  const out: number[] = [];
  let box = 0;
  let highest = 0;
  let placed = 0;
  for (const [k, { at, right, asked }] of sessions.entries()) {
    const share = right / asked;
    if (k === 0) placed = dayAfter(at);
    else if (share < DOWN) box = 0;
    else if (share >= UP && dayAfter(at) > placed) {
      box = Math.min(box + 1, BOXES.length - 1);
      placed = dayAfter(at);
      if (box > highest) {
        highest = box;
        out.push(at);
      }
    }
  }
  return out;
}

/** Every topic with a review ahead of it, the one due first at the front. */
export function reviews(progress: Progress): (Review & { id: string })[] {
  return Object.entries(progress.quizzes)
    .flatMap(([id, sessions]) => {
      const next = review(sessions);
      return next ? [{ id, ...next }] : [];
    })
    .sort((a, b) => a.due - b.due || (a.id < b.id ? -1 : 1));
}

/** The topics due at `now`. */
export function dueAt(progress: Progress, now: number): (Review & { id: string })[] {
  return reviews(progress).filter((entry) => entry.due <= now);
}

// -- dates in words --------------------------------------------------------------------------

/** "3 January", with the year when it is not this one. */
export function dayName(at: number, now: number): string {
  const sameYear = new Date(at).getFullYear() === new Date(now).getFullYear();
  return new Date(at).toLocaleDateString('en-GB', { day: 'numeric', month: 'long', ...(sameYear ? {} : { year: 'numeric' }) });
}

/** "today", "tomorrow" or "in 3 days, on 5 January". */
export function whenDue(due: number, now: number): string {
  // Rounded, since a day on which the clocks change is an hour short or long.
  const days = Math.round((due - dayAfter(now)) / 86_400_000);
  return days <= 0 ? 'today' : days === 1 ? 'tomorrow' : `in ${days} days, on ${dayName(due, now)}`;
}

// -- moving to another browser ---------------------------------------------------------------

export function exported(progress: Progress): string {
  return JSON.stringify({ site: 'Visual Algorithms', kind: 'progress', version: 1, ...progress }, null, 1);
}

/** The progress in a file, or null if it is not one of ours. */
export function imported(text: string): Progress | null {
  try {
    const parsed = JSON.parse(text) as { kind?: unknown } | null;
    return parsed?.kind === 'progress' ? clean(parsed) : null;
  } catch {
    return null;
  }
}

// -- the browser's storage ---------------------------------------------------------------------

/** What is kept in this browser. Empty if nothing is, or if it cannot be read. */
export function load(): Progress {
  try {
    return clean(JSON.parse(localStorage.getItem(PROGRESS_KEY) ?? 'null'));
  } catch {
    return empty();
  }
}

/**
 * Change what is kept. It is read again just before each change, never written from an older copy, so a
 * change made in another tab is not lost. Gives what is now kept, or null if the browser would not keep it.
 */
export function change(edit: (progress: Progress) => Progress): Progress | null {
  const before = load();
  const after = edit(before);
  if (after === before) return before;
  try {
    localStorage.setItem(PROGRESS_KEY, JSON.stringify(after));
    return after;
  } catch {
    return null;
  }
}

/** Forget everything. */
export function forget(): void {
  try {
    localStorage.removeItem(PROGRESS_KEY);
  } catch {
    // A browser that keeps nothing has nothing to forget.
  }
}

/** Call `then` whenever another tab changes what is kept, or this page comes back out of the browser's cache. */
export function onElsewhere(then: () => void): void {
  window.addEventListener('storage', (event) => (event.key === PROGRESS_KEY || event.key === null) && then());
  window.addEventListener('pageshow', (event) => event.persisted && then());
}
