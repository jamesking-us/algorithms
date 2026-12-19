// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
import { Prng, fmath, type Tracer } from '#algoviz';

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

// -- Ski rental --------------------------------------------------------------------------------------

/** What renting at 1 a day and buying on the day the rent would reach the price costs over a season. */
function breakEvenCost(days: number, price: number): number {
  return days < price ? days : price - 1 + price;
}

function skiRental(input: Input, t: Tracer): void {
  const price = input.price!;
  const days = input.days!;
  t.set('price', price);
  const chart = t.plot('cost', ['rent, then buy', 'best in hindsight'], 'day', 'cost so far',
    { steps: ['rent, then buy', 'best in hindsight'] });
  t.note(`Skis cost ${price} to buy or 1 a day to rent, and nobody knows how long the season will last. `
    + 'Rent until the rent paid plus one more day would reach the price, then buy');
  let paid = 0;
  let owned = false;
  for (let day = 1; day <= days; day++) {
    t.set('day', day);
    if (!owned) {
      if (paid + 1 < price) {
        paid += 1;
        t.set('decision', 'rent');
      } else {
        paid += price;
        owned = true;
        t.set('decision', 'buy');
        t.note(`Day ${day}: ${day - 1} days of rent plus one more would reach the price, so buy`);
      }
    }
    chart.add('rent, then buy', day, paid);
    chart.add('best in hindsight', day, Math.min(day, price));
  }
  const best = Math.min(days, price);
  t.note(`The season lasted ${days} days. Knowing that, the best choice costs ${best}; the rule paid ${paid}, `
    + `${decimal(paid / best)} times as much`);
  // The same rule against every season the future might bring.
  const ratios = t.plot('ratio', ['rent, then buy', 'buy on day 1', 'always rent'], 'season length (days)',
    'cost / best in hindsight', { logY: true });
  ratios.reference('twice the best', 2);
  for (let length = 1; length <= 3 * price; length++) {
    const hindsight = Math.min(length, price);
    ratios.add('rent, then buy', length, breakEvenCost(length, price) / hindsight);
    ratios.add('buy on day 1', length, price / hindsight);
    ratios.add('always rent', length, length / hindsight);
  }
  t.note(`Whatever the season, the rule pays at most ${decimal((2 * price - 1) / price)} times the best: it is `
    + `2-competitive. Buying at once can pay ${price} times the best, and renting has no limit at all`);
}

// -- The secretary problem -----------------------------------------------------------------------------

/**
 * Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
 * Returns the position hired.
 */
function hire(scores: number[], skip: number): number {
  let bestSeen = 0;
  for (let i = 0; i < skip; i++) {
    bestSeen = Math.max(bestSeen, scores[i]);
  }
  for (let i = skip; i < scores.length; i++) {
    if (scores[i] > bestSeen) {
      return i;
    }
  }
  return scores.length - 1;
}

function secretary(input: Input, t: Tracer): void {
  const n = input.n!;
  const trials = input.trials!;
  const prng = new Prng(input.seed!);
  const skip = Math.trunc(n * fmath.exp(-1.0)); // n / e, rounded down
  const order: number[] = []; // scores: n is the best candidate
  for (let score = 1; score <= n; score++) {
    order.push(score);
  }
  prng.shuffle(order);
  const candidates = t.array('candidates', order);
  t.set('skip', skip);
  t.note(`${n} candidates arrive one at a time, and each must be hired or turned away on the spot. `
    + `Watch the first ${skip} (n / e) without hiring, then hire the first who beats all of them`);
  candidates.range('watched', 0, skip - 1);
  let bestSeen = 0;
  let bestAt = -1;
  for (let i = 0; i < skip; i++) {
    candidates.pointer('now', i);
    const score = candidates.get(i);
    if (score > bestSeen) {
      bestSeen = score;
      bestAt = i;
    }
  }
  candidates.pointer('now', -1);
  if (bestAt >= 0) {
    candidates.mark(bestAt, 'pivot');
    t.set('best watched', bestSeen);
  }
  let hired = n - 1;
  for (let i = skip; i < n; i++) {
    candidates.pointer('now', i);
    const score = candidates.get(i);
    if (score > bestSeen) {
      hired = i;
      break;
    }
    candidates.mark(i, 'rejected');
  }
  candidates.pointer('now', -1);
  candidates.mark(hired, 'target');
  const top = order.indexOf(n);
  if (hired === top) {
    t.note(`Hired the candidate at position ${hired + 1}, the best of all ${n}`);
  } else {
    candidates.mark(top, 'path');
    t.note(`Hired the candidate at position ${hired + 1}, scoring ${order[hired]}; the best, ${n}, was at position ${top + 1}`);
  }
  // Monte Carlo: how often each rule hires the very best, over many random orders.
  const chart = t.plot('chance of hiring the best', ['observed'], 'candidates watched first', 'fraction of trials',
    { yRange: [0, 1] });
  chart.reference('1/e', fmath.exp(-1.0));
  let bestWins = 0;
  let bestSkip = 0;
  for (let watched = 0; watched < n; watched++) {
    let wins = 0;
    for (let trial = 0; trial < trials; trial++) {
      prng.shuffle(order);
      if (order[hire(order, watched)] === n) {
        wins += 1;
      }
    }
    chart.add('observed', watched, wins / trials);
    if (wins > bestWins) {
      bestWins = wins;
      bestSkip = watched;
    }
  }
  t.note(`Over ${trials} random orders for each rule, watching ${bestSkip} first did best, hiring the very best `
    + `candidate in ${bestWins} of ${trials}. As n grows the best rule watches n / e and wins with `
    + 'probability 1/e, whatever the scores');
}

