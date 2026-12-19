// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting from
// the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
// object that survives a second time into the old generation, which a minor collection never examines.
// The remembered set lists the old objects that point to young ones: the write barrier adds an old
// object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
// young object reachable only from an old one is freed while still in use.
import type { TracedGraph, TracedGrid, TracedList, TracedQueue, Tracer } from '#algoviz';

const NURSERY = 0; // rows of the young generation table
const SURVIVOR = 1;
const ROOTS = 0; // the graph node that stands for the roots

type Where = 'roots' | 'nursery' | 'survivor' | 'old' | 'freed';

export class Heap {
  private readonly t: Tracer;
  private readonly size: number;
  private readonly barrier: boolean;
  private readonly graph: TracedGraph;
  private readonly young: TracedGrid;
  private readonly old: TracedList<string>;
  private readonly remembered: TracedQueue<string>;
  private readonly names: string[] = ['roots']; // by graph node
  readonly number = new Map<string, number>(); // by name
  readonly where: Where[] = ['roots']; // by node
  private readonly refs: number[][] = [[]]; // the objects each one points to, in the order the pointers were stored
  private recorded: number[] = []; // the old objects in the remembered set
  private nursery: number[] = [];
  private survivors: number[] = [];
  collections = 0;
  private readonly explained = new Set<string>();

  constructor(size: number, barrier: boolean, t: Tracer) {
    this.t = t;
    this.size = size;
    this.barrier = barrier;
    this.graph = t.emptyGraph('heap', true);
    this.graph.addNode('roots');
    this.young = t.table(
      'young generation',
      ['nursery', 'survivor'],
      Array.from({ length: size }, (_, k) => String(k)),
    );
    this.old = t.symbolList('old generation');
    this.remembered = t.symbolQueue('remembered set');
  }

  private explain(key: string, text: string): void {
    if (!this.explained.has(key)) {
      this.explained.add(key);
      this.t.note(text);
    }
  }

  private youngObject(node: number): boolean {
    return this.where[node] === 'nursery' || this.where[node] === 'survivor';
  }

  allocate(name: string): void {
    if (this.nursery.length === this.size) {
      this.explain('full', `The nursery is full: a minor collection runs before ${name} can be allocated`);
      this.minor();
    }
    const node = this.graph.addNode(name);
    this.names.push(name);
    this.number.set(name, node);
    this.where.push('nursery');
    this.refs.push([]);
    this.young.setText(NURSERY, this.nursery.length, name);
    this.nursery.push(node);
    this.graph.markNode(node, 'frontier');
  }

  /** Store a pointer to `target` in `source`. The write barrier runs on every such store. */
  link(source: number, target: number): void {
    if (this.refs[source].includes(target)) {
      return;
    }
    this.refs[source].push(target);
    this.graph.addEdge(source, target);
    if (source !== ROOTS && this.where[source] === 'old' && this.youngObject(target)) {
      if (!this.barrier) {
        this.explain(
          'no barrier',
          `${this.names[source]} is old and ${this.names[target]} young, but there is ` +
            `no write barrier: nothing records this pointer`,
        );
      } else if (!this.recorded.includes(source)) {
        this.recorded.push(source);
        this.remembered.push(this.names[source]);
        this.explain(
          'barrier',
          `${this.names[source]} is old and now points to the young ` +
            `${this.names[target]}: the write barrier puts ${this.names[source]} in the ` +
            `remembered set`,
        );
      }
    }
  }

  unlink(source: number, target: number): void {
    const k = this.refs[source].indexOf(target);
    if (k !== -1) {
      this.refs[source].splice(k, 1);
      this.graph.removeEdge(source, target);
    }
  }

