// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
import type { TracedArray, Tracer } from '#algoviz';

const NOBODY = -1; // a node whose runs are all used up

function runName(r: number): string {
  return 'run ' + String.fromCharCode('A'.charCodeAt(0) + r);
}

/**
 * A winner tree over k sorted runs, stored as a binary heap is.
 *
 * Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
 * node holds the winner of the match between its two children, the smaller value, so the root
 * holds the smallest head of all. The number of leaves is k rounded up to a power of two;
 * the extra leaves hold runs that are empty from the start.
 */
export class TournamentTree {
  private readonly t: Tracer;
  private readonly k: number;
  private readonly leaves: number;
  private readonly runs: TracedArray[];
  private readonly cursor: number[]; // the position of each run's head
  private readonly tree: TracedArray;
  private readonly who: number[]; // which run each node's value came from
  private readonly total: number;
  private readonly output: TracedArray;
  private marked: number[] = []; // tree nodes the last replay marked

  constructor(t: Tracer, runs: readonly number[][]) {
    this.t = t;
    this.k = runs.length;
    let leaves = 1;
    while (leaves < this.k) {
      leaves *= 2;
    }
    this.leaves = leaves;
    this.runs = runs.map((run, r) => t.array(runName(r), run));
    this.cursor = new Array<number>(this.k).fill(0);
    this.tree = t.array('tree', new Array<number>(2 * this.leaves - 1).fill(0), 'heap');
    this.tree.range('heap', 0, 2 * this.leaves - 2);
    this.who = new Array<number>(2 * this.leaves - 1).fill(NOBODY);
    this.total = runs.reduce((sum, run) => sum + run.length, 0);
    this.output = t.array('output', new Array<number>(this.total).fill(0));
    this.output.extent(0, this.total);
  }

  /** Put each run's head in its leaf, then play every match from the bottom level up. */
  build(): void {
    this.t.note('Each leaf takes the head of its run');
    for (let r = 0; r < this.leaves; r++) {
      this.loadLeaf(r);
    }
    this.t.note('Play every match, from the last inner node back to the root: the smaller value wins');
    for (let node = this.leaves - 2; node >= 0; node--) {
      this.play(node);
    }
  }

  /** Output the root's value, take the next value from its run, and replay the matches on that leaf's path. */
  merge(): number[] {
    const merged: number[] = [];
    while (this.who[0] !== NOBODY) {
      const winner = this.who[0];
      const value = this.tree.get(0);
      this.output.set(merged.length, value);
      merged.push(value);
      this.runs[winner].mark(this.cursor[winner], 'done');
      this.cursor[winner] += 1;
      this.clearMarks();
      this.t.set('winner', runName(winner));
      const leaf = this.leaves - 1 + winner;
      this.loadLeaf(winner);
      let node = leaf;
      while (node > 0) { // only the matches on the path from this leaf can change
        node = Math.floor((node - 1) / 2);
        this.mark(node);
        this.play(node);
      }
    }
    this.clearMarks();
    this.t.note('Every run is used up: the merge is complete');
    return merged;
  }

  /** Leaf r takes the head of run r, or is out of the game if the run is used up. */
  private loadLeaf(r: number): void {
    const leaf = this.leaves - 1 + r;
    if (r < this.k && this.cursor[r] < this.runs[r].size()) {
      this.runs[r].pointer('head', this.cursor[r]);
      const head = this.runs[r].get(this.cursor[r]);
      this.tree.set(leaf, head);
      this.who[leaf] = r;
    } else {
      if (r < this.k) {
        this.runs[r].pointer('head', -1);
      }
      this.who[leaf] = NOBODY;
      this.tree.set(leaf, 0);
      this.tree.mark(leaf, 'rejected');
    }
  }

  /** The match at an inner node: the smaller of its children's values goes up; on a tie the left one. */
  private play(node: number): void {
    const left = 2 * node + 1;
    const right = 2 * node + 2;
    if (this.who[left] === NOBODY && this.who[right] === NOBODY) {
      this.who[node] = NOBODY;
      this.tree.set(node, 0);
      this.tree.mark(node, 'rejected');
      return;
    }
    let winner: number;
    if (this.who[right] === NOBODY) {
      winner = left; // a walkover: the right side has no runs left
    } else if (this.who[left] === NOBODY) {
      winner = right;
    } else if (this.tree.less(right, left)) {
      winner = right;
    } else {
      winner = left;
    }
    this.who[node] = this.who[winner];
    const value = this.tree.get(winner);
    this.tree.set(node, value);
  }

  private mark(node: number): void {
    this.tree.mark(node, 'active');
    this.marked.push(node);
  }

  /** Unmark the path the last replay walked, except nodes that are out of the game. */
  private clearMarks(): void {
    for (const node of this.marked) {
      if (this.who[node] !== NOBODY) {
        this.tree.mark(node, 'idle');
      }
    }
    this.marked = [];
  }
}

export function run(input: { runs: number[][] }, t: Tracer): void {
  const tree = new TournamentTree(t, input.runs);
  tree.build();
  tree.merge();
}
