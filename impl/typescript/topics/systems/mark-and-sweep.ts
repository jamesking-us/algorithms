// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
import type { GraphSpec, TracedGraph, TracedList, TracedStack, Tracer } from '#algoviz';

/** Set the mark bit of every object reachable from the roots, depth first with an explicit
 * stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
 * Return the number of objects marked. */
function mark(heap: TracedGraph, roots: number, marked: boolean[], stack: TracedStack<number>): number {
  let count = 0;
  for (let root = 0; root < roots; root++) {
    heap.markNode(root, 'pivot');
    for (const target of heap.neighbors(root)) {
      count += push(heap, target, marked, stack);
    }
  }
  while (!stack.empty()) {
    const obj = stack.pop();
    heap.markNode(obj, 'done');
    for (const target of heap.neighbors(obj)) {
      count += push(heap, target, marked, stack);
    }
  }
  return count;
}

/** Mark an object and push it so that its pointers are traced later. An object that is
 * marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked. */
function push(heap: TracedGraph, obj: number, marked: boolean[], stack: TracedStack<number>): number {
  if (marked[obj]) {
    return 0;
  }
  marked[obj] = true;
  heap.markNode(obj, 'frontier');
  stack.push(obj);
  return 1;
}

/** Visit every object in address order. A marked object survives and its mark bit is
 * cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
 * Return the number of objects freed. */
function sweep(heap: TracedGraph, roots: number, marked: boolean[], freeList: TracedList<number>): number {
  let freed = 0;
  for (let obj = roots; obj < heap.size(); obj++) {
    if (marked[obj]) {
      marked[obj] = false;
      heap.markNode(obj, 'idle');
    } else {
      heap.markNode(obj, 'rejected');
      freeList.append(obj);
      freed += 1;
    }
  }
  return freed;
}

/** One full collection. Return the free list: the freed objects in address order. */
function collect(heap: TracedGraph, roots: number, t: Tracer): number[] {
  const marked: boolean[] = new Array<boolean>(heap.size()).fill(false);
  const stack = t.stack('mark stack', 'heap');
  const freeList = t.list('free list', 'heap');
  const live = mark(heap, roots, marked, stack);
  t.set('live', live);
  t.note(`Marking is over: ${live} objects are reachable. Now sweep the heap from the lowest address`);
  const freed = sweep(heap, roots, marked, freeList);
  t.set('freed', freed);
  return freeList.toArray();
}

export function run(input: { heap: GraphSpec; roots: number }, t: Tracer): void {
  t.legend('pivot', 'Root');
  t.legend('frontier', 'Marked, on the stack');
  t.legend('done', 'Marked');
  t.legend('rejected', 'Free');
  const heap = t.graph('heap', input.heap);
  collect(heap, input.roots, t);
}
