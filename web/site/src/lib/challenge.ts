// The weekly challenge: five topics from one module, the same for every reader, to pass before the week
// is out. A week runs from Monday at midnight, universal time, as the leaderboards' week does.
//
// The site is built now and then, so the weeks are a list that comes round again (`schedule`): the page
// works out the number of its week (`weekNumber`), counts it round the list (`turn` of lib/today.ts) and
// fetches that week's small file. When a reader has passed all five inside the week, that is written
// into their record (`settle`); what it is worth is in lib/score.ts.
//
// Pure functions, with nothing of the browser in them.

import { WEEK, type Progress } from './progress';
import { CHALLENGE, passes, weekStart } from './score';
import { rotation } from './today';

export interface ChallengeTopic {
  id: string;
  title: string;
  summary: string;
}

/** One week's challenge, as the page fetches it. */
export interface Challenge {
  module: { id: string; name: string };
  topics: ChallengeTopic[];
}

interface Listed {
  id: string;
  name: string;
  topics: ChallengeTopic[];
}

/**
 * The weeks, in order, until they come round again. Each takes the next five topics of one module, and
 * the modules take turns, so two weeks running are never on the same subject. Both orders look shuffled
 * and depend on the ids alone. A module with fewer than five topics has no week.
 */
export function schedule(modules: readonly Listed[], size = CHALLENGE): Challenge[] {
  const turns = rotation(modules.filter((module) => module.topics.length >= size)).map((module) => ({ ...module, topics: rotation(module.topics) }));
  const rounds = Math.max(0, ...turns.map((module) => Math.ceil(module.topics.length / size)));
  return Array.from({ length: rounds }, (_, round) =>
    turns.map(({ id, name, topics }): Challenge => ({
      module: { id, name },
      // Round the module's list, so that the last few of a module are joined by its first.
      topics: Array.from({ length: size }, (_, k) => topics[(round * size + k) % topics.length]),
    })),
  ).flat();
}

/** The number of the week a moment falls in: one more each Monday at midnight, universal time. */
export function weekNumber(at: number): number {
  // Monday 5 January 1970 began week 0.
  return Math.round((weekStart(at) - 4 * 86_400_000) / WEEK);
}

/** When a topic was passed inside the week that began at `from`, or null: the start of the first sitting that passes. */
export function passedIn(progress: Progress, id: string, from: number): number | null {
  return progress.quizzes[id]?.find((session) => session.at >= from && session.at < from + WEEK && passes(session))?.at ?? null;
}

export interface Standing {
  /** When the week began, and when it ends. */
  from: number;
  until: number;
  /** For each topic of the challenge, when it was passed this week, or null. */
  passed: (number | null)[];
  /** When the challenge was finished, if it has been. */
  done: number | null;
}

/** How a reader stands in the challenge of the week `now` falls in. */
export function standing(progress: Progress, ids: readonly string[], now: number): Standing {
  const from = weekStart(now);
  return { from, until: from + WEEK, passed: ids.map((id) => passedIn(progress, id, from)), done: progress.challenges?.[String(from)] ?? null };
}

/**
 * The record with this week's challenge written down as finished, if every topic of it has been passed
 * this week and it is not written down yet. Otherwise the record itself, unchanged.
 */
export function settle(progress: Progress, ids: readonly string[], now: number): Progress {
  const { from, passed, done } = standing(progress, ids, now);
  if (done !== null || ids.length < CHALLENGE || passed.some((at) => at === null) || now < from) return progress;
  return { ...progress, challenges: { ...progress.challenges, [String(from)]: now } };
}

/** How many weekly challenges have been finished one after another, up to the week of `now` (or the one before, while this one is open). */
export function run(progress: Progress, now: number): number {
  const weeks = new Set(Object.keys(progress.challenges ?? {}).map(Number));
  let week = weekStart(now);
  if (!weeks.has(week)) week -= WEEK;
  let count = 0;
  for (; weeks.has(week); week -= WEEK) count += 1;
  return count;
}
