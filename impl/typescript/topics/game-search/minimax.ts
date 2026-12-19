// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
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

class Minimax {
  t: Tracer;
  leaves = 0; // how many leaf scores have been looked at

  constructor(t: Tracer) {
    this.t = t;
  }

  /** The score the game ends with from here if both players always choose their best move. */
  value(position: Position, maximizing: boolean): number {
    this.t.enter('minimax', { turn: maximizing ? 'max' : 'min' });
    position.view.mark('active');
    let value: number;
    if (position.moves.length === 0) {
      value = position.view.value; // the game ends here, or the look-ahead does: the score is given
      this.leaves += 1;
      this.t.set('leaves evaluated', this.leaves);
    } else {
      value = maximizing ? -INFINITY : INFINITY;
      position.moves.forEach((move, k) => {
        const reply = this.value(move, !maximizing);
        if (maximizing ? reply > value : reply < value) {
          value = reply;
          position.best = k;
        }
      });
      position.view.value = value;
    }
    position.view.mark('visited');
    this.t.exit();
    return value;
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

/** Evaluate a game tree with Max to move at the root. Returns its value and the best line of play. */
export function solve(tree: Tree, depth: number, t: Tracer): [number, number[]] {
  const nodes = t.nodes('tree', 'tree');
  const root = build(tree, depth, true, nodes);
  const value = new Minimax(t).value(root, true);
  const line = bestLine(root);
  t.note(`Max should play move ${line[0] + 1}: with best play on both sides the game ends at ${value}`);
  return [value, line];
}

interface Input {
  tree: Tree;
  depth: number;
}

export function run(input: Input, t: Tracer): void {
  solve(input.tree, input.depth, t);
}
