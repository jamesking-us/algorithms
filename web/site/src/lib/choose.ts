// "Which one should I use?": the problems people arrive with, each with the topics that solve it and what
// decides between them (`catalog/choose.json`), and a search through them.
//
// This file reads no files and uses no package, so the page can run it in the browser and a service can run
// it at the edge. The data is read at build time by `choices()` in lib/catalog.ts.

export interface Pick {
  /** The id of the topic, "module/topic". */
  topic: string;
  /** When this is the right one, and what it costs if that is the point. */
  when: string;
  /** The title of the topic, where the data is served with it. */
  title?: string;
}

export interface Need {
  id: string;
  /** The problem in one line, starting with a verb. */
  need: string;
  /** Other words people would look for it by. */
  also: string[];
  /** What tips the choice, in one sentence. */
  decides: string;
  /** Best or most usual first. */
  picks: Pick[];
  /** The tempting wrong choice, and why it is wrong. */
  avoid?: string;
}

export interface NeedGroup {
  title: string;
  blurb: string;
  needs: Need[];
}

/** The groups with the title of its topic on every pick, and whatever else `more` adds. */
export function titled<T extends object = object>(groups: NeedGroup[], title: (id: string) => string, more?: (id: string) => T): NeedGroup[] {
  return groups.map((group) => ({
    ...group,
    needs: group.needs.map((need) => ({
      ...need,
      picks: need.picks.map((pick) => ({ ...pick, title: title(pick.topic), ...more?.(pick.topic) })),
    })),
  }));
}

const STOP = new Set(
  ('a an and any are as at be been best by can could do does for from get given have how i if in into is it its me my need of on or ' +
    'please should so some something that the their them there these this to use using want way we what when where which who will with ' +
    'would you your algorithm algorithms structure structures problem').split(' '),
);

/** The words of a text: lower case, without punctuation, spelled the British way. */
function split(text: string): string[] {
  return text
    .toLowerCase()
    .replace(/['’]/g, '')
    .replace(/\ba(\*|[- ]star\b)/g, ' astar ')
    .replace(/\bk[- ]th\b/g, 'kth')
    .replace(/[^\p{L}\p{N}]+/gu, ' ')
    .replace(/\b(\p{L}{3,})iz(e|es|ed|er|ing|ation)\b/gu, '$1is$2')
    .replace(/\bcolor/g, 'colour')
    .replace(/neighbor/g, 'neighbour')
    .trim()
    .split(' ')
    .filter(Boolean);
}

/** The words of a query that say something. */
export function words(query: string): string[] {
  return [...new Set(split(query).filter((word) => !STOP.has(word)))];
}

/** A word without its ending, if four letters or more are left. */
function stem(word: string): string {
  const short = word.replace(/(ations?|ings?|ies|est|ed|es|er|s|e|y)$/, '');
  return short.length >= 4 ? short : word.length > 3 ? word.replace(/s$/, '') : word;
}

/** How well a word of the query fits a word of a text, from 0 to 1. The last word may still be being typed. */
function fit(asked: string, word: string, last: boolean): number {
  if (asked === word) return 1;
  const [a, b] = [stem(asked), stem(word)];
  if (a === b) return 0.9;
  if (a.length >= 4 && b.startsWith(a)) return 0.7;
  if (b.length >= 4 && a.startsWith(b)) return 0.5;
  return last && asked.length >= 2 && word.startsWith(asked) ? 0.4 : 0;
}

interface Entry {
  need: Need;
  /** The names of the need, each as its words: the line itself, then the other words for it. */
  names: string[][];
  fields: [weight: number, words: Set<string>][];
}

/** What is worked out from each list of needs is kept, because the page searches on every key. */
const entries = new WeakMap<readonly Need[], Entry[]>();

function prepare(needs: readonly Need[]): Entry[] {
  let known = entries.get(needs);
  if (!known) {
    known = needs.map((need) => {
      const names = [need.need, ...need.also].map(split);
      const titles = need.picks.flatMap((pick) => [...split(pick.topic.slice(pick.topic.indexOf('/') + 1)), ...split(pick.title ?? '')]);
      return {
        need,
        names,
        fields: [
          [6, new Set(names.flat())],
          [3, new Set(titles)],
          [1, new Set([need.decides, ...need.picks.map((pick) => pick.when)].flatMap(split))],
        ],
      };
    });
    entries.set(needs, known);
  }
  return known;
}

/** Whether `part` stands in `whole` as a run of words. */
const within = (part: string[], whole: string[]) => ` ${whole.join(' ')} `.includes(` ${part.join(' ')} `);

/**
 * The needs that match a query, best first. A query with no word that says anything gives every need, in the
 * order of the file. A hit in the need or its other names counts most, then the titles of its topics, then the
 * sentences. A word that few needs have counts for more than one that many have.
 */
export function search(needs: readonly Need[], query: string): Need[] {
  const asked = words(query);
  if (asked.length === 0) return [...needs];
  const all = prepare(needs);
  const whole = split(query);
  const typing = /[\p{L}\p{N}]$/u.test(query) ? asked[asked.length - 1] : '';

  // For each need, the best hit of each word of the query.
  const hits = all.map(({ fields }) =>
    asked.map((word) => {
      let best = 0;
      for (const [weight, set] of fields) for (const other of set) best = Math.max(best, weight * fit(word, other, word === typing));
      return best;
    }),
  );
  const rare = asked.map((_, k) => Math.log(1 + all.length / (1 + hits.filter((hit) => hit[k] >= 1).length)));

  const scored = all.map(({ need, names }, k) => {
    const covered = hits[k].filter((hit) => hit > 0).length / asked.length;
    const words = hits[k].reduce((sum, hit, w) => sum + hit * rare[w], 0) * covered;
    let score = words;
    if (score > 0) {
      // A name typed in full, or standing whole inside the query, is worth more than its words apart.
      if (names.some((name) => name.join(' ') === whole.join(' ') || name.join(' ') === asked.join(' '))) score += 40;
      else if (names.some((name) => name.length > 1 && within(name, whole))) score += 15;
      else if (asked.length > 1 && names.some((name) => within(asked, name))) score += 10;
    }
    return { need, score, words };
  });
  // Needs that share only a minor word with the query are left out once something fits much better.
  const top = Math.max(...scored.map((entry) => entry.words));
  return scored
    .filter((entry) => entry.words > 0 && entry.words >= top * 0.25)
    .sort((a, b) => b.score - a.score)
    .map(({ need }) => need);
}
