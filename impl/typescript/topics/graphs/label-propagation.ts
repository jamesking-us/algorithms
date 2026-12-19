// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
import { Prng, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

const MAX_ROUNDS = 10;
const COLOURS = ['done', 'path', 'visited', 'pivot', 'frontier', 'target']; // how the communities are coloured at the end

/** The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours. */
function mostCommon(g: TracedGraph, label: number[], u: number): number[] {
  const count = new Array<number>(g.size()).fill(0);
  for (const v of g.neighbors(u)) {
    count[label[v]] += 1;
  }
  const best = Math.max(...count);
  const labels: number[] = [];
  for (let l = 0; l < g.size(); l++) {
    if (best > 0 && count[l] === best) {
      labels.push(l);
    }
  }
  return labels;
}

/** Whether every node already carries one of the labels most common among its neighbours. Untraced. */
function settled(g: TracedGraph, label: number[]): boolean {
  for (let u = 0; u < g.size(); u++) {
    const count = new Array<number>(g.size()).fill(0);
    for (const { u: v, v: w } of g.edges()) {
      if (v === u) {
        count[label[w]] += 1;
      } else if (w === u) {
        count[label[v]] += 1;
      }
    }
    if (Math.max(...count) > 0 && count[label[u]] < Math.max(...count)) {
      return false;
    }
  }
  return true;
}

/** Return a community label for every node of an undirected graph: the number of the node it came from. */
export function labelPropagation(g: TracedGraph, t: Tracer, prng: Prng): number[] {
  const n = g.size();
  const label: number[] = []; // every node starts in a community of its own
  for (let v = 0; v < n; v++) {
    label.push(v);
  }
  for (let v = 0; v < n; v++) {
    g.setValue(v, v);
  }
  const inside = new Array<boolean>(g.edges().length).fill(false); // which edges are shown as joining two nodes of one community
  const order = [...label];
  let stable = false;
  for (let round = 1; round < MAX_ROUNDS + 1; round++) {
    t.set('round', round);
    prng.shuffle(order); // a fresh random order each round, so that no node always speaks last
    t.set('order', order.map((u) => g.label(u)).join(' '));
    for (const u of order) {
      g.markNode(u, 'active');
      const best = mostCommon(g, label, u);
      if (best.length > 0) {
        const choice = best.length === 1 ? best[0] : best[prng.nextInt(best.length)]; // a tie is settled at random
        if (choice !== label[u]) {
          label[u] = choice;
          g.setValue(u, choice);
        }
      }
      g.markNode(u, 'idle');
    }
    for (const [k, { u, v }] of g.edges().entries()) {
      if (inside[k] !== (label[u] === label[v])) {
        inside[k] = label[u] === label[v];
        g.markEdge(u, v, inside[k] ? 'tree' : 'idle');
      }
    }
    if (settled(g, label)) {
      t.note(`After round ${round} every node has a label that most of its neighbours share: stop`);
      stable = true;
      break;
    }
  }
  if (!stable) {
    t.note(`Still not settled after ${MAX_ROUNDS} rounds: stop anyway`);
  }
  colourCommunities(g, t, label);
  return label;
}

/** Give each community a colour, in order of its lowest-numbered node. */
function colourCommunities(g: TracedGraph, t: Tracer, label: number[]): void {
  const seen: number[] = [];
  for (let v = 0; v < g.size(); v++) {
    if (!seen.includes(label[v])) {
      seen.push(label[v]);
      if (seen.length <= COLOURS.length) {
        t.legend(COLOURS[seen.length - 1], `Community ${seen.length}`);
      }
    }
    const k = seen.indexOf(label[v]);
    if (k < COLOURS.length) {
      g.markNode(v, COLOURS[k]);
    }
  }
  t.set('communities', seen.length);
}

export function run(input: { graph: GraphSpec; seed: number }, t: Tracer): void {
  t.legend('tree', 'Inside a community');
  labelPropagation(t.graph('g', input.graph), t, new Prng(input.seed));
}
