// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
import type { TracedArray, Tracer } from '#algoviz';

const NULL = -1; // a pointer to nothing

type HeapObject = [string, (string | null)[]];

/** Two semispaces of words. An object is a header word holding its number of pointer fields,
 * followed by the fields, each the address of another object in the same space or NULL. */
class Cheney {
  readonly fromSpace: TracedArray;
  private readonly toSpace: TracedArray;
  private readonly roots: TracedArray;
  private readonly nameAt = new Map<number, string>();
  private readonly forwarded: boolean[]; // the tag that tells a forwarding address from a header
  private free = 0; // the next free word in to-space

  constructor(t: Tracer, objects: HeapObject[], roots: (string | null)[]) {
    const address = new Map<string, number>();
    let at = 0;
    for (const [name, fields] of objects) {
      address.set(name, at);
      at += 1 + fields.length;
    }
    const words: number[] = [];
    for (const [, fields] of objects) {
      words.push(fields.length);
      for (const target of fields) {
        words.push(target === null ? NULL : address.get(target)!);
      }
    }
    this.fromSpace = t.array('from-space', words);
    this.toSpace = t.array('to-space', new Array<number>(words.length).fill(0));
    this.roots = t.array(
      'roots',
      roots.map((name) => (name === null ? NULL : address.get(name)!)),
    );
    for (const [name, fields] of objects) {
      this.nameAt.set(address.get(name)!, name);
      this.fromSpace.range(name, address.get(name)!, address.get(name)! + fields.length);
    }
    this.toSpace.extent(0, words.length);
    this.forwarded = new Array<boolean>(words.length).fill(false);
  }

  /** Evacuate everything reachable into to-space. Return the number of words copied. */
  collect(): number {
    for (let i = 0; i < this.roots.size(); i++) {
      const root = this.roots.get(i);
      if (root !== NULL) {
        const moved = this.forward(root);
        this.roots.set(i, moved);
      }
    }
    let scan = 0;
    this.toSpace.pointer('scan', scan);
    while (scan < this.free) {
      // Between scan and free lie copied objects whose fields still point into from-space.
      const fields = this.toSpace.get(scan);
      for (let k = 1; k <= fields; k++) {
        const target = this.toSpace.get(scan + k);
        if (target !== NULL) {
          const moved = this.forward(target);
          this.toSpace.set(scan + k, moved);
        }
      }
      for (let k = 0; k <= fields; k++) {
        this.toSpace.mark(scan + k, 'visited');
      }
      scan += fields + 1;
      this.toSpace.pointer('scan', scan);
    }
    return this.free;
  }

  /** The to-space address of the object at from-space address p, copying it if this is the first visit. */
  private forward(p: number): number {
    if (this.forwarded[p]) {
      return this.fromSpace.get(p); // copied already: its header now holds the new address
    }
    const fresh = this.free;
    const fields = this.fromSpace.get(p);
    this.toSpace.set(fresh, fields);
    for (let k = 1; k <= fields; k++) {
      const word = this.fromSpace.get(p + k);
      this.toSpace.set(fresh + k, word);
    }
    this.free = fresh + fields + 1;
    this.toSpace.pointer('free', this.free);
    this.toSpace.range(this.nameAt.get(p)!, fresh, fresh + fields);
    for (let k = 0; k <= fields; k++) {
      this.toSpace.mark(fresh + k, 'frontier');
    }
    this.fromSpace.set(p, fresh); // leave the forwarding address in the old header
    this.forwarded[p] = true;
    this.fromSpace.mark(p, 'done');
    return fresh;
  }
}

export function run(input: { objects: HeapObject[]; roots: (string | null)[] }, t: Tracer): void {
  t.legend('frontier', 'Copied, fields not yet scanned');
  t.legend('visited', 'Copied and scanned');
  t.legend('done', 'Forwarding address');
  const heap = new Cheney(t, input.objects, input.roots);
  const size = heap.fromSpace.size();
  const copied = heap.collect();
  t.set('copied', `${copied} of ${size} words`);
  t.note(
    `Every reachable object is in to-space; the other ${size - copied} words of from-space were garbage. The spaces now swap roles`,
  );
  heap.fromSpace.extent(0, size);
}
