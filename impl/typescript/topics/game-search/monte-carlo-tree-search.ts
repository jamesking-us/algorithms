// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
import { Prng, fmath, type TracedNode, type TracedNodes, type Tracer } from '#algoviz';

const PLAYERS = ['A', 'B']; // A moves first

/** A node of the search tree: a pile of stones, and how the games played through it went. */
class Position {
  view: TracedNode;
  stones: number;
  mover: number; // who made the move that led here: 0 for A, 1 for B
  parent: Position | null;
  children: Position[] = []; // children[k] is the position after taking k + 1 stones
  visits = 0; // the games that passed through this position
  wins = 0; // those of them that `mover` won

  constructor(view: TracedNode, stones: number, mover: number, parent: Position | null) {
    this.view = view;
    this.stones = stones;
    this.mover = mover;
    this.parent = parent;
  }
}

/** Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let root = Math.max(1.0, x);
  for (let i = 0; i < 24; i++) {
    root = 0.5 * (root + x / root);
  }
  return root;
}

/** Search for the best first move in Nim: take 1 to `maxTake` stones, whoever takes the last one wins. */
class TreeSearch {
  maxTake: number;
  exploration: number;
  prng: Prng;
  t: Tracer;
  tree: TracedNodes;
  root: Position;

  constructor(stones: number, maxTake: number, exploration: number, prng: Prng, t: Tracer) {
    this.maxTake = maxTake;
    this.exploration = exploration;
    this.prng = prng;
    this.t = t;
    this.tree = t.nodes('tree', 'tree');
    this.root = new Position(this.tree.create(stones), stones, 1, null); // as if B had just moved: A is to move
    this.root.view.note('0/0');
  }

  /** UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little. */
  score(child: Position): number {
    const won = child.wins / child.visits;
    const bonus = squareRoot(fmath.log(child.parent!.visits) / child.visits);
    return won + this.exploration * bonus;
  }

  /** Walk down from the root by the best score until a position that still has a move to try, or the end. */
  select(): Position {
    let position = this.root;
    let stones = position.view.value;
    while (stones > 0 && position.children.length === Math.min(this.maxTake, stones)) {
      const moves = position.children.length;
      let best = position.children[0];
      let bestScore = 0.0;
      for (let take = 1; take <= moves; take++) {
        const child = position.children[take - 1];
        const score = this.score(child);
        this.t.set(`score of taking ${take}`, score);
        if (take === 1 || score > bestScore) {
          best = child;
          bestScore = score;
        }
      }
      position = best;
      stones = position.view.value;
      for (let take = 1; take <= moves; take++) {
        this.t.set(`score of taking ${take}`, null);
      }
    }
    return position;
  }

  /** Add the position after the first move not tried yet. */
  expand(position: Position): Position {
    const take = position.children.length + 1;
    const stones = position.stones - take;
    const child = new Position(this.tree.create(stones), stones, 1 - position.mover, position);
    position.children.push(child);
    position.view.setChild(String(take), child.view);
    return child;
  }

  /** Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B. */
  playout(position: Position): number {
    let stones = position.stones;
    let player = position.mover;
    if (stones === 0) {
      this.t.note(`The game is over here: ${PLAYERS[player]} took the last stone and wins`);
      return player;
    }
    let story = `A random game from here (${stones} left):`;
    while (stones > 0) {
      player = 1 - player;
      const take = 1 + this.prng.nextInt(Math.min(this.maxTake, stones));
      stones -= take;
      story += ` ${PLAYERS[player]} takes ${take}`;
      story += stones > 0 ? ',' : ' and wins';
    }
    this.t.note(story);
    return player;
  }

  /** Count the game in every position from the new one back up to the root. */
  backUp(position: Position | null, winner: number): void {
    while (position !== null) {
      position.visits += 1;
      if (position.mover === winner) {
        position.wins += 1;
      }
      position.view.note(`${position.wins}/${position.visits}`);
      position = position.parent;
    }
  }

  /**
   * Run the four steps `iterations` times. Returns how many stones the most visited first move takes.
   *
   * The first `shown` iterations are recorded in full. After that the walk down the tree and
   * the random game are not recorded, only the new node and the counts that change.
   */
  search(iterations: number, shown: number): number {
    const t = this.t;
    for (let iteration = 1; iteration <= iterations; iteration++) {
      t.set('iteration', iteration);
      if (iteration > shown) {
        t.pause();
      }
      let leaf = this.select();
      t.resume(); // a node must never be added unseen
      if (leaf.stones > 0) {
        leaf = this.expand(leaf);
      }
      if (iteration > shown) {
        t.pause();
      }
      const winner = this.playout(leaf);
      t.resume();
      this.backUp(leaf, winner);
      if (iteration === shown && iteration < iterations) {
        t.note(
          'Later iterations repeat these four steps. '
          + 'From here on only the new node and the counts that change are shown',
        );
      }
    }

    let best = this.root.children[0];
    for (const child of this.root.children) {
      if (child.visits > best.visits) {
        best = child;
      }
    }
    const take = this.root.stones - best.stones;
    this.root.view.mark('path');
    best.view.mark('path');
    t.note(
      `The search chooses to take ${take}: ${best.visits} of the ${iterations} games `
      + `started with that move, and A won ${best.wins} of them`,
    );
    return take;
  }
}

interface Input {
  stones: number;
  max_take: number;
  exploration: number;
  seed: number;
  iterations: number;
  shown: number;
}

export function run(input: Input, t: Tracer): void {
  const search = new TreeSearch(input.stones, input.max_take, input.exploration, new Prng(input.seed), t);
  search.search(input.iterations, input.shown);
}
