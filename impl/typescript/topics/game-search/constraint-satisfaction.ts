// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** Give every region one of the colours so that no two regions that share a border match. */
class MapColouring {
  t: Tracer;
  borders: TracedGraph;
  colours: number; // how many colours there are; on screen they are numbered from 1
  mrv: boolean; // choose the region with the fewest colours left, not the first uncoloured one
  ac3: boolean; // after each choice run AC-3, not just forward checking
  neighbours: number[][];
  colour: number[]; // the colour given to each region, or -1
  // allowed[region][c]: can the region still take colour c, given the regions coloured so far?
  allowed: boolean[][];
  domains: TracedGrid;
  backtracks = 0; // how many choices have been undone

  constructor(borders: TracedGraph, colours: number, mrv: boolean, ac3: boolean, t: Tracer) {
    this.t = t;
    this.borders = borders;
    this.colours = colours;
    this.mrv = mrv;
    this.ac3 = ac3;
    const regions = borders.size();
    this.neighbours = [];
    this.colour = [];
    this.allowed = [];
    const regionLabels: string[] = [];
    for (let region = 0; region < regions; region++) {
      this.neighbours.push([]);
      this.colour.push(-1);
      this.allowed.push(new Array<boolean>(colours).fill(true));
      regionLabels.push(borders.label(region));
    }
    for (const { u, v } of borders.edges()) {
      this.neighbours[u].push(v);
      this.neighbours[v].push(u);
    }
    const colourLabels: string[] = [];
    for (let c = 0; c < colours; c++) {
      colourLabels.push(String(c + 1));
    }
    this.domains = t.table('domains', regionLabels, colourLabels);
    t.set('backtracks', 0);
  }

  /** Return the colour of every region, or [] if the map cannot be coloured. */
  solve(): number[] {
    if (this.assign()) {
      this.t.note('Every region has a colour, and no border has the same colour on both sides');
      return [...this.colour];
    }
    this.t.note(`Every choice has been tried: ${this.colours} colours are not enough for this map`);
    return [];
  }

  /** Colour one more region and then all the others. Return false if that cannot be done. */
  assign(): boolean {
    const region = this.choose();
    if (region === -1) {
      return true; // every region has its colour
    }
    this.t.enter('assign', { region: this.borders.label(region) });
    this.borders.markNode(region, 'active');
    for (let c = 0; c < this.colours; c++) {
      if (!this.allowed[region][c]) {
        continue;
      }
      this.colour[region] = c;
      this.domains.mark(region, c, 'done');
      this.borders.setValue(region, c + 1);
      this.borders.markNode(region, 'done');
      const removed: [number, number][] = []; // the (region, colour) pairs this choice rules out
      if (this.propagate(region, removed) && this.assign()) {
        this.t.exit();
        return true;
      }
      // Backtrack: give back what the choice ruled out, and rule the choice itself out.
      for (const [other, colour] of [...removed].reverse()) {
        this.allowed[other][colour] = true;
        this.domains.mark(other, colour, 'idle');
      }
      this.colour[region] = -1;
      this.domains.mark(region, c, 'rejected');
      this.borders.setValue(region, null);
      this.borders.markNode(region, 'active');
      this.backtracks += 1;
      this.t.set('backtracks', this.backtracks);
    }
    for (let c = 0; c < this.colours; c++) {
      if (this.allowed[region][c]) {
        this.domains.mark(region, c, 'idle'); // the row is exhausted: wipe it before going back up
      }
    }
    this.borders.markNode(region, 'idle');
    this.t.exit();
    return false;
  }

  /** The next region to colour, or -1 if none is left. */
  choose(): number {
    let best = -1;
    for (let region = 0; region < this.colour.length; region++) {
      if (this.colour[region] !== -1) {
        continue;
      }
      if (best === -1 || (this.mrv && this.count(region) < this.count(best))) {
        best = region;
      }
    }
    return best;
  }

  /** How many colours the region can still take. */
  count(region: number): number {
    return this.allowed[region].filter((allowed) => allowed).length;
  }

  /** Rule out what the region's new colour makes impossible. False if some region is left with no colour. */
  propagate(region: number, removed: [number, number][]): boolean {
    if (this.ac3) {
      return this.arcConsistency(region, removed);
    }
    return this.forwardCheck(region, removed);
  }

  /** Take the region's colour away from its uncoloured neighbours. */
  forwardCheck(region: number, removed: [number, number][]): boolean {
    const c = this.colour[region];
    for (const other of this.neighbours[region]) {
      if (this.colour[other] !== -1 || !this.allowed[other][c]) {
        continue;
      }
      this.borders.inspect(region, other);
      if (!this.remove(other, c, removed)) {
        return false;
      }
    }
    return true;
  }

  /** AC-3: keep taking away colours that a neighbour's only remaining colour rules out. */
  arcConsistency(region: number, removed: [number, number][]): boolean {
    // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
    const queue: [number, number][] = this.neighbours[region]
      .filter((other) => this.colour[other] === -1)
      .map((other) => [other, region]);
    while (queue.length > 0) {
      const [x, y] = queue.shift()!;
      const c = this.onlyColour(y);
      if (c === -1 || !this.allowed[x][c]) {
        continue; // y has a choice, or x cannot be c anyway: the arc is consistent
      }
      this.borders.inspect(y, x);
      if (!this.remove(x, c, removed)) {
        return false;
      }
      if (this.count(x) === 1) {
        const name = this.borders.label(x);
        const last = this.onlyColour(x) + 1;
        this.t.note(`${name} can only take colour ${last} now: its other neighbours must check again`);
      }
      for (const z of this.neighbours[x]) {
        if (z !== y && this.colour[z] === -1) {
          queue.push([z, x]); // x has fewer colours now: its other neighbours must look again
        }
      }
    }
    return true;
  }

  /** The one colour the region can have, or -1 if it still has a choice. */
  onlyColour(region: number): number {
    if (this.colour[region] !== -1) {
      return this.colour[region];
    }
    if (this.count(region) !== 1) {
      return -1;
    }
    return this.allowed[region].indexOf(true);
  }

  /** Rule colour c out for a region. Return false if that leaves it with no colour at all. */
  remove(region: number, c: number, removed: [number, number][]): boolean {
    this.allowed[region][c] = false;
    this.domains.mark(region, c, 'rejected');
    removed.push([region, c]);
    if (this.count(region) > 0) {
      return true;
    }
    this.t.note(`${this.borders.label(region)} has no colour left: this choice cannot be completed`);
    return false;
  }
}

interface Input {
  map: GraphSpec;
  colours: number;
  mrv: boolean;
  ac3: boolean;
}

export function run(input: Input, t: Tracer): void {
  const borders = t.graph('map', input.map);
  new MapColouring(borders, input.colours, input.mrv, input.ac3, t).solve();
}
