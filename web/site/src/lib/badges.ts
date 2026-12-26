// Badges: what a reader has reached, worked out each time from the record of lib/progress.ts and the catalog.
// Nothing about them is stored, so two browsers whose records are merged agree on them.
//
// Pure functions, with nothing of the browser in them.

import { climbs, type Progress } from './progress';
import { activeDays, gains, level, localDay, points } from './score';

/** The catalog as far as badges need it: the topics of each module, with their titles, and of each course. */
export interface Outline {
  modules: { id: string; name: string; topics: [id: string, title: string][] }[];
  courses: { id: string; name: string; topics: string[] }[];
}

export interface Badge {
  id: string;
  name: string;
  /** How it is earned, in one line. */
  how: string;
  /** When it was earned, or null. */
  at: number | null;
  have: number;
  need: number;
}

/** A clock can be a little ahead of another. Anything later than this from now does not count. */
const AHEAD = 5 * 60_000;
/** How many times a topic goes up before it is in the last box of the reviews. */
const TO_LAST_BOX = 4;

const NUMBERS: [need: number, name: string][] = [[10, 'Ten passed'], [50, 'Fifty passed'], [100, 'One hundred passed'], [250, 'Two hundred and fifty passed']];
const RUNS: [need: number, name: string][] = [[3, 'Three days in a row'], [7, 'Seven days in a row'], [30, 'Thirty days in a row']];
const WEEKS: [need: number, name: string][] = [[1, 'A weekly challenge'], [4, 'Four weekly challenges'], [12, 'Twelve weekly challenges']];

/** Whether the catalog has a topic. */
export function knows(outline: Outline): (id: string) => boolean {
  const ids = new Set(outline.modules.flatMap((module) => module.topics.map(([id]) => id)));
  return (id) => ids.has(id);
}

/** Every badge there is, in a fixed order, with how far along each is at `now`. */
export function badges(progress: Progress, outline: Outline, now: number): Badge[] {
  const until = now + AHEAD;
  const known = knows(outline);
  const all = gains(progress, known, until);
  const watched = all.filter((gain) => gain.kind === 'watched').map((gain) => gain.at);
  const passed = new Map(all.filter((gain) => gain.kind === 'passed').map((gain) => [gain.id, gain.at]));

  /** A badge for so many of something, from the moments each of them was reached. */
  const count = (id: string, name: string, how: string, times: number[], need: number): Badge => ({
    id, name, how, need,
    have: Math.min(times.length, need),
    at: need > 0 && times.length >= need ? times.slice().sort((a, b) => a - b)[need - 1] : null,
  });
  const whole = (id: string, name: string, how: string, topics: string[]) => count(id, name, how, topics.flatMap((topic) => passed.get(topic) ?? []), topics.length);

  const times = [...passed.values()];
  const weekly = all.filter((gain) => gain.kind === 'challenge').map((gain) => gain.at);
  const total = outline.modules.reduce((sum, module) => sum + module.topics.length, 0);
  const lasting = Object.entries(progress.quizzes).flatMap(([id, sessions]) => {
    const at = known(id) ? climbs(sessions)[TO_LAST_BOX - 1] : undefined;
    return at !== undefined && at <= until ? [at] : [];
  });

  // The longest run of days, and the moment each length was first reached.
  const today = localDay(now);
  const reached: number[] = [];
  let run = 0;
  let last = Number.NaN;
  for (const [day, at] of [...activeDays(progress)].sort((a, b) => a[0] - b[0])) {
    if (day > today) break;
    run = day === last + 1 ? run + 1 : 1;
    last = day;
    if (run > reached.length) reached.push(at);
  }

  return [
    count('watched-1', 'First topic watched', 'Play or step one topic to its end.', watched, 1),
    count('passed-1', 'First topic passed', 'Pass one topic.', times, 1),
    ...NUMBERS.map(([need, name]) => count(`passed-${need}`, name, `Pass ${need} topics.`, times, need)),
    count('passed-all', 'The whole catalog', `Pass all ${total} topics.`, times, total),
    ...RUNS.map(([need, name]) => count(`streak-${need}`, name, `Watch a topic or answer questions on ${need} days in a row.`, reached, need)),
    count('kept-10', 'Ten kept for good', 'Bring 10 topics to the last interval of the reviews, 35 days.', lasting, 10),
    ...WEEKS.map(([need, name]) => count(`challenge-${need}`, name, need === 1 ? 'Pass all five topics of a week\'s challenge inside the week.' : `Finish the weekly challenge in ${need} weeks.`, weekly, need)),
    ...outline.courses.map(({ id, name, topics }) => whole(`course-${id}`, `Course: ${name}`, `Pass all ${topics.length} topics of the course.`, topics)),
    ...outline.modules.map(({ id, name, topics }) => whole(`module-${id}`, name, `Pass all ${topics.length} topics of the module.`, topics.map(([topic]) => topic))),
  ];
}

/** Something reached between two records of one reader: `id` tells one piece of news from another. */
export interface News {
  id: string;
  text: string;
}

/** The badges earned and the level reached by going from one record to another. */
export function news(before: Progress, after: Progress, outline: Outline, now: number): News[] {
  const known = knows(outline);
  const had = new Set(badges(before, outline, now).filter((badge) => badge.at !== null).map((badge) => badge.id));
  const out = badges(after, outline, now)
    .filter((badge) => badge.at !== null && !had.has(badge.id))
    .map(({ id, name }): News => ({ id, text: `Badge earned: ${name}` }));
  const [was, is] = [before, after].map((progress) => level(points(gains(progress, known, now + AHEAD))).level);
  if (is > was) out.push({ id: `level-${is}`, text: `Level ${is} reached` });
  return out;
}
