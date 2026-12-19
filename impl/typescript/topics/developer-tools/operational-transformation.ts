// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const SERVER = 0; // the columns of the table: where an operation acts at the server, and at the other client
const OTHER = 1;

class Op {
  kind: string; // "insert", "delete", or "nothing" once there is nothing left to do
  position: number;
  char: string;
  site: number; // the client that made it: 0 for A, 1 for B

  constructor(kind: string, position: number, char: string, site: number) {
    this.kind = kind;
    this.position = position;
    this.char = char;
    this.site = site;
  }

  at(position: number): Op {
    return new Op(this.kind, position, this.char, this.site);
  }

  describe(): string {
    if (this.kind === 'insert') {
      return `insert ${this.char} at ${this.position}`;
    }
    return `delete at ${this.position}`;
  }
}

/** Both operations were made on the same text. Return `op` as it has to be applied to a copy on
 * which `against` has already been applied. */
function transform(op: Op, against: Op): Op {
  if (op.kind === 'nothing' || against.kind === 'nothing') {
    return op;
  }
  if (against.kind === 'insert') {
    if (op.position < against.position) {
      return op;
    }
    if (op.kind === 'insert' && op.position === against.position && op.site < against.site) {
      return op; // two insertions at one place: the lower client goes first, on every copy
    }
    return op.at(op.position + 1);
  }
  if (op.position < against.position || (op.kind === 'insert' && op.position === against.position)) {
    return op;
  }
  if (op.position > against.position) {
    return op.at(op.position - 1);
  }
  return new Op('nothing', op.position, '', op.site); // both deleted the same character
}

/** Carry out an operation on a copy of the text. A position past the end, which only an
 * untransformed operation can have, is treated as the end. */
function apply(copy: TracedText, op: Op, state: string): void {
  if (op.kind === 'insert') {
    const position = Math.min(op.position, copy.size());
    copy.insert(position, op.char);
    copy.mark(position, state);
  } else if (op.kind === 'delete' && op.position < copy.size()) {
    copy.remove(op.position);
  }
}

/** Write into the table where an operation acted on another copy. */
function show(table: TracedGrid, row: number, column: number, made: Op, applied: Op): void {
  if (applied.kind === 'nothing') {
    table.setText(row, column, 'none');
    table.mark(row, column, 'frontier');
    return;
  }
  table.set(row, column, applied.position);
  if (applied.position !== made.position) {
    table.mark(row, column, 'frontier');
  }
}

/** One round: A and B each make an operation on the same text without knowing of the other's.
 * The server takes A's first. */
function editTogether(a: Op, b: Op, clientA: TracedText, server: TracedText, clientB: TracedText, table: TracedGrid,
  transforming: boolean, t: Tracer): void {
  t.set('phase', 'both clients edit');
  const rowA = table.addRow('A: ' + a.describe());
  apply(clientA, a, 'done');
  const rowB = table.addRow('B: ' + b.describe());
  apply(clientB, b, 'done');

  t.set('phase', 'the server orders them');
  apply(server, a, 'path');
  show(table, rowA, SERVER, a, a);
  const bAfterA = transforming ? transform(b, a) : b; // B did not know of a when it made b
  apply(server, bAfterA, 'path');
  show(table, rowB, SERVER, b, bAfterA);

  t.set('phase', 'the clients catch up');
  apply(clientA, bAfterA, 'path'); // A is where the server was when it applied b
  show(table, rowB, OTHER, b, bAfterA);
  const aAfterB = transforming ? transform(a, b) : a; // B has applied its own b already
  apply(clientB, aAfterB, 'path');
  show(table, rowA, OTHER, a, aAfterB);
}

interface Step {
  do: string;
  at: number;
  char?: string;
}

function read(step: Step, site: number): Op {
  return new Op(step.do, step.at, step.do === 'insert' ? step.char! : '', site);
}

interface Input {
  text: string;
  transform: boolean;
  rounds: { A: Step; B: Step }[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Typed on this copy');
  t.legend('path', 'Arrived from elsewhere');
  t.legend('frontier', 'Changed by transformation');
  const clientA = t.text('client A', input.text);
  const server = t.text('server', input.text);
  const clientB = t.text('client B', input.text);
  const table = t.table('where each operation acts', [], ['at the server', 'at the other client']);
  const transforming = input.transform;
  for (const step of input.rounds) {
    editTogether(read(step.A, 0), read(step.B, 1), clientA, server, clientB, table, transforming, t);
    if (clientA.toString() !== clientB.toString()) {
      break;
    }
  }
  const a = clientA.toString();
  const b = clientB.toString();
  if (a !== b || a !== server.toString()) {
    t.note(`The copies have diverged: A reads ${a}, the server reads ${server.toString()} and B reads ${b}. `
      + 'A position made on one text was used on another');
  } else if (transforming) {
    t.note(`All three copies read ${a}. On each copy, an operation that arrived from elsewhere was first `
      + 'adjusted for what that copy had already taken');
  } else {
    t.note(`All three copies read ${a}, with nothing transformed: this time the operations happened to give `
      + 'the same text in either order');
  }
}