// -- Paging ------------------------------------------------------------------------------------------

/** Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold. */
function adversaryRequests(pages: number, frames: number, count: number): string {
  const held: number[] = []; // LRU order: least recently used first
  let requests = '';
  for (let i = 0; i < count; i++) {
    let page = -1;
    for (let p = 0; p < pages; p++) {
      if (!held.includes(p)) {
        page = p;
        break;
      }
    }
    requests += String.fromCharCode(65 + page);
    if (held.length === frames) {
      held.shift();
    }
    held.push(page);
  }
  return requests;
}

/** The next position after `now` at which the page is requested, or requests.length if never. */
function nextUse(requests: string, now: number, page: string): number {
  for (let i = now + 1; i < requests.length; i++) {
    if (requests[i] === page) {
      return i;
    }
  }
  return requests.length;
}

function paging(input: Input, t: Tracer): void {
  const frames = input.frames!;
  let requests: string;
  if (input.requests !== undefined) {
    requests = input.requests;
  } else {
    requests = adversaryRequests(frames + 1, frames, input.adversary!);
  }
  const text = t.text('requests', requests);
  const frameLabels: string[] = [];
  for (let f = 0; f < frames; f++) {
    frameLabels.push(`frame ${f + 1}`);
  }
  const table = t.table('frames', ['LRU', 'Belady'], frameLabels);
  const chart = t.plot('faults', ['LRU', 'Belady'], 'request', 'faults so far', { steps: ['LRU', 'Belady'] });
  const held = [new Array<string>(frames).fill(''), new Array<string>(frames).fill('')]; // the page in each frame, per policy
  const lastUsed = new Array<number>(frames).fill(0); // for LRU
  const faults = [0, 0];
  const loaded = [-1, -1]; // the frame each policy loaded last, to unmark it
  if (input.requests !== undefined) {
    t.note('LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, '
      + 'which only an offline policy can know');
  } else {
    t.note(`The requests come from an adversary who watches LRU and always asks for the one page of ${frames + 1} `
      + 'it does not hold. Belady sees the whole list in advance');
  }
  for (let now = 0; now < requests.length; now++) {
    text.pointer('now', now);
    const page = text.get(now);
    for (let policy = 0; policy < 2; policy++) {
      let frame = -1;
      for (let f = 0; f < frames; f++) {
        if (held[policy][f] === page) {
          frame = f;
        }
      }
      if (frame === -1) {
        faults[policy] += 1;
        frame = chooseVictim(held[policy], lastUsed, requests, now, policy);
        if (loaded[policy] >= 0) {
          table.mark(policy, loaded[policy], 'idle');
        }
        held[policy][frame] = page;
        table.setText(policy, frame, page);
        table.mark(policy, frame, 'target');
        loaded[policy] = frame;
      }
      if (policy === 0) {
        lastUsed[frame] = now + 1;
      }
    }
    chart.add('LRU', now + 1, faults[0]);
    chart.add('Belady', now + 1, faults[1]);
  }
  text.pointer('now', -1);
  t.set('LRU faults', faults[0]);
  t.set('Belady faults', faults[1]);
  t.note(`LRU faulted ${faults[0]} times and Belady ${faults[1]}. With ${frames} frames no online policy can promise `
    + `better than ${frames} times Belady's count, and LRU keeps within that`);
}

/** An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict. */
function chooseVictim(held: string[], lastUsed: number[], requests: string, now: number, policy: number): number {
  for (let f = 0; f < held.length; f++) {
    if (held[f] === '') {
      return f;
    }
  }
  let victim = 0;
  for (let f = 1; f < held.length; f++) {
    if (policy === 0) {
      if (lastUsed[f] < lastUsed[victim]) {
        victim = f;
      }
    } else if (nextUse(requests, now, held[f]) > nextUse(requests, now, held[victim])) {
      victim = f;
    }
  }
  return victim;
}

interface Input {
  problem: string;
  price?: number;
  days?: number;
  n?: number;
  trials?: number;
  seed?: number;
  frames?: number;
  requests?: string;
  adversary?: number;
}

export function run(input: Input, t: Tracer): void {
  const problem = input.problem;
  if (problem === 'ski rental') {
    skiRental(input, t);
  } else if (problem === 'secretary') {
    t.legend('pivot', 'Best watched');
    t.legend('target', 'Hired');
    t.legend('rejected', 'Turned away');
    t.legend('path', 'Best of all');
    secretary(input, t);
  } else {
    t.legend('target', 'Just loaded');
    paging(input, t);
  }
}
