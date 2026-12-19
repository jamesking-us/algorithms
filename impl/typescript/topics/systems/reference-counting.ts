// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/** Objects with named fields, and the program's variables that refer to them. */
class Heap {
  private readonly t: Tracer;
  private readonly objects: TracedNodes;
  private readonly live: TracedNode[] = []; // allocated objects, in order of creation
  readonly named = new Map<string, TracedNode>(); // the same, by name
  readonly name = new Map<number, string>(); // node id -> name
  private readonly count = new Map<number, number>(); // node id -> reference count
  private readonly fields = new Map<number, string[]>(); // node id -> its fields, in order of first use
  private readonly weak = new Map<number, Set<string>>(); // node id -> the fields that hold a weak reference
  readonly variables = new Map<string, TracedNode | null>();
  private readonly order: string[] = []; // variable names in order of first use

  constructor(t: Tracer) {
    this.t = t;
    this.objects = t.nodes('heap', 'tree');
  }

  /** A new object. Its count is 0 until something refers to it. */
  allocate(name: string): TracedNode {
    const obj = this.objects.create(0, name);
    this.live.push(obj);
    this.named.set(name, obj);
    this.name.set(obj.id, name);
    this.count.set(obj.id, 0);
    this.fields.set(obj.id, []);
    this.weak.set(obj.id, new Set());
    return obj;
  }

  private retain(obj: TracedNode | null): void {
    if (obj === null) {
      return;
    }
    this.count.set(obj.id, this.count.get(obj.id)! + 1);
    obj.note(`rc=${this.count.get(obj.id)!}`);
  }

  /** Take one reference away. At 0 the object is garbage: free it now. */
  private release(obj: TracedNode | null): void {
    if (obj === null) {
      return;
    }
    this.count.set(obj.id, this.count.get(obj.id)! - 1);
    obj.note(`rc=${this.count.get(obj.id)!}`);
    if (this.count.get(obj.id) === 0) {
      this.free(obj);
    }
  }

  /** Release every strong reference the object holds, which may free more objects, then the object. */
  private free(obj: TracedNode): void {
    this.t.enter('free', { object: this.name.get(obj.id)! });
    for (const field of this.fields.get(obj.id)!) {
      const target = obj.child(field);
      if (target !== null && !this.weak.get(obj.id)!.has(field)) {
        obj.setChild(field, null);
        this.release(target);
      }
    }
    this.clearWeakReferencesTo(obj);
    this.objects.free(obj);
    this.live.splice(this.live.indexOf(obj), 1);
    this.named.delete(this.name.get(obj.id)!);
    this.t.exit();
  }

  /** A weak reference does not keep its target alive; when the target goes, it becomes null. */
  private clearWeakReferencesTo(obj: TracedNode): void {
    for (const holder of this.live) {
      for (const field of this.fields.get(holder.id)!) {
        if (this.weak.get(holder.id)!.has(field) && holder.child(field) === obj) {
          holder.setChild(field, null);
        }
      }
    }
  }

  /** variable = obj. Count the new reference before dropping the old one, so that x = x is safe. */
  assign(variable: string, obj: TracedNode | null): void {
    if (!this.variables.has(variable)) {
      this.order.push(variable);
    }
    const old = this.variables.get(variable) ?? null;
    this.retain(obj);
    this.variables.set(variable, obj);
    this.objects.pointer(variable, obj);
    this.release(old);
  }

  /** holder.field = obj. A weak reference is stored without counting it. */
  store(holder: TracedNode, field: string, obj: TracedNode | null, weak: boolean): void {
    if (!this.fields.get(holder.id)!.includes(field)) {
      this.fields.get(holder.id)!.push(field);
    }
    const old = holder.child(field);
    const wasWeak = this.weak.get(holder.id)!.has(field);
    if (weak) {
      this.weak.get(holder.id)!.add(field);
    } else {
      this.weak.get(holder.id)!.delete(field);
      this.retain(obj);
    }
    holder.setChild(field, obj);
    if (!wasWeak) {
      this.release(old);
    }
  }

  /** Objects still allocated that no variable can reach: a cycle keeps their counts up. */
  leaked(): TracedNode[] {
    const reached = new Set<number>();
    const pending: TracedNode[] = [];
    for (const v of this.order) {
      const obj = this.variables.get(v) ?? null;
      if (obj !== null) {
        pending.push(obj);
      }
    }
    while (pending.length > 0) {
      const obj = pending.pop()!;
      if (reached.has(obj.id)) {
        continue;
      }
      reached.add(obj.id);
      for (const field of this.fields.get(obj.id)!) {
        const target = obj.child(field);
        if (target !== null) {
          pending.push(target);
        }
      }
    }
    return this.live.filter((obj) => !reached.has(obj.id));
  }

  /** The reference count of every live object, by name. Untraced. */
  counts(): Map<string, number> {
    return new Map(this.live.map((obj) => [this.name.get(obj.id)!, this.count.get(obj.id)!]));
  }
}

type Step =
  | ['new', string, string]
  | ['new_field', string, string, string]
  | ['copy', string, string]
  | ['drop', string]
  | ['store' | 'weak', string, string, string | null];

/** Carry out one step of the program. */
function execute(heap: Heap, step: Step): void {
  if (step[0] === 'new') {
    // variable = new Name
    heap.assign(step[1], heap.allocate(step[2]));
  } else if (step[0] === 'new_field') {
    // Holder.field = new Name
    heap.store(heap.named.get(step[1])!, step[2], heap.allocate(step[3]), false);
  } else if (step[0] === 'copy') {
    // variable = other variable
    heap.assign(step[1], heap.variables.get(step[2]) ?? null);
  } else if (step[0] === 'drop') {
    // variable = null
    heap.assign(step[1], null);
  } else if (step[0] === 'store' || step[0] === 'weak') {
    // Holder.field = Target or null
    const target = step[3] === null ? null : heap.named.get(step[3])!;
    heap.store(heap.named.get(step[1])!, step[2], target, step[0] === 'weak');
  }
}

export function run(input: { program: Step[] }, t: Tracer): void {
  t.legend('rejected', 'Leaked');
  const heap = new Heap(t);
  for (const step of input.program) {
    execute(heap, step);
  }
  const lost = heap.leaked();
  for (const obj of lost) {
    obj.mark('rejected');
  }
  if (lost.length > 0) {
    const names = lost.map((obj) => heap.name.get(obj.id)!).join(', ');
    t.note(
      `No variable reaches ${names}, yet their counts are not 0: a cycle among them holds them up, so they are never freed`,
    );
  }
  t.set('leaked', lost.length);
}
