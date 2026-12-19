// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const INFINITY = 1_000_000.0; // beyond any score in a tree

/** A game tree as the input gives it: a score at a leaf, or the list of positions one move away. */
type Tree = number | Tree[];

/**
 * The positions of a game tree, numbered in the order they are drawn: each parent before its children.
 *
 * `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
 * leaves, which hold the scores the game can end with.
 */
class GameTree {
  kind: string[] = []; // who moves at each position; "leaf" where the game ends
  score: number[] = []; // the score at each leaf (0 elsewhere)
  moves: number[][] = []; // the positions one move away, in input order
  x: number[] = []; // where each position is drawn
  y: number[] = [];
  leaves = 0;
  levels: string[];

  constructor(tree: Tree, levels: string[]) {
    this.levels = levels;
    this.add(tree, 0);
  }

  add(tree: Tree, depth: number): number {
    const position = this.kind.length;
    this.kind.push(depth === this.levels.length ? 'leaf' : this.levels[depth]);
    this.score.push(depth === this.levels.length ? tree as number : 0);
    this.moves.push([]);
    this.x.push(0.0);
    this.y.push(0.08 + 0.84 * depth / this.levels.length);
    if (depth === this.levels.length) {
      this.x[position] = this.leaves; // leaves side by side; rescaled once all are counted
      this.leaves += 1;
      return position;
    }
    for (const subtree of tree as Tree[]) {
      this.moves[position].push(this.add(subtree, depth + 1));
    }
    // A parent sits midway over its first and last child.
    const children = this.moves[position];
    this.x[position] = (this.x[children[0]] + this.x[children[children.length - 1]]) / 2.0;
    return position;
  }

  /** The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves. */
  drawing(): GraphSpec {
    const nodes: GraphSpec['nodes'] = [];
    const edges: number[][] = [];
    for (let position = 0; position < this.kind.length; position++) {
      const x = 0.05 + 0.9 * (this.x[position] + 0.5) / this.leaves;
      const label = this.kind[position] === 'leaf' ? String(this.score[position]) : this.kind[position];
      nodes.push({ label, x, y: this.y[position] });
      for (const move of this.moves[position]) {
        edges.push([position, move]);
      }
    }
    return { directed: true, nodes, edges };
  }
}

function chanceLabel(outcomes: number): string {
  return `1/${outcomes}`;
}

/** A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6. */
function shown(value: number): string {
  const hundredths = value < 0 ? Math.trunc(-value * 100.0 + 0.5) : Math.trunc(value * 100.0 + 0.5);
  const sign = value < 0 && hundredths > 0 ? '-' : '';
  const whole = Math.floor(hundredths / 100);
  const rest = hundredths % 100;
  if (rest === 0) {
    return `${sign}${whole}`;
  }
  if (rest % 10 === 0) {
    return `${sign}${whole}.${Math.floor(rest / 10)}`;
  }
  return `${sign}${whole}.${Math.floor(rest / 10)}${rest % 10}`;
}

class Expectimax {
  game: GameTree;
  graph: TracedGraph;
  table: TracedGrid; // the value of each move at the root, filled in as it is found
  best: number[]; // the move chosen at each max or min position

  constructor(game: GameTree, graph: TracedGraph, table: TracedGrid) {
    this.game = game;
    this.graph = graph;
    this.table = table;
    this.best = new Array<number>(game.kind.length).fill(-1);
  }

  /** The score expected from here when Max and Min choose their best moves and chance moves are fair dice. */
  value(position: number): number {
    const game = this.game;
    const graph = this.graph;
    graph.markNode(position, 'active');
    const kind = game.kind[position];
    let value: number;
    if (kind === 'leaf') {
      value = game.score[position];
    } else if (kind === 'chance') {
      let total = 0.0;
      for (const outcome of graph.neighbors(position)) {
        total += this.value(outcome);
      }
      // Every outcome is equally likely, so the expected score is the average.
      value = total / game.moves[position].length;
    } else {
      value = kind === 'max' ? -INFINITY : INFINITY;
      let k = 0;
      for (const move of graph.neighbors(position)) {
        const reply = this.value(move);
        if (position === 0) {
          this.table.setReal(k, 0, reply);
        }
        if (kind === 'max' ? reply > value : reply < value) {
          value = reply;
          this.best[position] = k;
        }
        k += 1;
      }
    }
    if (kind !== 'leaf') {
      graph.setValue(position, value);
    }
    graph.markNode(position, 'visited');
    return value;
  }
}

/** Minimax on the same tree: every chance move is assumed to go as badly for Max as it can. */
function worstCase(game: GameTree, position: number): number {
  const kind = game.kind[position];
  if (kind === 'leaf') {
    return game.score[position];
  }
  let value = kind !== 'max' ? INFINITY : -INFINITY;
  for (const move of game.moves[position]) {
    const reply = worstCase(game, move);
    if (kind === 'max' ? reply > value : reply < value) {
      value = reply;
    }
  }
  return value;
}

/**
 * Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
 *
 * Returns the expectimax value and move, then the minimax value and move.
 */
export function solve(tree: Tree, levels: string[], t: Tracer): [number, number, number, number] {
  const game = new GameTree(tree, levels);
  const graph = t.graph('tree', game.drawing());
  for (let position = 0; position < game.kind.length; position++) {
    if (game.kind[position] === 'chance') {
      for (const outcome of game.moves[position]) {
        graph.labelEdge(position, outcome, chanceLabel(game.moves[position].length));
      }
    }
  }
  const rootMoves = game.moves[0];
  const table = t.table('root moves', rootMoves.map((_, k) => `move ${k + 1}`), ['expectimax', 'minimax']);

  const search = new Expectimax(game, graph, table);
  const expected = search.value(0);
  const choice = search.best[0];

  // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
  let cautious = 0;
  let sure = -INFINITY;
  rootMoves.forEach((move, k) => {
    const guaranteed = worstCase(game, move);
    table.setReal(k, 1, guaranteed);
    if (guaranteed > sure) {
      sure = guaranteed;
      cautious = k;
    }
  });

  table.mark(choice, 0, 'path');
  table.mark(cautious, 1, 'path');
  graph.markNode(0, 'path');
  graph.markEdge(0, rootMoves[choice], 'path');
  graph.markNode(rootMoves[choice], 'path');
  if (choice === cautious) {
    t.note(
      `Both agree on move ${choice + 1}: it has the best average, ${shown(expected)}, `
      + `and the best guaranteed score, ${shown(sure)}`,
    );
  } else {
    t.note(
      `Expectimax plays move ${choice + 1} for an average of ${shown(expected)}. Minimax, which `
      + `expects the worst from every roll, would play move ${cautious + 1} for a sure ${shown(sure)}`,
    );
  }
  return [expected, choice, sure, cautious];
}

interface Input {
  tree: Tree;
  levels: string[];
}

export function run(input: Input, t: Tracer): void {
  solve(input.tree, input.levels, t);
}
