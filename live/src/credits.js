// What an account is credited with, and when: the part of the ledger that is only arithmetic. README.md,
// "Keeping the boards honest", says why it is done this way.

/** The most points one account is credited with in one day. */
export const DAILY_POINTS = 2000;

/** What tells one gain from another. `n` counts a kind that can come more than once for one id: the first is 1. */
export const keyOf = ({ kind, id, n }) => `${kind} ${id} ${n}`;

const order = (a, b) => (a < b ? -1 : a > b ? 1 : 0);

/**
 * Of everything a record earned (`gains` of score.ts), what is credited now and the points that wait. `has`
 * says whether a key was credited before, and `left` is what the day still allows. The oldest go first, by
 * the record's own time. The first that does not fit ends it, so nothing newer goes ahead of what waits.
 */
export function creditable(gains, has, left) {
  const seen = new Map();
  const fresh = [];
  for (const gain of [...gains].sort((a, b) => a.at - b.at)) {
    const one = `${gain.kind} ${gain.id}`;
    const n = (seen.get(one) ?? 0) + 1;
    seen.set(one, n);
    const counted = { ...gain, n };
    if (!has(keyOf(counted))) fresh.push(counted);
  }
  fresh.sort((a, b) => a.at - b.at || order(a.kind, b.kind) || order(a.id, b.id) || a.n - b.n);
  let fit = 0;
  while (fit < fresh.length && fresh[fit].points <= left) left -= fresh[fit++].points;
  return { credited: fresh.slice(0, fit), waiting: fresh.slice(fit).reduce((sum, gain) => sum + gain.points, 0) };
}
