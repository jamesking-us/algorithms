// Finding topics by the words someone typed. Plain word matching with weights, and no model: the agent
// that calls this does the thinking. (Needs are searched by the site's own search, lib/choose.ts, so that
// the server and the "Which one should I use?" page give the same answers.)

/** Words that say nothing about which topic is meant. */
const STOP = new Set(
  ('a an and any are as at be been best by can could do does for from get given good have how i if in into is it its like me my need needs ' +
    'of on or our please should so some something that the their them there these this those to use used using want wants way ways we what ' +
    'when where which who why will with without would you your each every all ' +
    'algorithm algorithms structure structures data problem problems').split(' '),
);

/** The words of a text, in lower case. C++ and C# keep their signs. */
export function words(text) {
  return String(text ?? '').toLowerCase().replace(/[^a-z0-9+#]+/g, ' ').split(' ').filter(Boolean);
}

/** The words of a query that carry meaning. A query made only of the others keeps them all. */
export function tokens(query) {
  const all = words(query);
  const kept = all.filter((word) => !STOP.has(word));
  return [...new Set(kept.length > 0 ? kept : all)].slice(0, 24);
}

/** How well a word of the text answers a word of the query: the same, or one beginning the other ("sort", "sorted"). */
function near(word, token) {
  if (word === token) return 1;
  const short = Math.min(word.length, token.length);
  // Plurals of short words: "heap", "heaps"; "tree", "trees".
  if (short >= 3 && (word === `${token}s` || token === `${word}s`)) return 0.9;
  if (short >= 4 && (word.startsWith(token) || token.startsWith(word))) return 0.7;
  return 0;
}

/**
 * What is kept of each item of a list between calls: its text in lower case at once, which is cheap, and
 * its words only when a query first comes near it. A server on a small allowance of time cannot afford to
 * take every text of the catalog apart on its first call.
 */
const prepared = new WeakMap();
function prepare(items, fields) {
  let known = prepared.get(items);
  if (!known) {
    known = items.map((item) => ({ item, lower: fields(item).map(([text]) => text).join(' ').toLowerCase(), entry: null }));
    prepared.set(items, known);
  }
  return known;
}

function entryOf(one, fields) {
  if (!one.entry) {
    const texts = fields(one.item).map(([text, weight]) => [words(text), weight]);
    // Each word once, at the heaviest place it stands.
    const weights = new Map();
    for (const [list, weight] of texts) for (const word of list) if ((weights.get(word) ?? 0) < weight) weights.set(word, weight);
    one.entry = { weights: [...weights], name: texts[0][0].join(' '), heavy: texts.filter(([, weight]) => weight >= 7).map(([list]) => ` ${list.join(' ')} `) };
  }
  return one.entry;
}

/**
 * Rank items against a query. `fields` gives, for an item, its texts with a weight each, its name first.
 * A query word counts once, at the best place it is found, and a word few items have counts for more than
 * one that many have. An item must answer a third of the words: one common word in a long question is not
 * a match.
 */
export function rank(items, fields, query) {
  const wanted = tokens(query);
  if (wanted.length === 0) return [];
  // Two words that are near each other begin with the same three letters, so only the items whose text
  // has such a beginning somewhere need to be looked at word by word.
  const starts = wanted.map((token) => token.slice(0, 3));
  const all = prepare(items, fields).filter((one) => starts.some((start) => one.lower.includes(start)));
  const total = items.length;
  const phrase = words(query).join(' ');
  const said = wanted.join(' ');

  const hits = all.map((one) => wanted.map((token, k) => {
    let best = 0;
    if (!one.lower.includes(starts[k])) return best;
    for (const [word, weight] of entryOf(one, fields).weights) {
      const fit = near(word, token) * weight;
      if (fit > best) best = fit;
    }
    return best;
  }));
  const rare = wanted.map((_, k) => Math.log(1 + total / (1 + hits.reduce((count, hit) => count + (hit[k] > 0 ? 1 : 0), 0))));

  const enough = Math.max(1, Math.ceil(wanted.length / 3));
  const scored = [];
  all.forEach((one, k) => {
    const { item } = one;
    const { name, heavy } = entryOf(one, fields);
    const found = hits[k].reduce((count, hit) => count + (hit > 0 ? 1 : 0), 0);
    if (found < enough) return;
    let score = hits[k].reduce((sum, hit, w) => sum + hit * rare[w], 0) * (found / wanted.length);
    // The thing asked for by its whole name comes before the things named after it ("quicksort", "dual-pivot quicksort").
    if (name === phrase || name === said) score *= 3;
    else if (said.length > 3 && heavy.some((text) => text.includes(` ${said} `))) score *= 1.5;
    scored.push({ item, score, length: name.length });
  });
  // Items that share only a minor word with the query are left out once something fits much better.
  const top = scored.reduce((best, one) => Math.max(best, one.score), 0);
  return scored.filter((one) => one.score >= top * 0.25).sort((a, b) => b.score - a.score || a.length - b.length).map((one) => one.item);
}

export const topicFields = (topic) => [
  [topic.title, 10],
  [topic.id.replace(/[/-]/g, ' '), 8],
  [topic.also ?? '', 7],
  [topic.summary, 3],
  [topic.moduleName, 2],
];
