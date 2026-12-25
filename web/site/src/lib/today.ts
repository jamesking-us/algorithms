// The algorithm of the day: one topic a day, the same for every reader on the same date, and every
// topic once before any comes round again.
//
// The site is built now and then, not every day, so the page works the day's topic out for itself: the
// topics are put in a fixed order that looks shuffled (`rotation`), and the day's place in it is the
// number of the day (`dayNumber`) counted round the list (`turn`).

/** A number from a text that is the same on every machine (FNV-1a, 32 bits). */
export function hash(text: string): number {
  let h = 0x811c9dc5;
  for (let k = 0; k < text.length; k++) {
    h ^= text.charCodeAt(k);
    h = Math.imul(h, 0x01000193);
  }
  return h >>> 0;
}

/**
 * The topics in the order of their days. It depends on each id alone, so a topic added to the catalog
 * takes a place among the others without reordering them.
 */
export function rotation<T extends { id: string }>(topics: readonly T[]): T[] {
  return [...topics].sort((a, b) => hash(a.id) - hash(b.id) || a.id.localeCompare(b.id));
}

/** The number of the calendar day a moment falls on where the reader is: one more each midnight there. */
export function dayNumber(at: Date): number {
  return Math.round(Date.UTC(at.getFullYear(), at.getMonth(), at.getDate()) / 86_400_000);
}

/** The place in a list of `length` of the day's topic, or of the one `back` days before it. */
export function turn(length: number, day: number, back = 0): number {
  return length > 0 ? (((day - back) % length) + length) % length : 0;
}

/** What the page fetches for its day: the topic, the example it plays, and the topic of the day before. */
export interface Day {
  id: string;
  title: string;
  summary: string;
  module: string;
  input: string;
  before: { id: string; title: string };
}

interface Shown {
  id: string;
  title: string;
  summary: string;
  module: string;
  inputs: { id: string }[];
}

/** A day for each topic that has something to play, in the order of their days. `names` gives a module's name for its letter. */
export function days(topics: readonly Shown[], names: ReadonlyMap<string, string>): Day[] {
  const order = rotation(topics.filter((topic) => topic.inputs.length > 0));
  return order.map((topic, k) => {
    const before = order[turn(order.length, k, 1)];
    return {
      id: topic.id, title: topic.title, summary: topic.summary, module: names.get(topic.module) ?? '', input: topic.inputs[0].id,
      before: { id: before.id, title: before.title },
    };
  });
}
