// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
import { fmath, type GridSpec, type TracedArray, type TracedGrid, type Tracer } from '#algoviz';

const TOP = 2; // experts per token

/** The experts from highest gate score to lowest; equal scores keep their order. */
function ranking(scores: number[]): number[] {
  const order: number[] = [];
  for (let e = 0; e < scores.length; e++) {
    let at = order.length;
    while (at > 0 && scores[order[at - 1]] < scores[e]) {
      at--;
    }
    order.splice(at, 0, e);
  }
  return order;
}

/** A softmax over the chosen experts only, in whole percent that add up to 100. */
function weightsOf(scores: number[], chosen: number[]): number[] {
  if (chosen.length === 0) {
    return [];
  }
  const raised = chosen.map((e) => fmath.exp(scores[e] - scores[chosen[0]]));
  let total = 0.0;
  for (const value of raised) {
    total += value;
  }
  const percent = raised.map((value) => Math.floor((value / total) * 100.0 + 0.5));
  let sum = 0;
  for (const value of percent) {
    sum += value;
  }
  percent[0] += 100 - sum; // rounding may leave the sum one off: the best expert absorbs it
  return percent;
}

/** Send each token, in order, to its best experts that still have room. Returns each token's experts. */
function route(gate: TracedGrid, names: string[], capacity: number, weights: TracedGrid, load: TracedArray, t: Tracer): number[][] {
  const tokens = gate.rows();
  const experts = gate.cols();
  const counts = new Array<number>(experts).fill(0);
  const routes: number[][] = [];
  let moved = 0;
  let dropped = 0;
  for (let i = 0; i < tokens; i++) {
    t.set('token', names[i]);
    const scores = Array.from({ length: experts }, (_, e) => gate.realValue(i, e));
    const chosen: number[] = [];
    let overflowed = false;
    for (const e of ranking(scores)) {
      if (chosen.length === TOP) {
        break;
      }
      if (capacity > 0 && counts[e] === capacity) {
        gate.mark(i, e, 'rejected'); // this expert is full: fall through to the next choice
        overflowed = true;
        continue;
      }
      chosen.push(e);
      gate.mark(i, e, overflowed ? 'frontier' : 'done');
      counts[e]++;
      load.set(e, counts[e]);
    }
    if (overflowed) {
      moved++;
      t.set('tokens moved to a later choice', moved);
    }
    if (chosen.length < TOP) {
      dropped += TOP - chosen.length;
      t.set('places left unfilled', dropped);
    }
    const percent = weightsOf(scores, chosen);
    for (let k = 0; k < chosen.length; k++) {
      weights.set(i, chosen[k], percent[k]);
    }
    routes.push(chosen);
  }
  return routes;
}

interface Input {
  capacity: number;
  gate: GridSpec & { row_labels: string[]; col_labels: string[] };
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', "One of the token's two best experts");
  t.legend('rejected', 'Expert full');
  t.legend('frontier', 'A later choice, taken after an overflow');
  t.legend('pivot', 'Busiest expert');
  const gate = t.grid('gate scores', input.gate);
  const tokens = input.gate.row_labels;
  const experts = input.gate.col_labels;
  const weights = t.table('weights in percent', tokens, experts);
  const load = t.array('tokens per expert', new Array<number>(experts.length).fill(0));
  const capacity = input.capacity;
  if (capacity > 0) {
    t.set('capacity per expert', capacity);
  }
  const routes = route(gate, tokens, capacity, weights, load, t);
  let busiest = 0;
  for (let e = 0; e < experts.length; e++) {
    if (load.peek(e) > load.peek(busiest)) {
      busiest = e;
    }
  }
  let slots = 0;
  for (const chosen of routes) {
    slots += chosen.length;
  }
  if (load.peek(busiest) * experts.length > slots) {
    load.mark(busiest, 'pivot');
  }
  const even = Math.floor(slots / experts.length);
  t.note(
    `${experts[busiest]} handles ${load.peek(busiest)} of the ${slots} token-expert pairs; ` +
      `an even split would give each expert ${even}` +
      (slots % experts.length === 0 ? '' : ` or ${even + 1}`),
  );
}
