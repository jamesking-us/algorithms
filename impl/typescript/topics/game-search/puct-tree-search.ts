// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
import { Prng, type TracedNode, type TracedNodes, type Tracer } from '#algoviz';

/** Newton's method, written out so that every language computes the same digits: start above the
 * root and step down until the steps stop getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let root = x > 1.0 ? x : 1.0;
  while (true) {
    const closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

/** A number between 0 and 1 to two decimal places. */
function twoPlaces(value: number): string {
  const hundredths = Math.trunc(value * 100.0 + 0.5);
  return `${Math.floor(hundredths / 100)}.${Math.floor(hundredths / 10) % 10}${hundredths % 10}`;
}

interface NodeSpec {
  parent: number;
  move: string;
  prior: number;
  score: number;
}

/** A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more
 * move and carries the prior probability of that move; a node with no moves is a finished line and
 * carries its score, between 0 and 1. */
class Puzzle {
  readonly parent: number[];
  readonly name: string[];
  readonly prior: number[];
  readonly score: number[];
  readonly moves: number[][];

  constructor(nodes: NodeSpec[]) {
    this.parent = nodes.map((node) => node.parent);
    this.name = nodes.map((node) => node.move);
    this.prior = nodes.map((node) => node.prior);
    this.score = nodes.map((node) => node.score);
    this.moves = nodes.map(() => []);
    for (let node = 1; node < nodes.length; node++) {
      this.moves[this.parent[node]].push(node);
    }
  }

  /** The best score reachable from a node and the moves that reach it, by trying every line. */
  bestLine(node: number): [number, number[]] {
    if (this.moves[node].length === 0) {
      return [this.score[node], []];
    }
    let bestScore = -1.0;
    let best: number[] = [];
    for (const move of this.moves[node]) {
      const [score, line] = this.bestLine(move);
      if (score > bestScore) {
        bestScore = score;
        best = [move, ...line];
      }
    }
    return [bestScore, best];
  }
}

/** The search tree: for every position reached so far, how often it was visited and what the
 * simulations through it scored in total. */
class PuctSearch {
  readonly puzzle: Puzzle;
  readonly exploration: number;
  readonly prng: Prng;
  readonly t: Tracer;
  readonly visits: number[];
  readonly total: number[];
  readonly expanded: boolean[];
  readonly changed: boolean[]; // visited since its note was last written
  readonly tree: TracedNodes;
  readonly view: (TracedNode | null)[];

  constructor(puzzle: Puzzle, exploration: number, prng: Prng, t: Tracer) {
    this.puzzle = puzzle;
    this.exploration = exploration;
    this.prng = prng;
    this.t = t;
    const count = puzzle.parent.length;
    this.visits = new Array<number>(count).fill(0);
    this.total = new Array<number>(count).fill(0.0);
    this.expanded = new Array<boolean>(count).fill(false);
    this.changed = new Array<boolean>(count).fill(false);
    this.tree = t.nodes('tree', 'tree');
    this.view = new Array<TracedNode | null>(count).fill(null);
    this.view[0] = this.tree.create(0, 'start');
  }

  /** The average score of the simulations through a node; 0 for a node not visited yet. */
  mean(node: number): number {
    return this.visits[node] > 0 ? this.total[node] / this.visits[node] : 0.0;
  }

  /** What the search knows about a move plus what it is still owed: the mean so far, and a bonus
   * that is proportional to the prior and shrinks each time the move is visited. */
  puct(node: number): number {
    const parent = this.puzzle.parent[node];
    const bonus = (this.puzzle.prior[node] * squareRoot(this.visits[parent])) / (1 + this.visits[node]);
    return this.mean(node) + this.exploration * bonus;
  }

  /** Walk down from the start by the highest PUCT score until a position not expanded yet, or a
   * finished line. Returns the positions passed through. */
  select(): number[] {
    let node = 0;
    const path = [0];
    while (this.expanded[node] && this.puzzle.moves[node].length > 0) {
      const moves = this.puzzle.moves[node];
      let best = moves[0];
      let bestScore = 0.0;
      for (const move of moves) {
        const score = this.puct(move);
        this.t.set(`PUCT of ${this.puzzle.name[move]}`, Math.trunc(score * 100.0 + 0.5) / 100.0);
        if (move === moves[0] || score > bestScore) {
          best = move;
          bestScore = score;
        }
      }
      for (const move of moves) {
        this.t.set(`PUCT of ${this.puzzle.name[move]}`, null);
      }
      node = best;
      this.view[node]!.mark('active');
      path.push(node);
    }
    return path;
  }

