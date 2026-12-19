// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const DETAILED = 10; // requests drawn on the timeline
const CHARTED = [50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100]; // percentiles on the chart
const P50 = 0; // the columns of the summary table
const P95 = 1;
const P99 = 2;
const COPIES = 3;
const NO_HEDGE = -1;

interface Service {
  fast_from: number;
  fast_to: number;
  slow_from: number;
  slow_to: number;
  slow_percent: number;
}

/** A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls
 * are fast; `slow_percent` of them, and all of them during a slow period, are slow. */
function serviceLatency(spec: Service, slowPeriod: boolean, prng: Prng): number {
  const slow = prng.nextInt(100) < spec.slow_percent;
  if (slow || slowPeriod) {
    return spec.slow_from + prng.nextInt(spec.slow_to - spec.slow_from + 1);
  }
  return spec.fast_from + prng.nextInt(spec.fast_to - spec.fast_from + 1);
}

/** The p-th percentile by nearest rank: the smallest value with at least p percent of the values at
 * or below it. */
function percentile(values: number[], p: number): number {
  const ordered = [...values].sort((a, b) => a - b);
  const rank = Math.floor((p * ordered.length + 99) / 100);
  return ordered[Math.max(rank, 1) - 1];
}

/** When the answer arrives if a second copy goes out `delay` after the first, unless the first has
 * answered by then. */
function hedged(first: number, second: number, delay: number): number {
  if (delay === NO_HEDGE || first <= delay) {
    return first;
  }
  return Math.min(first, delay + second);
}

/** Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is
 * sent to when it would answer, and a diamond where the answer that is used arrives. */
function drawTimeline(plane: TracedPlane, first: number[], second: number[], delay: number, start: number, t: Tracer): void {
  const right = plane.xMax();
  const count = Math.min(DETAILED, first.length - start);
  if (delay > 0) {
    plane.path('hedge delay', [[delay, 0.4], [delay, DETAILED + 0.6]], false, 'pivot');
  }
  let explained = false;
  for (let k = 0; k < count; k++) {
    const i = start + k;
    const y = DETAILED - k;
    plane.path(`request ${i + 1}`, [[0, y], [Math.min(first[i], right), y]], false, 'active');
    const answer = hedged(first[i], second[i], delay);
    if (delay !== NO_HEDGE && first[i] > delay) {
      plane.path(`second copy of request ${i + 1}`,
        [[delay, y - 0.35], [Math.min(delay + second[i], right), y - 0.35]], false, 'frontier');
    }
    const wonBySecond = answer < first[i];
    const point = plane.add(Math.min(answer, right), wonBySecond ? y - 0.35 : y, `${answer} ms`, 'diamond');
    plane.mark(point, 'done');
    if (wonBySecond && !explained && delay > 0) {
      explained = true;
      t.note(`Request ${i + 1}: no answer after ${delay} ms, so a second copy goes out. It answers at `
        + `${answer} ms; the first copy would have taken ${first[i]} ms`);
    }
  }
}

/** Draw the latency at each charted percentile, without hedging and with it. */
function drawPercentiles(chart: TracedPlot, plain: number[], raced: number[], hedging: boolean): void {
  for (const p of CHARTED) {
    chart.add('without hedging', p, percentile(plain, p));
    if (hedging) {
      chart.add('with hedging', p, percentile(raced, p));
    }
  }
}

interface Input {
  requests: number;
  service: Service;
  hedge_percentile: number;
  hedge_delay: number;
  slow_period_from: number;
  slow_period_to: number;
  detail_from: number;
  plane: PlaneSpec;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'First copy');
  t.legend('frontier', 'Second copy');
  t.legend('done', 'The answer that is used');
  t.legend('pivot', 'Hedge delay');
  const n = input.requests;
  const prng = new Prng(input.seed);
  const first: number[] = [];
  const second: number[] = [];
  for (let i = 0; i < n; i++) {
    const slowPeriod = input.slow_period_from <= i && i < input.slow_period_to;
    first.push(serviceLatency(input.service, slowPeriod, prng));
    second.push(serviceLatency(input.service, slowPeriod, prng));
  }

  // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
  let delay = input.hedge_delay;
  if (input.hedge_percentile > 0) {
    delay = percentile(first, input.hedge_percentile);
    t.set('hedge delay (ms)', delay);
    t.note(`${input.hedge_percentile}% of single requests answer within ${delay} ms: wait that long before `
      + 'sending a second copy');
  } else if (delay !== NO_HEDGE) {
    t.set('hedge delay (ms)', delay);
  }
  const raced: number[] = [];
  for (let i = 0; i < n; i++) {
    raced.push(hedged(first[i], second[i], delay));
  }

  const plane = t.plane('timeline', input.plane);
  drawTimeline(plane, first, second, delay, input.detail_from, t);

  t.set('requests', n);
  const hedging = delay !== NO_HEDGE;
  const chart = t.plot('latency by percentile', hedging ? ['without hedging', 'with hedging'] : ['without hedging'],
    'percentile', 'milliseconds');
  t.note(`The chart reads percentiles off all ${n} requests: the point above 95 is the time within which 95% of `
    + 'them were answered. The slow tail is the climb at the right-hand end');
  drawPercentiles(chart, first, raced, hedging);

  const summary = t.table('summary', hedging ? ['without hedging', 'with hedging'] : ['without hedging'],
    ['p50', 'p95', 'p99', 'copies sent']);
  summary.set(0, P50, percentile(first, 50));
  summary.set(0, P95, percentile(first, 95));
  summary.set(0, P99, percentile(first, 99));
  summary.set(0, COPIES, n);
  if (delay === NO_HEDGE) {
    t.note(`Half the requests answer within ${percentile(first, 50)} ms, but one in a hundred takes `
      + `${percentile(first, 99)} ms or more: the tail, not the median, is what a user of many calls feels`);
    return;
  }
  let extra = 0;
  let wasted = 0; // second copies sent during the slow period
  for (let i = 0; i < n; i++) {
    if (first[i] > delay) {
      extra += 1;
      if (input.slow_period_from <= i && i < input.slow_period_to) {
        wasted += 1;
      }
    }
  }
  summary.set(1, P50, percentile(raced, 50));
  summary.set(1, P95, percentile(raced, 95));
  summary.set(1, P99, percentile(raced, 99));
  summary.set(1, COPIES, n + extra);
  t.set('extra load', `${Math.floor((200 * extra + n) / (2 * n))}%`);
  const before = percentile(first, 50);
  const after = percentile(raced, 50);
  const median = after === before ? `stays at ${after} ms` : `goes from ${before} ms to ${after} ms`;
  t.note(`${extra} second copies for ${n} requests. The 99th percentile goes from ${percentile(first, 99)} ms to `
    + `${percentile(raced, 99)} ms and the median ${median}`);
  if (wasted > 0) {
    t.note(`${wasted} of the second copies went out during the slow period, when a second copy is as slow as the `
      + 'first: they bought almost nothing and added load to a service already in trouble');
  }
}
