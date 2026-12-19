// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
import type { TracedGrid, TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** The next person round the ring: in a ring there always is one. */
function after(node: TracedNode): TracedNode {
  return node.next!;
}

/** Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat. */
function simulate(people: TracedNodes, n: number, k: number, removed: TracedList<number>): number {
  let tail = people.create(0);
  tail.next = tail; // one person alone is a ring
  people.pointer('tail', tail);
  for (let seat = 1; seat < n; seat++) {
    const person = people.create(seat);
    person.next = tail.next;
    tail.next = person;
    tail = person;
    people.pointer('tail', tail);
  }

  let prev = tail; // counting starts at the person after prev
  people.pointer('prev', prev);
  for (let round = 0; round < n - 1; round++) {
    for (let step = 0; step < k - 1; step++) {
      prev = after(prev); // these people count and stay
      people.pointer('prev', prev);
    }
    const victim = after(prev); // the k-th person leaves
    victim.mark('rejected');
    const seat = victim.value;
    removed.append(seat);
    prev.next = victim.next;
    if (victim === tail) {
      tail = prev;
      people.pointer('tail', tail);
    }
    people.free(victim);
  }
  people.drop('prev');
  tail.mark('done');
  return tail.value;
}

/** The survivor's seat in a circle of n, counting seats from where the counting starts. */
function josephus(survivor: TracedGrid, t: Tracer, n: number, k: number): number {
  t.enter('josephus', { n, k });
  let position = 0; // with n == 1 the only person survives
  if (n > 1) {
    // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
    // in a circle of n - 1: the answer for n - 1, shifted by k.
    position = (josephus(survivor, t, n - 1, k) + k) % n;
  }
  survivor.set(0, n - 1, position);
  t.exit();
  return position;
}

export function run(input: { n: number; k: number }, t: Tracer): void {
  const n = input.n;
  const k = input.k;
  t.legend('rejected', 'Leaving');
  t.legend('done', 'Survivor');
  const people = t.nodes('circle', 'list');
  const removed = t.list('removed');
  const seat = simulate(people, n, k, removed);
  t.set('simulation', seat);

  const labels: string[] = [];
  for (let m = 1; m < n + 1; m++) {
    labels.push(String(m));
  }
  const survivor = t.table('J', ['J(n)'], labels);
  const position = josephus(survivor, t, n, k);
  survivor.mark(0, n - 1, 'done');
  t.set('recurrence', position);
}
