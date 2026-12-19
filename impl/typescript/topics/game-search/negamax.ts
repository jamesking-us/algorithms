// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

const INFINITY = 1_000_000; // beyond any score in a tree

/** A position as the input gives it: its score and the positions one move away. */
interface Spec {
  score: number;
  moves: Spec[];
}

/**
 * A position in the game. `score` is from Max's point of view: the final score where the game
 * ends, and elsewhere an estimate, used when the search has to stop there.
 */
class Position {
  view: TracedNode; // the node on screen; it holds the position's value for the player to move
  score: number;
  maxToMove: boolean;
  moves: Position[] = []; // the positions one move away, in input order
  order: number[] = []; // the order in which to try the moves: the best of the last pass first
  best = -1; // the move found best by the last search of this position
  touched = false; // whether the last pass changed the node on screen

  constructor(view: TracedNode, score: number, maxToMove: boolean) {
    this.view = view;
    this.score = score;
    this.maxToMove = maxToMove;
  }
}

/** Draw a position and everything below it. A node shows its value once searched, and 0 until then. */
function build(spec: Spec, maxToMove: boolean, nodes: TracedNodes, parent: Position | null = null): Position {
  const leaf = spec.moves.length === 0;
  const position = new Position(nodes.create(leaf ? spec.score : 0), spec.score, maxToMove);
  if (parent !== null) {
    parent.view.setChild(String(parent.moves.length), position.view);
    parent.moves.push(position);
  }
  position.view.note(maxToMove ? 'Max' : 'Min');
  spec.moves.forEach((move, k) => {
    build(move, !maxToMove, nodes, position);
    position.order.push(k);
  });
  return position;
}

function bound(value: number): string {
  if (value >= INFINITY) {
    return '+∞';
  }
  if (value <= -INFINITY) {
    return '-∞';
  }
  return String(value);
}

class Negamax {
  t: Tracer;
  searched = 0; // positions looked at, over all passes

  constructor(t: Tracer) {
    this.t = t;
  }

  /**
   * The value of a position for the player to move, looking `depth` moves ahead.
   *
   * Both players maximise their own value, and one player's gain is the other's loss, so a
   * move is worth to the mover the negative of what the position after it is worth to the
   * opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
   */
  value(position: Position, depth: number, alpha: number, beta: number): number {
    this.t.enter('negamax', { depth, alpha: bound(alpha), beta: bound(beta) });
    position.view.mark('active');
    position.touched = true;
    this.searched += 1;
    const sign = position.maxToMove ? 1 : -1;
    if (position.moves.length === 0 || depth === 0) {
      const value = sign * position.score; // the game is over, or the look-ahead is: use the score or the estimate
      position.view.value = value;
      position.view.mark(position.moves.length === 0 ? 'visited' : 'frontier');
      this.t.exit();
      return value;
    }

    let value = -INFINITY;
    for (let tried = 0; tried < position.order.length; tried++) {
      const k = position.order[tried];
      const reply = -this.value(position.moves[k], depth - 1, -beta, -alpha);
      if (reply > value) {
        value = reply;
        position.best = k;
        position.view.value = value;
      }
      alpha = Math.max(alpha, value);
      if (alpha >= beta) {
        if (tried + 1 < position.order.length) {
          this.t.note(`${bound(value)} ≥ beta ${bound(beta)}: the opponent will not allow this. The other moves are pruned`);
          for (const rest of position.order.slice(tried + 1)) {
            prune(position.moves[rest]);
          }
        }
        break;
      }
    }
    // Next time, try the best move first and the others in the order they had.
    const best = position.best;
    position.order = [best, ...position.order.filter((k) => k !== best)];
    position.view.mark('visited');
    this.t.exit();
    return value;
  }
}

/** Rule out a position and everything below it in this pass. */
function prune(position: Position): void {
  position.view.mark('rejected');
  position.touched = true;
  for (const move of position.moves) {
    prune(move);
  }
}

/** Clear what the last pass left on screen. */
function reset(position: Position): void {
  if (position.touched) {
    position.view.mark('idle');
    if (position.moves.length > 0) {
      position.view.value = 0;
    } else {
      position.view.value = position.score;
    }
    position.touched = false;
  }
  for (const move of position.moves) {
    reset(move);
  }
}

/** Forget what earlier passes learned about the order of moves. */
function unordered(position: Position): void {
  position.order = [...position.moves.keys()];
  for (const move of position.moves) {
    unordered(move);
  }
}

/** The moves both players choose from the root on, as far as the last pass looked, marked as the answer. */
function bestLine(root: Position, depth: number): number[] {
  const line: number[] = [];
  let position = root;
  position.view.mark('path');
  while (position.moves.length > 0 && line.length < depth) {
    line.push(position.best);
    position = position.moves[position.best];
    position.view.mark('path');
  }
  return line;
}

/**
 * Search to depth 1, then 2, and so on to `maxDepth`. Each pass tries first the moves the last one found best.
 *
 * Returns the value of the root for Max and the number of positions the last pass looked at.
 */
function iterativeDeepening(root: Position, maxDepth: number, passes: TracedGrid, t: Tracer): [number, number] {
  const search = new Negamax(t);
  let value = 0;
  let cost = 0;
  for (let depth = 1; depth <= maxDepth; depth++) {
    if (depth > 1) {
      reset(root);
      t.note('Search again, one move deeper. Every position tries the best move of the last pass first');
    }
    t.set('depth limit', depth);
    const before = search.searched;
    value = search.value(root, depth, -INFINITY, INFINITY);
    cost = search.searched - before;
    passes.set(depth - 1, 0, value);
    passes.set(depth - 1, 1, root.best + 1);
    passes.set(depth - 1, 2, cost);
  }
  return [value, cost];
}

/**
 * Search a game tree with Max to move at the root.
 *
 * Returns the value, the best line of play, and the number of positions the deepest pass looked
 * at with move ordering from the earlier passes and without it.
 */
export function solve(tree: Spec, maxDepth: number, t: Tracer): [number, number[], number, number] {
  const nodes = t.nodes('tree', 'tree');
  const root = build(tree, true, nodes);
  const depthLabels: string[] = [];
  for (let d = 1; d <= maxDepth; d++) {
    depthLabels.push(`depth ${d}`);
  }
  const passes = t.table('passes', depthLabels, ['value', 'move', 'positions']);
  const [value, cost] = iterativeDeepening(root, maxDepth, passes, t);
  const line = bestLine(root, maxDepth);

  // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
  t.pause();
  unordered(root);
  const plain = new Negamax(t);
  plain.value(root, maxDepth, -INFINITY, INFINITY);
  t.resume();
  t.note(`Max plays move ${line[0] + 1} for ${value}`);
  if (cost <= plain.searched) {
    t.note(
      `With the best moves of the earlier passes first, the depth ${maxDepth} pass looked at ${cost} `
      + `positions; with the moves in input order it would have looked at ${plain.searched}`,
    );
  } else {
    t.note(
      `The depth ${maxDepth} pass looked at ${cost} positions, more than the ${plain.searched} it would `
      + 'have needed with the moves in input order: the shallower passes put a bad move first',
    );
  }
  return [value, line, cost, plain.searched];
}

interface Input {
  tree: Spec;
  depth: number;
}

export function run(input: Input, t: Tracer): void {
  solve(input.tree, input.depth, t);
}
