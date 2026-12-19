// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
import type { GraphSpec, TracedGraph, TracedGrid, TracedPlot, Tracer } from '#algoviz';

const SIDES = ['visited', 'target']; // how each side of the cut is coloured
const GAIN = 0; // the table's columns
const TABU = 1;

/** The total weight of the edges whose ends are on different sides. */
function cutWeight(graph: TracedGraph, side: number[]): number {
  let total = 0;
  for (const { u, v, weight } of graph.edges()) {
    if (side[u] !== side[v]) {
      total += Math.trunc(weight);
    }
  }
  return total;
}

/** How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave. */
function gainOf(graph: TracedGraph, side: number[], v: number): number {
  let gain = 0;
  for (const { u: a, v: b, weight: w } of graph.edges()) {
    if (a === v || b === v) {
      const other = a === v ? b : a;
      gain += side[other] === side[v] ? Math.trunc(w) : -Math.trunc(w);
    }
  }
  return gain;
}

class TabuSearch {
  graph: TracedGraph;
  moves: TracedGrid; // one row per node: what moving it would gain, and until when it may not move
  chart: TracedPlot;
  t: Tracer;
  side: number[];
  tabuUntil: number[]; // node v may not move again before iteration tabuUntil[v] + 1
  cut: number;
  best: number;
  bestSide: number[];

  constructor(graph: TracedGraph, moves: TracedGrid, chart: TracedPlot, t: Tracer, side: number[]) {
    this.graph = graph;
    this.moves = moves;
    this.chart = chart;
    this.t = t;
    this.side = [...side];
    this.tabuUntil = new Array<number>(graph.size()).fill(0);
    this.cut = cutWeight(graph, this.side);
    this.best = this.cut;
    this.bestSide = [...this.side];
  }

  /** The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far. */
  choose(iteration: number): number {
    let chosen = -1;
    let chosenGain = 0;
    for (let v = 0; v < this.graph.size(); v++) {
      const gain = this.moves.get(v, GAIN);
      const tabu = iteration <= this.tabuUntil[v];
      // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
      const allowed = !tabu || this.cut + gain > this.best;
      if (allowed && (chosen < 0 || gain > chosenGain)) {
        chosen = v;
        chosenGain = gain;
      }
    }
    return chosen;
  }

  /** Move v to the other side, update the gains it changes and make moving it back tabu. */
  flip(v: number, iteration: number, tenure: number): void {
    this.cut += this.moves.value(v, GAIN);
    this.side[v] = 1 - this.side[v];
    this.graph.markNode(v, SIDES[this.side[v]]);
    this.moves.set(v, GAIN, -this.moves.value(v, GAIN));
    for (const u of this.graph.neighbors(v)) {
      const w = Math.trunc(this.graph.weight(v, u));
      // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
      if (this.side[u] === this.side[v]) {
        this.graph.markEdge(v, u, 'idle');
        this.moves.set(u, GAIN, this.moves.value(u, GAIN) + 2 * w);
      } else {
        this.graph.markEdge(v, u, 'done');
        this.moves.set(u, GAIN, this.moves.value(u, GAIN) - 2 * w);
      }
    }
    if (tenure > 0) {
      this.tabuUntil[v] = iteration + tenure;
      this.moves.set(v, TABU, this.tabuUntil[v]);
      this.moves.mark(v, TABU, 'rejected');
    }
  }

  /** Make `iterations` moves and return the sides of the best cut seen. */
  search(iterations: number, tenure: number): number[] {
    this.chart.add('cut', 0, this.cut);
    this.chart.add('best', 0, this.best);
    for (let iteration = 1; iteration <= iterations; iteration++) {
      this.t.set('iteration', iteration);
      const v = this.choose(iteration);
      if (v < 0) {
        this.t.note('Every node is tabu: no move is allowed this time');
      } else {
        if (iteration <= this.tabuUntil[v]) {
          this.t.note(`Moving ${this.graph.label(v)} is tabu, but it beats the best cut so far: aspiration allows it`);
        } else if (this.moves.value(v, GAIN) < 0) {
          this.t.note(`No move improves the cut. Take the least bad one: move ${this.graph.label(v)}`);
        }
        this.flip(v, iteration, tenure);
        this.t.set('cut', this.cut);
      }
      // Moves made `tenure` iterations ago stop being tabu.
      for (let u = 0; u < this.graph.size(); u++) {
        if (this.tabuUntil[u] === iteration) {
          this.moves.clear(u, TABU);
          this.moves.mark(u, TABU, 'idle');
        }
      }
      if (this.cut > this.best) {
        this.best = this.cut;
        this.bestSide = [...this.side];
        this.t.set('best', this.best);
      }
      this.chart.add('cut', iteration, this.cut);
      this.chart.add('best', iteration, this.best);
    }
    return this.bestSide;
  }
}

interface Input {
  graph: GraphSpec;
  start: number[];
  iterations: number;
  tenure: number;
}

export function run(input: Input, t: Tracer): void {
  const graph = t.graph('graph', input.graph);
  t.legend('visited', 'Side 1');
  t.legend('target', 'Side 2');
  t.legend('done', 'In the cut');
  t.legend('rejected', 'Tabu');
  const n = graph.size();
  const side = input.start;
  for (let v = 0; v < n; v++) {
    graph.markNode(v, SIDES[side[v]]);
  }
  for (const { u, v } of graph.edges()) {
    if (side[u] !== side[v]) {
      graph.markEdge(u, v, 'done');
    }
  }
  const labels: string[] = [];
  for (let v = 0; v < n; v++) {
    labels.push(graph.label(v));
  }
  const moves = t.table('moves', labels, ['gain', 'tabu until']);
  for (let v = 0; v < n; v++) {
    moves.set(v, GAIN, gainOf(graph, side, v));
  }
  const chart = t.plot('cut weight', ['cut', 'best'], 'iteration', 'weight');
  const search = new TabuSearch(graph, moves, chart, t, side);
  t.set('cut', search.cut);
  t.set('best', search.best);
  const bestSide = search.search(input.iterations, input.tenure);

  if (search.cut < search.best) {
    t.note('Return to the best cut seen');
    for (let v = 0; v < n; v++) {
      if (bestSide[v] !== search.side[v]) {
        graph.markNode(v, SIDES[bestSide[v]]);
      }
    }
    for (const { u, v } of graph.edges()) {
      if ((bestSide[u] !== bestSide[v]) !== (search.side[u] !== search.side[v])) {
        graph.markEdge(u, v, bestSide[u] !== bestSide[v] ? 'done' : 'idle');
      }
    }
  }
  t.set('cut', search.best);
}
