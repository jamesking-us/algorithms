// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

const SITES = 4; // an identity is counter * SITES + site, so identities compare by counter, then by site
const SITE_NAMES = 'sAB'; // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
const START = 0; // the identity of the marker before the first character

/** An identity as it is shown: the site and the counter, such as A5. */
function idName(identity: number): string {
  return SITE_NAMES[identity % SITES] + String(Math.floor(identity / SITES));
}

class Operation {
  insert: boolean; // an insertion or a deletion
  identity: number; // of the new character (0 for a deletion)
  reference: number; // the character to insert after, or the character to delete
  char: string;
  number = -1; // its row in the table of operations, once it has one

  constructor(insert: boolean, identity: number, reference: number, char: string) {
    this.insert = insert;
    this.identity = identity;
    this.reference = reference;
    this.char = char;
  }

  describe(): string {
    if (this.insert) {
      return `${idName(this.identity)}: put ${this.char} after ${idName(this.reference)}`;
    }
    return `delete ${idName(this.reference)}`;
  }
}

class Replica {
  site: number;
  clock: number; // the largest counter this replica has seen
  ids = [START]; // the identity of every element, in text order; element 0 is the start marker
  chars = ['^'];
  deleted = [false];
  waiting: Operation[] = []; // operations that arrived before the character they refer to
  nodes: TracedNodes;
  picture: TracedNode[];

  constructor(site: number, start: string, t: Tracer) {
    this.site = site;
    this.clock = start.length;
    this.nodes = t.nodes('replica ' + SITE_NAMES[site], 'list');
    this.picture = [this.nodes.create(0, '^')];
    for (let k = 0; k < start.length; k++) {
      this.place(k + 1, (k + 1) * SITES, start[k]);
    }
  }

  /** What a reader of this replica sees: the characters that are not deleted. */
  text(): string {
    let out = '';
    for (let k = 1; k < this.ids.length; k++) {
      if (!this.deleted[k]) {
        out += this.chars[k];
      }
    }
    return out;
  }

  /** Where the element with this identity is, or -1 if it has not arrived here. */
  find(identity: number): number {
    for (let k = 0; k < this.ids.length; k++) {
      if (this.ids[k] === identity) {
        return k;
      }
    }
    return -1;
  }

  /** The element that is visible character number `position`, counting from 1; 0 is the start marker. */
  visible(position: number): number {
    let k = 0;
    let seen = 0;
    while (seen < position) {
      k += 1;
      if (!this.deleted[k]) {
        seen += 1;
      }
    }
    return k;
  }

  /** Put a new element at index `at` of the list. */
  place(at: number, identity: number, char: string): void {
    const node = this.nodes.create(Math.floor(identity / SITES), char);
    node.note(idName(identity));
    if (at < this.picture.length) {
      node.next = this.picture[at];
    }
    this.picture[at - 1].next = node;
    this.ids.splice(at, 0, identity);
    this.chars.splice(at, 0, char);
    this.deleted.splice(at, 0, false);
    this.picture.splice(at, 0, node);
  }

  /** The user of this replica types a character after visible character `position` (0: at the start). */
  type(position: number, char: string): Operation {
    this.clock += 1;
    const operation = new Operation(true, this.clock * SITES + this.site, this.ids[this.visible(position)], char);
    this.apply(operation);
    return operation;
  }

  /** The user of this replica deletes visible character number `position`, counting from 1. */
  erase(position: number): Operation {
    const operation = new Operation(false, 0, this.ids[this.visible(position)], '');
    this.apply(operation);
    return operation;
  }

  /** Apply an operation, local or from another replica. Return false, changing nothing, if the
   * character it refers to has not arrived here yet. */
  apply(operation: Operation): boolean {
    let at = this.find(operation.reference);
    if (at < 0) {
      return false;
    }
    if (!operation.insert) {
      this.deleted[at] = true;
      this.picture[at].mark('rejected'); // a tombstone: hidden from readers, kept as an anchor
      return true;
    }
    this.clock = Math.max(this.clock, Math.floor(operation.identity / SITES));
    at += 1;
    // Others may have inserted after the same character. The larger identity goes first, on every
    // replica, so skip the elements here that outrank the new one.
    while (at < this.ids.length && this.ids[at] > operation.identity) {
      at += 1;
    }
    this.place(at, operation.identity, operation.char);
    this.picture[at].mark('done');
    return true;
  }

