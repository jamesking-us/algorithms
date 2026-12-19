// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const WHITE = 0;
const GREY = 1;
const BLACK = 2;

/** An object graph, its roots and the collector's colours, with the grey objects in a worklist. */
class Collector {
  private readonly t: Tracer;
  private readonly barrier: string; // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
  readonly objects: TracedNodes;
  private readonly grey: TracedText;
  private readonly all: TracedNode[] = []; // every object, in order of allocation
  readonly named = new Map<string, TracedNode>();
  private readonly name: string[] = [];
  private readonly fields: string[][] = []; // each object's fields, in order of first use
  private readonly colour: number[] = [];
  readonly roots: TracedNode[] = [];
  private readonly pending: TracedNode[] = []; // the grey worklist, first in first out

  constructor(t: Tracer, barrier: string) {
    this.t = t;
    this.barrier = barrier;
    this.objects = t.nodes('heap', 'tree');
    this.grey = t.text('grey worklist', '');
  }

  allocate(name: string): TracedNode {
    const obj = this.objects.create(0, name);
    this.all.push(obj);
    this.named.set(name, obj);
    this.name.push(name);
    this.fields.push([]);
    this.colour.push(WHITE);
    return obj;
  }

  link(holder: TracedNode, field: string, target: TracedNode | null): void {
    if (!this.fields[holder.id].includes(field)) {
      this.fields[holder.id].push(field);
    }
    holder.setChild(field, target);
  }

  /** Turn a white object grey: it is reachable, and its fields still need scanning. */
  private shade(obj: TracedNode | null): void {
    if (obj === null || this.colour[obj.id] !== WHITE) {
      return;
    }
    this.colour[obj.id] = GREY;
    obj.mark('frontier');
    this.pending.push(obj);
    this.grey.append(this.name[obj.id]);
  }

  /** Marking begins: every object a root refers to is grey, everything else white. */
  start(): void {
    for (const root of this.roots) {
      this.shade(root);
    }
  }

  /** One increment of marking: scan up to `budget` grey objects. Return how many were scanned. */
  step(budget: number): number {
    this.t.enter('collector', { budget });
    let scanned = 0;
    while (scanned < budget && this.pending.length > 0) {
      const obj = this.pending.shift()!;
      this.grey.remove(0);
      for (const field of this.fields[obj.id]) {
        this.shade(obj.child(field));
      }
      this.colour[obj.id] = BLACK;
      obj.mark('visited');
      scanned += 1;
    }
    this.t.exit();
    return scanned;
  }

  /** The mutator runs `holder.field = target` while marking is under way, through the write barrier. */
  write(holder: TracedNode, field: string, target: TracedNode | null): void {
    this.t.enter('mutator', {
      write: `${this.name[holder.id]}.${field} = ${target === null ? 'null' : this.name[target.id]}`,
    });
    if (this.barrier === 'insertion') {
      this.shade(target); // Dijkstra: never let a black object point to a white one
    } else if (this.barrier === 'deletion') {
      this.shade(holder.child(field)); // Yuasa: whatever was reachable when marking began stays so
    }
    this.link(holder, field, target);
    if (target !== null && this.colour[holder.id] === BLACK && this.colour[target.id] === WHITE) {
      this.t.note(
        `Black ${this.name[holder.id]} now points to white ${this.name[target.id]}, and the collector never scans a black object again`,
      );
    }
    this.t.exit();
  }

  /** Scan the remaining grey objects, then sweep: free every white object and turn black ones
   * white for the next collection. Return the names of the objects freed. */
  finish(): string[] {
    while (this.pending.length > 0) {
      this.step(this.pending.length);
    }
    this.t.note('No grey objects are left, so marking is over. Sweep: free every object that is still white');
    const reachable = this.reachable();
    const freed: string[] = [];
    for (const obj of this.all) {
      if (this.colour[obj.id] === WHITE) {
        if (reachable[obj.id]) {
          const holder = this.holderOf(obj, reachable);
          this.t.note(
            `${this.name[obj.id]} is still white, so it is freed, but ${this.name[holder.id]} points to it: ` +
              'the program is left holding a dangling pointer',
          );
        }
        obj.mark('rejected');
        this.objects.free(obj);
        freed.push(this.name[obj.id]);
      } else {
        this.colour[obj.id] = WHITE;
        obj.mark('idle');
      }
    }
    return freed;
  }

  /** Which objects the program can still reach from its roots, untraced. */
  private reachable(): boolean[] {
    const seen: boolean[] = new Array<boolean>(this.all.length).fill(false);
    const pending = [...this.roots];
    while (pending.length > 0) {
      const obj = pending.pop()!;
      if (seen[obj.id]) {
        continue;
      }
      seen[obj.id] = true;
      for (const field of this.fields[obj.id]) {
        const target = obj.child(field);
        if (target !== null) {
          pending.push(target);
        }
      }
    }
    return seen;
  }

  /** The first reachable object, in allocation order, with a field that points to `obj`. */
  private holderOf(obj: TracedNode, reachable: boolean[]): TracedNode {
    for (const holder of this.all) {
      if (reachable[holder.id]) {
        for (const field of this.fields[holder.id]) {
          if (holder.child(field) === obj) {
            return holder;
          }
        }
      }
    }
    return obj;
  }
}

interface Input {
  barrier: string;
  objects: string[];
  fields: [string, string, string][];
  roots: [string, string][];
  steps: (['mark', number] | ['write', string, string, string | null])[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Grey');
  t.legend('visited', 'Black');
  t.legend('rejected', 'White: garbage');
  const gc = new Collector(t, input.barrier);
  for (const name of input.objects) {
    gc.allocate(name);
  }
  for (const [holder, field, target] of input.fields) {
    gc.link(gc.named.get(holder)!, field, gc.named.get(target)!);
  }
  for (const [variable, target] of input.roots) {
    gc.roots.push(gc.named.get(target)!);
    gc.objects.pointer(variable, gc.named.get(target)!);
  }
  t.set('write barrier', input.barrier);
  gc.start();
  for (const step of input.steps) {
    if (step[0] === 'mark') {
      gc.step(step[1]);
    } else if (step[0] === 'write') {
      const target = step[3] === null ? null : gc.named.get(step[3])!;
      gc.write(gc.named.get(step[1])!, step[2], target);
    }
  }
  const freed = gc.finish();
  t.set('freed', freed.length);
}
