// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
import type { TracedGrid, Tracer } from '#algoviz';

type Edit = [string, string];

/**
 * Explore until the corner is reached. Return, for every D tried, the furthest x on each
 * diagonal after that round: entry k + offset is diagonal k, where k = x - y.
 */
function shortestEdit(a: string, b: string, graph: TracedGrid, furthest: TracedGrid, t: Tracer): number[][] {
  const n = a.length;
  const m = b.length;
  const offset = n + m + 1;
  const v: number[] = new Array<number>(2 * offset + 1).fill(0); // v[k + offset]: the furthest x reached on diagonal k
  const history: number[][] = [];
  for (let d = 0; d <= n + m; d++) {
    t.set('edits', d);
    for (let k = -d; k <= d; k += 2) {
      // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
      // whichever gets further.
      let x: number;
      if (k === -d || (k !== d && v[k - 1 + offset] < v[k + 1 + offset])) {
        x = v[k + 1 + offset]; // down: insert b[y - 1]
      } else {
        x = v[k - 1 + offset] + 1; // right: delete a[x - 1]
      }
      let y = x - k;
      const inside = x <= n && y <= m; // the loop also visits points past the edges, which are not drawn
      if (inside) {
        graph.set(y, x, d);
      }
      while (x < n && y < m && a[x] === b[y]) {
        x += 1; // a snake: matching characters cost nothing
        y += 1;
        graph.set(y, x, d);
        graph.mark(y, x, 'visited');
      }
      v[k + offset] = x;
      if (-m <= k && k <= n) {
        furthest.set(0, k + m, x);
      }
      if (x >= n && y >= m) {
        history.push([...v]);
        return history;
      }
    }
    history.push([...v]);
  }
  return history;
}

/**
 * Follow the saved rounds from the corner back to the start. Return the edit script in order:
 * ("keep", c), ("delete", c) or ("insert", c) for each character.
 */
function walkBack(a: string, b: string, history: number[][], graph: TracedGrid): Edit[] {
  const n = a.length;
  const m = b.length;
  const offset = n + m + 1;
  const script: Edit[] = [];
  let x = n;
  let y = m;
  for (let d = history.length - 1; d > 0; d--) {
    const v = history[d - 1];
    const k = x - y;
    let previousK: number;
    if (k === -d || (k !== d && v[k - 1 + offset] < v[k + 1 + offset])) {
      previousK = k + 1;
    } else {
      previousK = k - 1;
    }
    const previousX = v[previousK + offset];
    const previousY = previousX - previousK;
    while (x > previousX && y > previousY) {
      graph.mark(y, x, 'path');
      x -= 1;
      y -= 1;
      script.push(['keep', a[x]]);
    }
    graph.mark(y, x, 'path');
    if (x === previousX) {
      script.push(['insert', b[previousY]]);
    } else {
      script.push(['delete', a[previousX]]);
    }
    x = previousX;
    y = previousY;
  }
  while (x > 0) { // the snake of round 0 runs back to the start
    graph.mark(y, x, 'path');
    x -= 1;
    y -= 1;
    script.push(['keep', a[x]]);
  }
  graph.mark(0, 0, 'path');
  script.reverse();
  return script;
}

/** The shortest edit script from a to b. */
function diff(a: string, b: string, t: Tracer): Edit[] {
  const graph = t.table('edit graph', ['', ...b], ['', ...a]);
  const furthest = t.table('furthest x', ['x'], Array.from({ length: a.length + b.length + 1 }, (_, i) => String(i - b.length)));
  const out = t.text('diff', '');
  const history = shortestEdit(a, b, graph, furthest, t);
  const script = walkBack(a, b, history, graph);
  for (const [action, c] of script) {
    const at = out.size();
    if (action === 'keep') {
      out.append(' ' + c);
    } else if (action === 'delete') {
      out.append('-' + c);
      out.mark(at, 'rejected');
      out.mark(at + 1, 'rejected');
    } else {
      out.append('+' + c);
      out.mark(at, 'done');
      out.mark(at + 1, 'done');
    }
  }
  return script;
}

interface Input {
  a: string;
  b: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Snake');
  t.legend('path', 'Shortest edit path');
  t.legend('rejected', 'Deleted');
  t.legend('done', 'Inserted');
  diff(input.a, input.b, t);
}