  /** Take an operation from the network. Return the operations that could now be applied: this
   * one and any that were waiting for it, or none if it has to wait itself. */
  receive(operation: Operation): Operation[] {
    if (!this.apply(operation)) {
      this.waiting.push(operation);
      return [];
    }
    const applied = [operation];
    let progress = true;
    while (progress) {
      progress = false;
      for (let k = 0; k < this.waiting.length; k++) {
        if (this.apply(this.waiting[k])) {
          applied.push(this.waiting.splice(k, 1)[0]);
          progress = true;
          break;
        }
      }
    }
    return applied;
  }
}

/** Two replicas, the operations they have made, and a table of where each operation has got to. */
class Session {
  t: Tracer;
  replicas: Replica[];
  operations: Operation[] = [];
  delivered: boolean[][] = []; // for each operation, whether each replica has been sent it
  table: TracedGrid;

  constructor(start: string, t: Tracer) {
    this.t = t;
    this.replicas = [new Replica(1, start, t), new Replica(2, start, t)];
    this.table = t.table('operations', [], ['at A', 'at B']);
    this.showText();
  }

  showText(): void {
    for (const replica of this.replicas) {
      this.t.set(SITE_NAMES[replica.site] + ' reads', replica.text());
    }
  }

  /** Record an operation that replica `by` has just made and applied to itself. */
  made(operation: Operation, by: number): void {
    const row = this.table.addRow(operation.describe());
    operation.number = row;
    this.operations.push(operation);
    this.delivered.push([0 === by, 1 === by]);
    this.table.setText(row, by, 'made');
    this.table.mark(row, by, 'done');
    this.table.setText(row, 1 - by, '...');
    this.table.mark(row, 1 - by, 'frontier');
    this.showText();
  }

  /** The network hands operation `number` to replica `to`. */
  deliver(number: number, to: number): void {
    if (this.delivered[number][to]) {
      return;
    }
    this.delivered[number][to] = true;
    const applied = this.replicas[to].receive(this.operations[number]);
    if (applied.length === 0) {
      this.table.setText(number, to, 'wait');
      this.table.mark(number, to, 'visited');
      this.t.note(`Replica ${SITE_NAMES[to + 1]} has not yet seen ${idName(this.operations[number].reference)}, `
        + 'which this operation refers to: it is set aside until that character arrives');
    }
    for (const operation of applied) {
      this.table.setText(operation.number, to, 'ok');
      this.table.mark(operation.number, to, 'done');
    }
    this.showText();
  }
}

interface Step {
  do: string;
  operation?: number;
  to?: string;
  at?: string;
  position?: number;
  char?: string;
}

export function run(input: { start: string; steps: Step[]; meant?: string }, t: Tracer): void {
  t.legend('rejected', 'Deleted: a tombstone');
  t.legend('done', 'Applied');
  t.legend('frontier', 'On its way');
  t.legend('visited', 'Waiting for its anchor');
  const session = new Session(input.start, t);
  for (const step of input.steps) {
    if (step.do === 'deliver') {
      session.deliver(step.operation! - 1, 'AB'.indexOf(step.to!));
      continue;
    }
    const by = 'AB'.indexOf(step.at!);
    if (step.do === 'insert') {
      session.made(session.replicas[by].type(step.position!, step.char!), by);
    } else {
      session.made(session.replicas[by].erase(step.position!), by);
    }
  }
  for (let number = 0; number < session.operations.length; number++) { // whatever is still on its way arrives in the end
    for (let to = 0; to < 2; to++) {
      session.deliver(number, to);
    }
  }
  const a = session.replicas[0].text();
  const b = session.replicas[1].text();
  if (a !== b) {
    t.note(`The replicas disagree: A reads ${a} and B reads ${b}`);
  } else if (input.meant !== undefined && a !== input.meant) {
    t.note(`Both replicas read ${a}. They agree, but each author meant ${input.meant}: the same text `
      + 'everywhere is all that is promised, not the text anyone wanted');
  } else {
    t.note(`Both replicas read ${a}: the same operations, applied in different orders, gave the same text`);
  }
}
