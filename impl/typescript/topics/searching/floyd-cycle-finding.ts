// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/** Return the first node of the cycle and the cycle's length, or [null, 0] if the list ends. */
export function findCycle(nodes: TracedNodes, t: Tracer, head: TracedNode | null): [TracedNode | null, number] {
  // Phase 1: the hare takes two steps for every one the tortoise takes.
  let tortoise = head;
  let hare = head;
  nodes.pointer('tortoise', tortoise);
  nodes.pointer('hare', hare);
  let steps = 0;
  let met = false;
  while (hare !== null && hare.next !== null) {
    tortoise = tortoise!.next;
    hare = hare.next.next;
    steps += 1;
    t.set('steps', steps);
    nodes.pointer('tortoise', tortoise);
    nodes.pointer('hare', hare);
    if (tortoise === hare) {
      met = true;
      break;
    }
  }
  if (!met) {
    t.note('The hare reached the end of the list: there is no cycle');
    return [null, 0];
  }
  hare!.mark('pivot');
  t.note('They meet inside the cycle');

  // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
  tortoise = head;
  nodes.pointer('tortoise', tortoise);
  while (tortoise !== hare) {
    tortoise = tortoise!.next;
    hare = hare!.next;
    nodes.pointer('tortoise', tortoise);
    nodes.pointer('hare', hare);
  }
  const start = tortoise!;
  start.mark('target');
  nodes.drop('tortoise');

  // Phase 3: walk once round the cycle to measure it.
  let length = 1;
  t.set('length', length);
  hare = start.next;
  nodes.pointer('hare', hare);
  while (hare !== start) {
    hare!.mark('path');
    length += 1;
    t.set('length', length);
    hare = hare!.next;
    nodes.pointer('hare', hare);
  }
  nodes.drop('hare');
  return [start, length];
}

/** Link the values into a list; the last node links back to node cycleStart, if it is not -1. */
function build(nodes: TracedNodes, values: number[], cycleStart: number): TracedNode | null {
  const created = values.map((value) => nodes.create(value));
  for (let i = 0; i < created.length - 1; i++) {
    created[i].next = created[i + 1];
  }
  if (created.length > 0) {
    nodes.pointer('head', created[0]);
    if (cycleStart >= 0) {
      created[created.length - 1].next = created[cycleStart];
    }
  }
  return created.length > 0 ? created[0] : null;
}

export function run(input: { values: number[]; cycle_start: number }, t: Tracer): void {
  const nodes = t.nodes('list', 'list');
  const head = build(nodes, input.values, input.cycle_start);
  findCycle(nodes, t, head);
}
