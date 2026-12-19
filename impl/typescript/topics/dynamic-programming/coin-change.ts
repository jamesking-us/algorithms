// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
import type { TracedArray, Tracer } from '#algoviz';

/** Return a shortest list of coins that add up to amount, or null if no list does. */
export function coinChange(coins: TracedArray, amount: number, t: Tracer): number[] | null {
  const impossible = amount + 1; // every coin is worth at least 1, so no real answer uses this many
  const dp = t.array('dp', [0, ...new Array<number>(amount).fill(impossible)]); // dp[a]: the fewest coins that make a
  const used = t.array('used', new Array<number>(amount + 1).fill(0)); // used[a]: the coin added last to make a

  for (let a = 1; a <= amount; a++) {
    dp.pointer('amount', a);
    let best = impossible;
    let bestCoin = 0;
    for (let k = 0; k < coins.size(); k++) {
      const coin = coins.get(k);
      if (coin <= a) {
        const candidate = dp.get(a - coin) + 1; // make a - coin, then add this coin
        if (candidate < best) {
          best = candidate;
          bestCoin = coin;
        }
      }
    }
    if (best < impossible) {
      dp.set(a, best);
      used.set(a, bestCoin);
    } else {
      dp.mark(a, 'rejected');
    }
  }

  const fewest = dp.get(amount);
  if (fewest === impossible) {
    t.note('No combination of these coins makes the amount');
    return null;
  }
  t.set('fewest coins', fewest);

  // Walk back: each step removes the coin that was added last.
  const chosen: number[] = [];
  let remaining = amount;
  while (remaining > 0) {
    const coin = used.get(remaining);
    used.mark(remaining, 'path');
    chosen.push(coin);
    remaining -= coin;
  }
  return chosen;
}

export function run(input: { coins: number[]; amount: number }, t: Tracer): void {
  coinChange(t.array('coins', input.coins), input.amount, t);
}
