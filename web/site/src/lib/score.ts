// What progress is worth: when a topic counts as passed, the points each thing earns, levels and streaks.
//
// Pure functions over the record of lib/progress.ts, with nothing of the browser in them: the site uses
// them to show a reader where they stand, and the service (/live) uses the same ones to work out a
// signed-in reader's place on a leaderboard, so the two cannot disagree.
//
// Points come from four things, each with the moment it happened:
//   watched    a run followed to its end                                  10
//   passed     a sitting of at least five questions, four in five right   30
//   kept       coming back days later and still knowing it, up to four times a topic (the boxes of the reviews)   10 each
//   challenge  the five topics of a week's challenge all passed within that week (lib/challenge.ts)   50
// so a topic is worth 80 at most, a week 50 more, and nothing is earned twice.

import { ENOUGH, WEEK, climbs, type Progress, type Session } from './progress';

/** The share of right answers that passes a topic, in a sitting of at least ENOUGH questions. */
export const PASS = 0.8;
export const POINTS = { watched: 10, passed: 30, kept: 10, challenge: 50 } as const;
/** How many topics a week's challenge has. */
export const CHALLENGE = 5;
/** The most a topic can earn. */
export const MOST = POINTS.watched + POINTS.passed + 4 * POINTS.kept;

export type Kind = keyof typeof POINTS;

/** Something that earned points. `id` is a topic, or for a challenge the moment its week began, as text. */
export interface Gain {
  at: number;
  points: number;
  kind: Kind;
  id: string;
}

/** Whether one sitting passes its topic. */
export function passes(session: Session): boolean {
  return session.asked >= ENOUGH && session.right / session.asked >= PASS;
}

/** When a topic was first passed, or null. */
export function passedAt(sessions: Session[] | undefined): number | null {
  return sessions?.find(passes)?.at ?? null;
}

/** How near the best sitting came to passing: for "4 of 5 right" beside a topic not passed yet. */
export function best(sessions: Session[] | undefined): Session | null {
  let out: Session | null = null;
  for (const session of sessions ?? []) {
    const share = (s: Session) => (Math.min(s.asked, ENOUGH) / ENOUGH) * (s.right / s.asked);
    if (!out || share(session) > share(out)) out = session;
  }
  return out;
}

/**
 * Everything that earned points, in order of time. `known` says which topics exist (all of them, when it
 * is left out), and nothing after `until` counts: a clock set forward earns nothing.
 */
export function gains(progress: Progress, known: (id: string) => boolean = () => true, until = Infinity): Gain[] {
  const out: Gain[] = [];
  const add = (at: number, kind: Kind, id: string) => at <= until && out.push({ at, points: POINTS[kind], kind, id });
  for (const [id, mark] of Object.entries(progress.watched)) if (known(id) && !mark.gone) add(mark.at, 'watched', id);
  for (const [id, sessions] of Object.entries(progress.quizzes)) {
    if (!known(id)) continue;
    const passed = passedAt(sessions);
    if (passed === null) continue;
    add(passed, 'passed', id);
    // Coming back counts from the sitting that passed the topic on: what was tried before it earns nothing,
    // and passing on a second day is a pass, not a pass and a coming back at once.
    for (const at of climbs(sessions.filter((session) => session.at >= passed))) add(at, 'kept', id);
  }
  // A week's challenge counts if the record bears it out: enough topics that exist, each with a sitting
  // that passes inside that week. Which topics the week asked for is the page's business (lib/challenge.ts).
  for (const [week, at] of Object.entries(progress.challenges ?? {})) {
    const from = Number(week);
    if (weekStart(from) !== from || at < from || at >= from + WEEK) continue;
    const within = Object.entries(progress.quizzes).filter(([id, sessions]) => known(id) && sessions.some((session) => session.at >= from && session.at <= at && passes(session)));
    if (within.length >= CHALLENGE) add(at, 'challenge', week);
  }
  return out.sort((a, b) => a.at - b.at || a.id.localeCompare(b.id) || a.kind.localeCompare(b.kind));
}

/** The points of these gains, from a moment on when one is given. */
export function points(all: Gain[], from = -Infinity): number {
  return all.reduce((sum, gain) => sum + (gain.at >= from ? gain.points : 0), 0);
}

/** The topics passed, each with when. */
export function passed(progress: Progress, known: (id: string) => boolean = () => true): [string, number][] {
  return Object.entries(progress.quizzes).flatMap(([id, sessions]): [string, number][] => {
    const at = known(id) ? passedAt(sessions) : null;
    return at === null ? [] : [[id, at]];
  });
}

/** The start of the week a moment falls in: Monday at midnight, universal time, the same for every reader. */
export function weekStart(now: number): number {
  const day = Math.floor(now / 86_400_000);
  // 1 January 1970 was a Thursday.
  return (day - ((day + 3) % 7)) * 86_400_000;
}

/** The level points have reached, from 1, with the points it began at and the points the next begins at. */
export function level(total: number): { level: number; from: number; next: number } {
  const at = (n: number) => 25 * n * (n - 1);
  let n = Math.max(1, Math.floor((1 + Math.sqrt(1 + (4 * Math.max(0, total)) / 25)) / 2));
  while (at(n + 1) <= total) n += 1;
  while (n > 1 && at(n) > total) n -= 1;
  return { level: n, from: at(n), next: at(n + 1) };
}

/** The number of the calendar day a moment falls on where the reader is. */
export function localDay(at: number): number {
  const date = new Date(at);
  return Math.round(Date.UTC(date.getFullYear(), date.getMonth(), date.getDate()) / 86_400_000);
}

/** The days with something done on them (a topic watched, or a sitting of questions), each with when it began. */
export function activeDays(progress: Progress): Map<number, number> {
  const out = new Map<number, number>();
  const add = (at: number) => out.set(localDay(at), Math.min(at, out.get(localDay(at)) ?? Infinity));
  for (const mark of Object.values(progress.watched)) if (!mark.gone) add(mark.at);
  for (const sessions of Object.values(progress.quizzes)) for (const session of sessions) add(session.at);
  return out;
}

/**
 * Days in a row with something done on them (a topic watched, or a sitting of questions), counted where
 * the reader is. `days` is the run that reaches today, or yesterday while today is still open; `best` is
 * the longest there has been.
 */
export function streak(progress: Progress, now: number): { days: number; best: number; today: boolean } {
  const active = activeDays(progress);
  const today = localDay(now);
  let best = 0;
  let run = 0;
  let last = Number.NaN;
  for (const day of [...active.keys()].filter((day) => day <= today).sort((a, b) => a - b)) {
    run = day === last + 1 ? run + 1 : 1;
    best = Math.max(best, run);
    last = day;
  }
  const days = last === today || last === today - 1 ? run : 0;
  return { days, best, today: active.has(today) };
}

/** Where a reader stands, in one piece. */
export interface Standing {
  points: number;
  week: number;
  watched: number;
  passed: number;
  level: number;
}

export function standing(progress: Progress, now: number, known: (id: string) => boolean = () => true): Standing {
  const all = gains(progress, known, now + 5 * 60_000);
  const total = points(all);
  return {
    points: total,
    week: points(all, weekStart(now)),
    watched: all.filter((gain) => gain.kind === 'watched').length,
    passed: all.filter((gain) => gain.kind === 'passed').length,
    level: level(total).level,
  };
}
