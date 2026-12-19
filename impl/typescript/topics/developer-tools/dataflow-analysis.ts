// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
import type { GraphSpec, TracedGraph, TracedGrid, TracedQueue, Tracer } from '#algoviz';

interface Definition {
  block: number;
  variable: string;
  text: string;
}

/** Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
 *
 * Each set of definitions is one integer with bit d set when definition d is in the set.
 * gen[b] holds the definitions block b makes that are still in force at its end;
 * kill[b] holds every other definition of a variable that b assigns. */
class ReachingDefinitions {
  graph: TracedGraph;
  t: Tracer;
  count: number;
  name: string[];
  variable: string[];
  gen: number[];
  kill: number[];
  predecessors: number[][];
  into: number[]; // IN: the definitions that may reach the start of each block
  out: number[]; // OUT: those that may reach its end
  table: TracedGrid;

  constructor(graph: TracedGraph, definitions: Definition[], t: Tracer) {
    this.graph = graph;
    this.t = t;
    const blocks = graph.size();
    this.count = definitions.length;
    this.name = definitions.map((_, d) => `d${d + 1}`);
    this.variable = definitions.map((definition) => definition.variable);
    this.gen = new Array<number>(blocks).fill(0);
    this.kill = new Array<number>(blocks).fill(0);
    for (let d = 0; d < this.count; d++) {
      const block = definitions[d].block;
      for (let other = 0; other < this.count; other++) {
        if (other !== d && this.variable[other] === this.variable[d]) {
          if (definitions[other].block !== block) {
            this.kill[block] |= 1 << other;
          } else if (other < d) {
            this.gen[block] &= ~(1 << other); // overwritten later in the same block
          }
        }
      }
      this.gen[block] |= 1 << d;
    }
    this.predecessors = this.gen.map(() => []);
    for (const { u, v } of graph.edges()) {
      this.predecessors[v].push(u);
    }
    this.into = new Array<number>(blocks).fill(0);
    this.out = new Array<number>(blocks).fill(0);

    const rows: string[] = [];
    for (let block = 0; block < blocks; block++) {
      rows.push(`IN ${graph.label(block)}`);
      rows.push(`OUT ${graph.label(block)}`);
    }
    const columns = definitions.map((definition, d) => `${this.name[d]}: ${definition.text}`);
    this.table = t.table('sets', rows, columns);
    for (let block = 0; block < blocks; block++) {
      for (let d = 0; d < this.count; d++) {
        if ((this.gen[block] >> d) & 1) {
          this.table.setText(2 * block + 1, d, 'gen');
        } else if ((this.kill[block] >> d) & 1) {
          this.table.setText(2 * block + 1, d, 'kill');
          this.table.mark(2 * block + 1, d, 'rejected');
        }
      }
    }
  }

  /** Mark the definitions that have just joined a set. */
  show(row: number, before: number, after: number): void {
    for (let d = 0; d < this.count; d++) {
      if (((after >> d) & 1) && !((before >> d) & 1)) {
        this.table.mark(row, d, 'done');
      }
    }
  }

  /** Process blocks from a worklist until no set changes. Returns how many times a block was processed.
   *
   * IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When
   * OUT[b] grows, every successor of b has to be looked at again. */
  analyse(): number {
    const graph = this.graph;
    const t = this.t;
    const worklist: TracedQueue<number> = t.queue('worklist', 'cfg');
    const queued = new Array<boolean>(graph.size()).fill(true);
    const seen = new Array<boolean>(graph.size()).fill(false);
    for (let block = 0; block < graph.size(); block++) {
      worklist.push(block);
    }
    let processed = 0;
    while (!worklist.empty()) {
      const block = worklist.pop();
      queued[block] = false;
      processed += 1;
      t.set('blocks processed', processed);
      if (seen[block]) {
        t.note(`${graph.label(block)} again: the OUT set of a block that leads here has grown since `
          + 'it was last processed');
      }
      seen[block] = true;
      graph.markNode(block, 'active');

      let arriving = 0;
      for (const predecessor of this.predecessors[block]) {
        graph.inspect(predecessor, block);
        arriving |= this.out[predecessor];
      }
      this.show(2 * block, this.into[block], arriving);
      this.into[block] = arriving;

      const leaving = this.gen[block] | (arriving & ~this.kill[block]);
      if (leaving !== this.out[block]) {
        this.show(2 * block + 1, this.out[block], leaving);
        this.out[block] = leaving;
        for (const successor of graph.neighbors(block)) {
          if (!queued[successor]) {
            queued[successor] = true;
            worklist.push(successor);
          }
        }
      }
      graph.markNode(block, 'visited');
    }
    return processed;
  }

  /** Which definitions of each variable may reach the start of a block, in words. */
  describe(block: number): string {
    const parts: string[] = [];
    const listed = new Array<boolean>(this.count).fill(false);
    for (let d = 0; d < this.count; d++) {
      if (listed[d]) {
        continue;
      }
      const names: string[] = [];
      for (let other = d; other < this.count; other++) {
        if (this.variable[other] === this.variable[d]) {
          listed[other] = true;
          if ((this.into[block] >> other) & 1) {
            names.push(this.name[other]);
          }
        }
      }
      if (names.length > 0) {
        parts.push(`${this.variable[d]} from ${names.join(' or ')}`);
      } else {
        parts.push(`no definition of ${this.variable[d]}`);
      }
    }
    return `At the start of ${this.graph.label(block)}: ` + parts.join('; ');
  }
}

export function run(input: { cfg: GraphSpec; definitions: Definition[] }, t: Tracer): void {
  t.legend('done', 'In the set');
  t.legend('rejected', 'Killed by this block');
  const graph = t.graph('cfg', input.cfg);
  const analysis = new ReachingDefinitions(graph, input.definitions, t);
  analysis.analyse();
  t.note(analysis.describe(graph.size() - 1));
}