  /** Trace the young objects from the roots and the remembered set, keep the survivors, free the rest. */
  minor(): void {
    this.collections++;
    this.t.set('minor collections', this.collections);
    const reached: number[] = [];

    const reach = (node: number): void => {
      if (this.youngObject(node) && !reached.includes(node)) {
        reached.push(node);
        this.graph.markNode(node, 'visited');
      }
    };

    for (const target of this.graph.neighbors(ROOTS)) {
      reach(target);
    }
    const kept: number[] = []; // remembered objects, scanned as if they were roots
    while (!this.remembered.empty()) {
      const node = this.number.get(this.remembered.pop())!;
      kept.push(node);
      this.explain(
        'scan',
        `${this.names[node]} is in the remembered set: the collector follows its pointers ` +
          `as if it were a root, without tracing the rest of the old generation`,
      );
      for (const target of this.graph.neighbors(node)) {
        reach(target);
      }
    }
    let scanned = 0;
    while (scanned < reached.length) {
      // the reached objects are the work list
      for (const target of this.graph.neighbors(reached[scanned])) {
        reach(target);
      }
      scanned++;
    }
    const promoted: number[] = [];
    const survivors: number[] = [];
    for (const node of reached) {
      if (this.where[node] === 'survivor') {
        this.where[node] = 'old';
        this.old.append(this.names[node]);
        this.graph.markNode(node, 'done');
        promoted.push(node);
        this.explain(
          'promote',
          `${this.names[node]} has survived a second collection: it is promoted to ` +
            `the old generation and no minor collection will look at it again`,
        );
      } else {
        survivors.push(node);
      }
    }
    const dead = [...this.nursery, ...this.survivors].filter((node) => !reached.includes(node));
    for (const node of dead) {
      this.where[node] = 'freed';
      this.graph.markNode(node, 'rejected');
      for (const target of [...this.refs[node]]) {
        this.unlink(node, target);
      }
    }
    for (let k = 0; k < this.nursery.length; k++) {
      this.young.clear(NURSERY, k);
    }
    for (let k = 0; k < this.survivors.length; k++) {
      this.young.clear(SURVIVOR, k);
    }
    survivors.forEach((node, k) => {
      this.where[node] = 'survivor';
      this.young.setText(SURVIVOR, k, this.names[node]);
      this.graph.markNode(node, 'frontier');
    });
    this.nursery = [];
    this.survivors = survivors;
    this.recorded = [];
    for (const node of [...kept, ...promoted]) {
      // old objects that still point into the young generation stay remembered
      if (!this.recorded.includes(node) && this.refs[node].some((target) => this.youngObject(target))) {
        this.recorded.push(node);
        this.remembered.push(this.names[node]);
      }
    }
    for (let node = 1; node < this.names.length; node++) {
      for (const target of this.refs[node]) {
        if (this.where[node] === 'old' && dead.includes(target)) {
          this.graph.markEdge(node, target, 'rejected');
          this.t.note(
            `${this.names[node]} still points to ${this.names[target]}, which has just been freed: ` +
              `no root or remembered object led the collector to it`,
          );
        }
      }
    }
    this.t.set('last collection', `traced ${reached.length}, freed ${dead.length}, promoted ${promoted.length}`);
  }
}

export function run(input: { nursery: number; barrier: boolean; ops: string[][] }, t: Tracer): void {
  t.legend('frontier', 'Young');
  t.legend('visited', 'Reached');
  t.legend('done', 'Old');
  t.legend('rejected', 'Freed');
  const heap = new Heap(input.nursery, input.barrier, t);
  for (const op of input.ops) {
    if (op[0] === 'new') {
      t.set('program', `new ${op[1]}`);
      heap.allocate(op[1]);
    } else if (op[0] === 'minor') {
      t.set('program', 'collect');
      heap.minor();
    } else {
      const source = op[0] === 'root' || op[0] === 'drop' ? ROOTS : heap.number.get(op[1])!;
      const target = heap.number.get(op[op.length - 1])!;
      if (heap.where[source] === 'freed' || heap.where[target] === 'freed') {
        continue; // a real program cannot name an object it cannot reach; a script can, so skip it
      }
      t.set('program', source === ROOTS ? `${op[0]} ${op[1]}` : `${op[0]} ${op[1]} -> ${op[2]}`);
      if (op[0] === 'root' || op[0] === 'link') {
        heap.link(source, target);
      } else {
        heap.unlink(source, target);
      }
    }
  }
  t.set('program', null);
  const old = heap.where.filter((where) => where === 'old').length;
  t.note(
    `After ${heap.collections} minor collections the old generation holds ${old} ` +
      `${old === 1 ? 'object' : 'objects'}`,
  );
}
