// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
import type { TracedGrid, Tracer } from '#algoviz';

const READ = 0; // bus messages, as counted
const READ_EXCLUSIVE = 1;
const INVALIDATE = 2;
const WRITE_BACK = 3;
const MESSAGES = ['read', 'read-excl', 'invalidate', 'write-back'];
const MARKS = new Map([
  ['M', 'path'],
  ['E', 'done'],
  ['S', 'tree'],
  ['I', 'rejected'],
]);

/** The name of a memory line: A, B, C, ... */
function lineName(line: number): string {
  return String.fromCharCode(65 + line);
}

/** One line of a core's cache: which memory line it holds, in what state, and the words. */
class Line {
  line = -1; // the memory line held, -1 if none
  state = 'I';
  data: number[];

  constructor(words: number) {
    this.data = new Array<number>(words).fill(0);
  }
}

/** The memory, the cores' caches and the bus that joins them. */
class Bus {
  private readonly t: Tracer;
  private readonly slots: number;
  private readonly memory: number[][];
  private readonly caches: Line[][];
  private readonly table: TracedGrid;
  private readonly messages: TracedGrid;
  readonly count = [0, 0, 0, 0];
  private readonly explained = new Set<string>();

  constructor(cores: number, slots: number, lines: number, words: number, t: Tracer) {
    this.t = t;
    this.slots = slots;
    this.memory = Array.from({ length: lines }, () => new Array<number>(words).fill(0));
    this.caches = Array.from({ length: cores }, () => Array.from({ length: slots }, () => new Line(words)));
    this.table = t.table(
      'caches',
      [...Array.from({ length: cores }, (_, c) => `core ${c}`), 'memory'],
      Array.from({ length: lines }, (_, line) => lineName(line)),
    );
    this.messages = t.table('bus messages', MESSAGES, ['sent']);
    for (let message = 0; message < MESSAGES.length; message++) {
      this.messages.set(message, 0, 0);
    }
    for (let line = 0; line < lines; line++) {
      this.showMemory(line);
    }
  }

  /** A note the first time each situation arises. */
  private explain(key: string, text: string): void {
    if (!this.explained.has(key)) {
      this.explained.add(key);
      this.t.note(text);
    }
  }

  private send(message: number): void {
    this.count[message] += 1;
    this.messages.set(message, 0, this.count[message]);
  }

  private showMemory(line: number): void {
    this.table.setText(this.caches.length, line, this.memory[line].map((word) => String(word)).join(','));
  }

  /** Draw a core's copy of a line: its state, and its words if they can be used. */
  private show(core: number, entry: Line): void {
    const text =
      entry.state === 'I' ? entry.state : entry.state + ' ' + entry.data.map((word) => String(word)).join(',');
    this.table.setText(core, entry.line, text);
    this.table.mark(core, entry.line, MARKS.get(entry.state)!);
  }

  private setState(core: number, entry: Line, state: string): void {
    entry.state = state;
    this.show(core, entry);
  }

  /** A modified copy goes back to memory, which is up to date again. */
  private writeBack(_core: number, entry: Line): void {
    this.send(WRITE_BACK);
    this.memory[entry.line] = [...entry.data];
    this.showMemory(entry.line);
  }

  /** The slot of `core`'s cache where `line` goes, emptied if it holds another line. */
  private makeRoom(core: number, line: number): Line {
    const entry = this.caches[core][line % this.slots];
    if (entry.line !== line && entry.line >= 0) {
      const name = lineName(entry.line);
      if (entry.state === 'M') {
        this.explain(
          'evict',
          `Core ${core} needs the slot that holds line ${name}, which it has ` +
            `modified: it writes ${name} back to memory before dropping it`,
        );
        this.writeBack(core, entry);
      }
      this.table.clear(core, entry.line);
      this.table.mark(core, entry.line, 'idle');
      entry.line = -1;
      entry.state = 'I';
    }
    return entry;
  }

