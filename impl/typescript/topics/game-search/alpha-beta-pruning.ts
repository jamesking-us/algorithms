// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const INFINITY = 1_000_000; // beyond any score in a tree

/** A game tree as the input gives it: a score at a leaf, or the list of positions one move away. */
type Tree = number | Tree[];

/** A position in the game: a leaf with a score, or a choice between moves. */
class Position {
  view: TracedNode; // the node on screen; it holds the position's value once that is known
  moves: Position[] = []; // the positions one move away, in input order
  best = -1; // the move the player whose turn it is should choose

  constructor(view: TracedNode) {
    this.view = view;
  }
}

/** Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one. */
function build(tree: Tree, depth: number, maximizing: boolean, nodes: TracedNodes, parent: Position | null = null): Position {
  const leaf = depth === 0;
  const position = new Position(nodes.create(leaf ? tree as number : 0));
  if (parent !== null) {
    parent.view.setChild(String(parent.moves.length), position.view);
    parent.moves.push(position);
  }
  if (!leaf) {
    position.view.note(maximizing ? 'max' : 'min');
    for (const subtree of tree as Tree[]) {
      build(subtree, depth - 1, !maximizing, nodes, position);
    }
  }
  return position;
}

function countLeaves(position: Position): number {
  if (position.moves.length === 0) {
    return 1;
  }
  return position.moves.reduce((total, move) => total + countLeaves(move), 0);
}

/** A bound as text. The infinities stand for 'no bound yet'. */
function bound(value: number): string {
  if (value >= INFINITY) {
    return '+∞';
  }
  if (value <= -INFINITY) {
    return '-∞';
  }
  return String(value);
}

function window(alpha: number, beta: number): string {
  return `α=${bound(alpha)} β=${bound(beta)}`;
}

class AlphaBeta {
  t: Tracer;
  leaves = 0; // how many leaf scores have been looked at

  constructor(t: Tracer) {
    this.t = t;
  }

  /**
   * The minimax value of a position, exact whenever it lies strictly between alpha and beta.
   *
   * Alpha is the score Max can already be sure of from the moves tried on the way down, and
   * beta the score Min can be sure of. Outside that window only a bound is returned.
   */
  value(position: Position, maximizing: boolean, alpha: number, beta: number): number {
    this.t.enter('alphabeta', { turn: maximizing ? 'max' : 'min', alpha: bound(alpha), beta: bound(beta) });
    position.view.mark('active');
    if (position.moves.length === 0) {
      const value = position.view.value; // the game ends here, or the look-ahead does: the score is given
      this.leaves += 1;
      this.t.set('leaves evaluated', this.leaves);
      position.view.mark('visited');
      this.t.exit();
      return value;
    }

    const low = alpha; // the window on arrival
    const high = beta;
    position.view.note(window(alpha, beta));
    let value = maximizing ? -INFINITY : INFINITY;
    for (let k = 0; k < position.moves.length; k++) {
      const move = position.moves[k];
      const reply = this.value(move, !maximizing, alpha, beta);
      if (maximizing ? reply > value : reply < value) {
        value = reply;
        position.best = k;
        position.view.value = value;
      }
      if (maximizing && value > alpha) {
        alpha = value;
        position.view.note(window(alpha, beta));
      }
      if (!maximizing && value < beta) {
        beta = value;
        position.view.note(window(alpha, beta));
      }
      if (alpha >= beta) {
        if (k + 1 < position.moves.length) {
          const other = maximizing ? 'Min' : 'Max';
          this.t.note(
            `beta ${bound(beta)} ≤ alpha ${bound(alpha)}: ${other} already has a choice at least as good `
            + 'higher up and will not let play come here. The moves not yet tried are pruned',
          );
          for (const rest of position.moves.slice(k + 1)) {
            prune(rest);
          }
        }
        break;
      }
    }

    // Inside the window the value is exact; at or beyond an edge it is only a bound.
    if (value <= low) {
      position.view.note(`≤${value}`);
    } else if (value >= high) {
      position.view.note(`≥${value}`);
    } else {
      position.view.note('');
    }
    position.view.mark('visited');
    this.t.exit();
    return value;
  }
}

/** Rule out a position and everything below it: none of it will be looked at. */
function prune(position: Position): void {
  position.view.mark('rejected');
  for (const move of position.moves) {
    prune(move);
  }
}

/** The moves both players choose from the root on, marked as the answer. */
function bestLine(root: Position): number[] {
  const line: number[] = [];
  let position = root;
  position.view.mark('path');
  while (position.moves.length > 0) {
    line.push(position.best);
    position = position.moves[position.best];
    position.view.mark('path');
  }
  return line;
}

/**
 * Evaluate a game tree with Max to move at the root.
 *
 * Returns its value, the best line of play and the number of leaves that had to be looked at.
 */
export function solve(tree: Tree, depth: number, t: Tracer): [number, number[], number] {
  const nodes = t.nodes('tree', 'tree');
  const root = build(tree, depth, true, nodes);
  const search = new AlphaBeta(t);
  const value = search.value(root, true, -INFINITY, INFINITY);
  const line = bestLine(root);
  const total = countLeaves(root);
  t.note(
    `Max should play move ${line[0] + 1} for a score of ${value}. Alpha-beta looked at ${search.leaves} `
    + `of the ${total} leaves; minimax looks at all ${total} and gives the same answer`,
  );
  return [value, line, search.leaves];
}

interface Input {
  tree: Tree;
  depth: number;
}

export function run(input: Input, t: Tracer): void {
  solve(input.tree, input.depth, t);
}