  /** Add a child for every move from the position, each labelled with its prior. */
  expand(node: number): void {
    const moves = this.puzzle.moves[node];
    for (let k = 0; k < moves.length; k++) {
      const move = moves[k];
      const label = `${this.puzzle.name[move]} ${Math.trunc(this.puzzle.prior[move] * 100.0 + 0.5)}%`;
      const child = this.tree.create(0, label);
      this.view[move] = child;
      this.view[node]!.setChild(String(k), child);
    }
    this.expanded[node] = true;
  }

  /** Finish the line from a position with random moves and return its score. */
  playout(node: number): number {
    if (this.puzzle.moves[node].length === 0) {
      this.t.note(`${this.puzzle.name[node]} is a finished line: it scores ${twoPlaces(this.puzzle.score[node])}`);
      return this.puzzle.score[node];
    }
    let story = `A random playout from ${this.puzzle.name[node]}:`;
    while (this.puzzle.moves[node].length > 0) {
      const moves = this.puzzle.moves[node];
      node = moves[this.prng.nextInt(moves.length)];
      story += ` ${this.puzzle.name[node]}`;
    }
    this.t.note(`${story}, which scores ${twoPlaces(this.puzzle.score[node])}`);
    return this.puzzle.score[node];
  }

  /** Count the simulation, and add its score, in every position on the way down. */
  backUp(path: number[], value: number): void {
    for (const node of path) {
      this.visits[node] += 1;
      this.total[node] += value;
      this.changed[node] = true;
    }
  }

  /** Write visits and mean score beside every node that has been visited since the last time.
   * A finished line scores the same every time, so only its visits are written. */
  writeNotes(): void {
    for (let node = 0; node < this.visits.length; node++) {
      if (this.changed[node]) {
        this.changed[node] = false;
        if (this.puzzle.moves[node].length > 0) {
          this.view[node]!.note(`${this.visits[node]}x ${twoPlaces(this.mean(node))}`);
        } else {
          this.view[node]!.note(`${this.visits[node]}x`);
        }
      }
    }
  }

  /** Run the simulations and return the first move visited most. The first `shown` are recorded in
   * full; after that only new nodes are, and the counts are brought up to date every `reportEvery`. */
  search(simulations: number, shown: number, reportEvery: number): number {
    const t = this.t;
    for (let simulation = 1; simulation <= simulations; simulation++) {
      if (simulation <= shown || simulation % reportEvery === 0 || simulation === simulations) {
        t.set('simulation', simulation);
      }
      if (simulation > shown) {
        t.pause();
      }
      const path = this.select();
      const leaf = path[path.length - 1];
      t.resume(); // a node must never be added unseen
      if (this.puzzle.moves[leaf].length > 0 && !this.expanded[leaf]) {
        this.expand(leaf);
      }
      if (simulation > shown) {
        t.pause();
      }
      const value = this.playout(leaf);
      t.resume();
      this.backUp(path, value);
      if (simulation <= shown) {
        for (const node of path) {
          if (node !== 0) {
            this.view[node]!.mark('idle');
          }
        }
      }
      if (simulation <= shown || simulation % reportEvery === 0 || simulation === simulations) {
        this.writeNotes();
      }
      if (simulation === shown && simulation < simulations) {
        t.note(
          'Later simulations repeat these steps. From here on only new nodes are shown as they ' +
            `appear, and the counts are brought up to date every ${reportEvery} simulations`,
        );
      }
    }

    const moves = this.puzzle.moves[0];
    let chosen = moves[0];
    for (const move of moves) {
      if (this.visits[move] > this.visits[chosen]) {
        chosen = move;
      }
    }
    return chosen;
  }
}

interface Input {
  nodes: NodeSpec[];
  exploration: number;
  seed: number;
  simulations: number;
  shown: number;
  report_every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'The path of this simulation');
  t.legend('path', 'Chosen move');
  t.legend('target', 'Best line');
  const puzzle = new Puzzle(input.nodes);
  const search = new PuctSearch(puzzle, input.exploration, new Prng(input.seed), t);
  const chosen = search.search(input.simulations, input.shown, input.report_every);
  search.view[chosen]!.mark('path');
  const [bestScore, line] = puzzle.bestLine(0);
  for (const node of line) {
    const view = search.view[node];
    if (view !== null && node !== chosen) {
      view.mark('target');
    }
  }
  const names = line.map((node) => puzzle.name[node]).join(' ');
  const verdict = line[0] === chosen ? 'The search found its first move' : 'The search chose a different first move';
  t.note(
    `The search chooses ${puzzle.name[chosen]}, visited ${search.visits[chosen]} times in ` +
      `${input.simulations} simulations. Trying every line shows the best is ${names}, which scores ` +
      `${twoPlaces(bestScore)}. ${verdict}`,
  );
}
