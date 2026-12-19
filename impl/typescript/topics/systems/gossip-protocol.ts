// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
import { Prng, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

/** Spread a rumour from source and return the round in which each node heard it (-1 if never).
 * mode is "push", "pull" or "push-pull". Each spreader pushes to `fanout` random neighbours a
 * round; with stop > 0, a spreader that finds it told someone who already knew loses interest
 * with probability 1 / stop. */
function gossip(
  g: TracedGraph,
  t: Tracer,
  seed: number,
  source: number,
  mode: string,
  fanout: number,
  stop: number,
  maxRounds: number,
): number[] {
  const n = g.size();
  const neighbours: number[][] = Array.from({ length: n }, () => []);
  for (const { u, v } of g.edges()) {
    neighbours[u].push(v);
    neighbours[v].push(u);
  }
  const prng = new Prng(seed);
  const push = mode !== 'pull';
  const pull = mode !== 'push';
  const heard: number[] = new Array<number>(n).fill(-1); // the round each node heard the rumour
  const spreading: boolean[] = new Array<boolean>(n).fill(false);
  const chart = t.plot('informed', ['informed'], 'round', 'nodes');

  heard[source] = 0;
  spreading[source] = true;
  g.markNode(source, 'done');
  g.setValue(source, 0);
  let informed = 1;
  chart.add('informed', 0, informed);
  let rounds = 0;
  while (informed < n && rounds < maxRounds) {
    if (!pull && !spreading.some((s) => s)) {
      break; // nobody is telling the rumour any more
    }
    rounds += 1;
    t.set('round', rounds);
    const told: number[] = []; // nodes that heard it this round; they spread it from the next round on
    if (push) {
      for (let u = 0; u < n; u++) {
        if (!spreading[u] || neighbours[u].length === 0) {
          continue;
        }
        for (let f = 0; f < fanout; f++) {
          const v = neighbours[u][prng.nextInt(neighbours[u].length)];
          g.inspect(u, v);
          if (heard[v] === -1) {
            heard[v] = rounds;
            told.push(v);
            g.markEdge(u, v, 'tree');
            g.markNode(v, 'frontier');
            g.setValue(v, rounds);
          } else if (stop > 0 && prng.nextInt(stop) === 0) {
            spreading[u] = false; // it already knew: lose interest
            g.markNode(u, 'visited');
            break;
          }
        }
      }
    }
    if (pull) {
      for (let v = 0; v < n; v++) {
        if (heard[v] !== -1 || neighbours[v].length === 0) {
          continue;
        }
        const u = neighbours[v][prng.nextInt(neighbours[v].length)];
        g.inspect(v, u);
        if (heard[u] !== -1 && heard[u] < rounds) {
          // u knew before this round began
          heard[v] = rounds;
          told.push(v);
          g.markEdge(u, v, 'tree');
          g.markNode(v, 'frontier');
          g.setValue(v, rounds);
        }
      }
    }
    for (const v of told) {
      spreading[v] = true;
      g.markNode(v, 'done');
    }
    informed += told.length;
    chart.add('informed', rounds, informed);
  }

  if (informed === n) {
    t.note(`Every node has heard the rumour after ${rounds} rounds`);
  } else {
    t.note(`${n - informed} of ${n} nodes have not heard the rumour`);
  }
  return heard;
}

interface Input {
  graph: GraphSpec;
  seed: number;
  source: number;
  mode: string;
  fanout: number;
  stop: number;
  max_rounds: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Informed');
  t.legend('frontier', 'Just heard');
  t.legend('visited', 'Lost interest');
  t.legend('tree', 'Told');
  const g = t.graph('network', input.graph);
  gossip(g, t, input.seed, input.source, input.mode, input.fanout, input.stop, input.max_rounds);
}