  /** Every other cache sees `core`'s message about `line`: a modified copy is written back; for a
   * read the copies become shared, for a read-exclusive or an invalidate they become invalid.
   * Returns whether any other cache held a copy. */
  private snoop(core: number, line: number, exclusive: boolean): boolean {
    const name = lineName(line);
    let shared = false;
    for (let other = 0; other < this.caches.length; other++) {
      const entry = this.caches[other][line % this.slots];
      if (other === core || entry.line !== line || entry.state === 'I') {
        continue;
      }
      shared = true;
      if (entry.state === 'M') {
        this.explain(
          'flush',
          `Core ${other} holds ${name} modified, so memory is stale: it writes the ` +
            `line back as it answers core ${core}`,
        );
        this.writeBack(other, entry);
      }
      if (exclusive) {
        this.setState(other, entry, 'I');
      } else if (entry.state !== 'S') {
        this.setState(other, entry, 'S');
      }
    }
    return shared;
  }

  read(core: number, address: number, words: number): void {
    const line = Math.floor(address / words);
    const name = lineName(line);
    let entry = this.caches[core][line % this.slots];
    if (entry.line === line && entry.state !== 'I') {
      this.t.set('bus', `nothing: core ${core} has ${name} (${entry.state})`);
      return;
    }
    entry = this.makeRoom(core, line);
    this.t.set('bus', `core ${core}: read ${name}`);
    this.send(READ);
    const shared = this.snoop(core, line, false);
    entry.line = line;
    entry.data = [...this.memory[line]];
    this.setState(core, entry, shared ? 'S' : 'E');
    if (!shared) {
      this.explain(
        'exclusive',
        `No other cache has ${name}: core ${core} gets it Exclusive, and may ` +
          'later write it without asking anyone',
      );
    } else {
      this.explain(
        'shared',
        `Another cache has ${name} too: both copies are Shared, and either core must ask before writing`,
      );
    }
  }

  write(core: number, address: number, words: number, value: number): void {
    const line = Math.floor(address / words);
    const word = address % words;
    const name = lineName(line);
    let entry = this.caches[core][line % this.slots];
    if (entry.line === line && (entry.state === 'M' || entry.state === 'E')) {
      if (entry.state === 'E') {
        this.explain(
          'silent',
          `Core ${core} holds ${name} Exclusive: it writes without a bus message, and the line becomes Modified`,
        );
      }
      this.t.set('bus', `nothing: core ${core} owns ${name}`);
    } else if (entry.line === line && entry.state === 'S') {
      this.t.set('bus', `core ${core}: invalidate ${name}`);
      this.send(INVALIDATE);
      this.snoop(core, line, true);
      this.explain(
        'invalidate',
        `Core ${core} has ${name} Shared: before writing it tells the other caches to drop their copies`,
      );
    } else {
      entry = this.makeRoom(core, line);
      this.t.set('bus', `core ${core}: read-exclusive ${name}`);
      this.send(READ_EXCLUSIVE);
      this.snoop(core, line, true);
      entry.line = line;
      entry.data = [...this.memory[line]];
      this.explain(
        'rfo',
        `Core ${core} does not have ${name}: it reads it for ownership, which ` +
          'invalidates every other copy in the same message',
      );
    }
    entry.data[word] = value;
    this.setState(core, entry, 'M');
  }
}

/** [core, "read", address] or [core, "write", address, value]. */
type Op = [number, 'read', number] | [number, 'write', number, number];

/** An operation as it is shown in the program queue, such as "c1 write A0=5". */
function describe(op: Op, words: number): string {
  const where = lineName(Math.floor(op[2] / words)) + String(op[2] % words);
  if (op[1] === 'read') {
    return `c${op[0]} read ${where}`;
  }
  return `c${op[0]} write ${where}=${op[3]}`;
}

export function run(
  input: { words: number; cores: number; slots: number; lines: number; ops: Op[] },
  t: Tracer,
): void {
  t.legend('path', 'Modified');
  t.legend('done', 'Exclusive');
  t.legend('tree', 'Shared');
  t.legend('rejected', 'Invalid');
  const words = input.words;
  const bus = new Bus(input.cores, input.slots, input.lines, words, t);
  const program = t.symbolQueue('program');
  for (const op of input.ops) {
    program.push(describe(op, words));
  }
  for (const op of input.ops) {
    program.pop();
    if (op[1] === 'read') {
      bus.read(op[0], op[2], words);
    } else {
      bus.write(op[0], op[2], words, op[3]);
    }
  }
  t.set('bus', null);
  t.note(
    `Bus messages: ${bus.count.reduce((a, b) => a + b, 0)} for ${input.ops.length} operations, ` +
      `${bus.count[WRITE_BACK]} of them write-backs to memory`,
  );
}
