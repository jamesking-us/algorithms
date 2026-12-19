// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

// For the player to move.
const UNKNOWN = 0;
const WON = 1;
const LOST = 2;

/** The outcome of every position of the game graph `g`, whose edges are the moves. */
function solve(g: TracedGraph, t: Tracer): number[] {
  const n = g.size();
  const predecessors: number[][] = []; // the positions with a move to each one
  for (let u = 0; u < n; u++) {
    predecessors.push([]);
  }
  const unresolved = new Array<number>(n).fill(0); // moves from each position not yet known to lead to a won position
  for (const { u, v } of g.edges()) {
    predecessors[v].push(u);
    unresolved[u] += 1;
  }
  const outcome = new Array<number>(n).fill(UNKNOWN);
  const resolved = t.queue('resolved', 'game');
  for (let u = 0; u < n; u++) {
    g.setValue(u, unresolved[u]);
    if (unresolved[u] === 0) {
      // no move at all: the player to move has lost
      outcome[u] = LOST;
      g.markNode(u, 'rejected');
      resolved.push(u);
    }
  }
  while (!resolved.empty()) {
    const v = resolved.pop();
    for (const u of predecessors[v]) {
      if (outcome[u] !== UNKNOWN) {
        continue;
      }
      g.inspect(u, v);
      if (outcome[v] === LOST) {
        // u can move to v and leave the opponent lost
        outcome[u] = WON;
        g.markNode(u, 'done');
        g.markEdge(u, v, 'path');
        g.setValue(u, null);
        resolved.push(u);
      } else {
        // this move hands the opponent a win: one fewer move left to try
        unresolved[u] -= 1;
        g.setValue(u, unresolved[u]);
        if (unresolved[u] === 0) {
          outcome[u] = LOST;
          g.markNode(u, 'rejected');
          resolved.push(u);
        }
      }
    }
  }
  let draws = 0;
  for (let u = 0; u < n; u++) {
    if (outcome[u] === UNKNOWN) {
      g.markNode(u, 'frontier');
      draws += 1;
    }
  }
  if (draws > 0) {
    t.note(`${draws} positions are never labelled: each keeps a move that avoids losing, so they are draws`);
  } else {
    t.note('Every position is labelled won or lost: this game has no draws');
  }
  return outcome;
}

interface Input {
  graph: GraphSpec;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Won for the mover');
  t.legend('rejected', 'Lost for the mover');
  t.legend('frontier', 'Draw');
  t.legend('path', 'Winning move');
  solve(t.graph('game', input.graph), t);
}
