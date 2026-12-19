// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

/** Disjoint sets over 0..count-1, with union by size and path compression. */
class UnionFind {
  parent: number[];
  size: number[];

  constructor(count: number) {
    this.parent = Array.from({ length: count }, (_, i) => i);
    this.size = new Array<number>(count).fill(1);
  }

  find(x: number): number {
    let root = x;
    while (this.parent[root] !== root) {
      root = this.parent[root];
    }
    while (x !== root) {
      // path compression: point every node passed straight at the root
      const above = this.parent[x];
      this.parent[x] = root;
      x = above;
    }
    return root;
  }

  union(a: number, b: number): void {
    let rootA = this.find(a);
    let rootB = this.find(b);
    if (rootA === rootB) {
      return;
    }
    if (this.size[rootA] > this.size[rootB]) {
      [rootA, rootB] = [rootB, rootA];
    }
    this.parent[rootA] = rootB; // the smaller tree goes under the larger
    this.size[rootB] += this.size[rootA];
  }
}

/** The sites above, right of, below and left of this one. */
function neighbours(site: number, n: number): number[] {
  const r = Math.floor(site / n);
  const c = site % n;
  const steps: [number, number][] = [[r - 1, c], [r, c + 1], [r + 1, c], [r, c - 1]];
  const result: number[] = [];
  for (const [nr, nc] of steps) {
    if (0 <= nr && nr < n && 0 <= nc && nc < n) {
      result.push(nr * n + nc);
    }
  }
  return result;
}

/** Water reaches `site`: let it run on into every open site joined to it that is not yet full. */
function fill(grid: TracedGrid, n: number, isOpen: boolean[], full: boolean[], site: number): void {
  const stack = [site];
  full[site] = true;
  while (stack.length > 0) {
    const here = stack.pop()!;
    grid.mark(Math.floor(here / n) + 1, here % n, 'visited');
    for (const other of neighbours(here, n)) {
      if (isOpen[other] && !full[other]) {
        full[other] = true;
        stack.push(other);
      }
    }
  }
}

/** Open sites in the given order until the system percolates. Returns how many were opened.
 *
 * Site s is row s // n and column s % n of the n-by-n system, drawn one row lower on the grid:
 * the grid's first and last rows are the virtual top and bottom. */
function percolate(grid: TracedGrid, t: Tracer, n: number, order: number[]): number {
  const top = n * n;
  const bottom = n * n + 1;
  const sets = new UnionFind(n * n + 2);
  const isOpen = new Array<boolean>(n * n).fill(false);
  const full = new Array<boolean>(n * n).fill(false);
  for (let c = 0; c < n; c++) {
    grid.mark(0, c, 'visited');
    grid.mark(n + 1, c, 'target');
  }
  let opened = 0;
  for (const site of order) {
    isOpen[site] = true;
    opened++;
    grid.mark(Math.floor(site / n) + 1, site % n, 'frontier');
    t.set('open sites', opened);
    if (site < n) {
      sets.union(site, top);
    }
    if (site >= n * (n - 1)) {
      sets.union(site, bottom);
    }
    for (const other of neighbours(site, n)) {
      if (isOpen[other]) {
        sets.union(site, other);
      }
    }
    if (sets.find(site) === sets.find(top)) {
      fill(grid, n, isOpen, full, site);
    }
    if (sets.find(top) === sets.find(bottom)) {
      for (let c = 0; c < n; c++) {
        grid.mark(n + 1, c, 'visited');
      }
      t.set('fraction open', opened / (n * n));
      t.note(`The virtual top and bottom are in one set: the system percolates with ${opened} of ${n * n} sites open.`);
      return opened;
    }
  }
  return opened;
}

interface Input {
  grid: GridSpec;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const grid = t.grid('sites', input.grid);
  const n = grid.cols();
  const order = Array.from({ length: n * n }, (_, i) => i);
  new Prng(input.seed).shuffle(order);
  percolate(grid, t, n, order);
}
