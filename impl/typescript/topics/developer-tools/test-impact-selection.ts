// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
import type { GraphSpec, TracedGraph, TracedQueue, Tracer } from '#algoviz';

/** For each file, the files that import it. An edge (u, v) says that v imports u. */
function usersOf(files: number, edges: [number, number][]): number[][] {
  const users: number[][] = [];
  for (let f = 0; f < files; f++) {
    users.push([]);
  }
  for (const [u, v] of edges) {
    users[u].push(v);
  }
  return users;
}

/** Every file a change to `changed` can affect: the file itself and whatever imports it, through
 * any number of files. */
function reachedFrom(changed: number, users: number[][]): boolean[] {
  const reached = new Array<boolean>(users.length).fill(false);
  reached[changed] = true;
  const waiting = [changed];
  while (waiting.length > 0) {
    const u = waiting.pop()!;
    for (const v of users[u]) {
      if (!reached[v]) {
        reached[v] = true;
        waiting.push(v);
      }
    }
  }
  return reached;
}

/** The same walk over the edges the build has recorded, breadth first and shown: return which
 * files the change can affect as far as the build knows. */
function select(g: TracedGraph, users: number[][], changed: number, isTest: boolean[],
  worklist: TracedQueue<number>): boolean[] {
  const reached = new Array<boolean>(g.size()).fill(false);
  reached[changed] = true;
  g.markNode(changed, 'pivot');
  worklist.push(changed);
  while (!worklist.empty()) {
    const u = worklist.pop();
    for (const v of users[u]) {
      g.inspect(u, v);
      if (reached[v]) {
        continue;
      }
      reached[v] = true;
      g.markEdge(u, v, 'visited');
      g.markNode(v, isTest[v] ? 'path' : 'visited');
      worklist.push(v);
    }
  }
  return reached;
}

interface Input {
  graph: GraphSpec;
  changed: number;
  tests: number[];
  seconds: number[];
  unrecorded: number[][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Changed');
  t.legend('visited', 'Can be affected');
  t.legend('path', 'Test selected');
  t.legend('done', 'Test skipped');
  t.legend('rejected', 'Imported at run time: not in the build\'s graph');
  t.legend('target', 'Skipped, but the change reaches it');
  const g = t.graph('files', input.graph);
  const files = g.size();
  const changed = input.changed;
  const tests = input.tests;
  const seconds = input.seconds;
  const isTest = new Array<boolean>(files).fill(false);
  for (let k = 0; k < tests.length; k++) {
    isTest[tests[k]] = true;
    g.setValue(tests[k], seconds[k]);
  }
  const unrecorded: [number, number][] = input.unrecorded.map((edge) => [edge[0], edge[1]]);
  for (const [u, v] of unrecorded) {
    g.markEdge(u, v, 'rejected');
    g.labelEdge(u, v, 'at run time');
  }
  const everyEdge: [number, number][] = g.edges().map(({ u, v }) => [u, v]);
  const recorded = everyEdge.filter(([u, v]) => !unrecorded.some(([a, b]) => a === u && b === v));

  const reached = select(g, usersOf(files, recorded), changed, isTest, t.queue('worklist', 'files'));
  let selected = 0;
  let cost = 0;
  let total = 0;
  for (let k = 0; k < tests.length; k++) {
    total += seconds[k];
    if (reached[tests[k]]) {
      selected += 1;
      cost += seconds[k];
    } else {
      g.markNode(tests[k], 'done');
    }
  }
  t.set('tests selected', `${selected} of ${tests.length}`);
  t.set('seconds to run', `${cost} of ${total}`);

  const really = reachedFrom(changed, usersOf(files, everyEdge)); // what the change can affect in fact
  const missed = tests.filter((test) => really[test] && !reached[test]);
  const name = g.label(changed);
  if (missed.length > 0) {
    for (const [u, v] of unrecorded) {
      if (really[u]) {
        g.markEdge(u, v, 'target');
      }
    }
    for (const test of missed) {
      g.markNode(test, 'target');
    }
    const names = missed.map((test) => g.label(test)).join(', ');
    t.note(`The graph selects ${selected} of ${tests.length} tests, ${cost} of ${total} seconds. But ${name} also `
      + `reaches ${names}, through an import made at run time that the graph does not have. That was `
      + 'skipped, and if the change breaks it nobody is told');
  } else if (selected === 0) {
    t.note(`No test reaches ${name}, so nothing is selected. That is a hole in the tests, not a sign that `
      + 'the change is safe');
  } else if (selected === tests.length) {
    t.note(`Every test imports ${name}, directly or through other files: all ${tests.length} are selected and `
      + 'nothing is saved');
  } else {
    t.note(`${selected} of ${tests.length} tests can be affected by the change to ${name}. Running only those `
      + `takes ${cost} of ${total} seconds`);
  }
}
