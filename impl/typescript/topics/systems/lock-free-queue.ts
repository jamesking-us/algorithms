// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
import type { TracedGrid, TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

const OP = 0; // the first column of the threads table: what the thread is doing
const HEAD = 1; // the queue's steps, and their columns
const TAIL = 2;
const NEXT = 3;
const CAS_NEXT = 4;
const CAS_TAIL = 5;
const CAS_HEAD = 6;
const QUEUE_COLUMNS = ['op', 'head', 'tail', 'next', 'CAS next', 'CAS tail', 'CAS head'];
const TOP = 1; // the stack's steps, and their columns
const AFTER = 2;
const CAS_TOP = 3;
const VERSION = 4;
const STACK_COLUMNS = ['op', 'top', 'next', 'CAS top', 'version'];
const MAX_STEPS = 400; // the scheduler stops here whatever happens

/** An operation: ["enq", value], ["deq"], ["push", value] or ["pop"]. */
type Op = [string, ...number[]];

/** One thread: its list of operations, where it is in the current one, and its local variables. */
class Thread {
  readonly ops: Op[];
  at = 0; // the operation it is on
  pc = -1; // the column of its next step; -1 between operations
  node: TracedNode | null = null; // the node it is adding
  first: TracedNode | null = null; // its snapshot of head (queue) or top (stack)
  tail: TracedNode | null = null;
  next: TracedNode | null = null;
  version = 0;
  linked = false; // an enqueue has linked its node and only has the tail left to move
  stale = false; // a compare-and-swap failed: the snapshot is to be thrown away and read again
  failedAt = -1; // the column of that compare-and-swap
  shown: number[] = []; // the columns of its row that hold a snapshot or a result

  constructor(ops: Op[]) {
    this.ops = ops;
  }

  finished(): boolean {
    return this.at === this.ops.length;
  }
}

/** What the queue and the stack share: the threads, their table, and the scheduler. */
abstract class Machine {
  protected readonly t: Tracer;
  protected readonly threads: Thread[];
  protected readonly table: TracedGrid;
  protected readonly label: string[] = []; // by node number
  protected readonly results: number[] = [];
  private failed = 0; // compare-and-swaps that failed
  private running = -1;

  constructor(columns: string[], threads: Op[][], t: Tracer) {
    this.t = t;
    this.threads = threads.map((ops) => new Thread(ops));
    this.table = t.table(
      'threads',
      threads.map((_, i) => `T${i}`),
      columns,
    );
  }

  protected name(node: TracedNode | null): string {
    return node === null ? 'nil' : this.label[node.id];
  }

  /** Write a snapshot or a result into thread i's row. */
  protected show(i: number, column: number, text: string): void {
    this.table.setText(i, column, text);
    this.threads[i].shown.push(column);
  }

  /** Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped. */
  protected goto(i: number, column: number): void {
    const thread = this.threads[i];
    if (thread.pc >= 0) {
      this.table.mark(i, thread.pc, thread.pc === thread.failedAt ? 'target' : 'idle');
    }
    thread.pc = column;
    if (column >= 0) {
      this.table.mark(i, column, 'active');
    }
  }

  /** Forget thread i's snapshot: it is about to read everything again. */
  private wipe(i: number): void {
    const thread = this.threads[i];
    for (const column of thread.shown) {
      this.table.clear(i, column);
    }
    if (thread.failedAt >= 0) {
      this.table.mark(i, thread.failedAt, thread.failedAt === thread.pc ? 'active' : 'idle');
    }
    thread.shown = [];
    thread.failedAt = -1;
    thread.stale = false;
  }

  protected fail(i: number, column: number, why: string): void {
    this.show(i, column, 'fail');
    this.threads[i].failedAt = column;
    this.failed += 1;
    this.t.set('failed compare-and-swaps', this.failed);
    this.t.note(`T${i}: ${why}`);
  }

  /** Send thread i back to its first step. Its row keeps the failed attempt until it runs again. */
  protected retry(i: number, column: number): void {
    this.threads[i].stale = true;
    this.goto(i, column);
  }

  protected finish(i: number): void {
    const thread = this.threads[i];
    thread.at += 1;
    this.goto(i, -1);
    if (thread.finished()) {
      this.table.mark(i, OP, 'done');
    }
  }

  protected abstract begin(i: number): void;

  protected abstract step(i: number): void;

  /** Run the scripted steps, then let the threads take turns until every operation is done. */
  simulate(schedule: string): void {
    let steps = 0;
    let turn = 0;
    while (steps < MAX_STEPS && !this.threads.every((thread) => thread.finished())) {
      let i: number;
      if (steps < schedule.length) {
        i = Number(schedule[steps]);
      } else {
        i = turn % this.threads.length;
        turn += 1;
      }
      steps += 1;
      if (i >= this.threads.length || this.threads[i].finished()) {
        continue;
      }
      if (i !== this.running) {
        this.running = i;
        this.t.set('running', `T${i}`);
      }
      if (this.threads[i].pc < 0) {
        this.wipe(i);
        this.begin(i);
      } else if (this.threads[i].stale) {
        this.wipe(i);
      }
      this.step(i);
    }
  }
}

class MichaelScottQueue extends Machine {
  private readonly nodes: TracedNodes;
  private readonly taken: TracedList<number>;
  private head: TracedNode;
  private tail: TracedNode;

  constructor(initial: number[], threads: Op[][], t: Tracer) {
    super(QUEUE_COLUMNS, threads, t);
    this.nodes = t.nodes('queue', 'list');
    this.taken = t.list('dequeued');
    this.head = this.create(0, 'D'); // the dummy node: the first value is in the node after head
    this.head.mark('visited');
    this.tail = this.head;
    for (const value of initial) {
      const node = this.create(value, String(value));
      this.tail.next = node;
      this.tail = node;
    }
    this.nodes.pointer('head', this.head);
    this.nodes.pointer('tail', this.tail);
  }

  private create(value: number, label: string): TracedNode {
    const node = this.nodes.create(value, label);
    this.label.push(label);
    return node;
  }

  protected begin(i: number): void {
    const thread = this.threads[i];
    const op = thread.ops[thread.at];
    this.table.setText(i, OP, op[0]);
    thread.linked = false;
    if (op[0] === 'enq') {
      thread.node = this.create(op[1], String(op[1])); // private until it is linked
      this.goto(i, TAIL);
    } else {
      this.goto(i, HEAD);
    }
  }

  /** Thread i takes its next step: one read or one compare-and-swap of shared memory. */
  protected step(i: number): void {
    const thread = this.threads[i];
    const enqueue = thread.ops[thread.at][0] === 'enq';
    if (thread.pc === HEAD) {
      thread.first = this.head;
      this.show(i, HEAD, this.name(thread.first));
      this.goto(i, TAIL);
    } else if (thread.pc === TAIL) {
      thread.tail = this.tail;
      this.show(i, TAIL, this.name(thread.tail));
      this.goto(i, NEXT);
    } else if (thread.pc === NEXT) {
      thread.next = enqueue ? thread.tail!.next : thread.first!.next;
      this.show(i, NEXT, this.name(thread.next));
      if (enqueue) {
        if (thread.next === null) {
          this.goto(i, CAS_NEXT);
        } else {
          this.t.note(
            `T${i}: a node already follows the tail it read, so the tail is lagging. Help it forward first`,
          );
          this.goto(i, CAS_TAIL);
        }
      } else if (thread.first !== thread.tail) {
        this.goto(i, CAS_HEAD);
      } else if (thread.next === null) {
        this.t.note(`T${i}: head and tail are the same node and nothing follows it: the queue is empty`);
        this.finish(i);
      } else {
        this.t.note(
          `T${i}: head and tail are the same node, yet a node follows it: the tail is lagging. Help it forward first`,
        );
        this.goto(i, CAS_TAIL);
      }
    } else if (thread.pc === CAS_NEXT) {
      // link the new node after the tail this thread read, if nothing follows it yet
      if (thread.tail!.next === null) {
        thread.tail!.next = thread.node;
        this.show(i, CAS_NEXT, 'ok');
        thread.linked = true;
        this.goto(i, CAS_TAIL);
      } else {
        this.fail(
          i,
          CAS_NEXT,
          `${this.name(thread.tail)}.next is no longer nil: another thread linked its node first. Read again`,
        );
        this.retry(i, TAIL);
      }
    } else if (thread.pc === CAS_TAIL) {
      // move the shared tail on, if it is still the node this thread read
      const target = thread.linked ? thread.node! : thread.next!;
      if (this.tail === thread.tail) {
        this.tail = target;
        this.nodes.pointer('tail', target);
        this.show(i, CAS_TAIL, 'ok');
      } else if (thread.linked) {
        this.fail(i, CAS_TAIL, 'the tail has moved already: another thread helped. Nothing is left to do');
      } else {
        this.fail(i, CAS_TAIL, 'the tail has moved already. Read again');
      }
      if (thread.linked) {
        this.finish(i);
      } else {
        this.retry(i, enqueue ? TAIL : HEAD);
      }
    } else {
      // CAS_HEAD: move the shared head on, if it is still the node this thread read
      if (this.head === thread.first) {
        const old = this.head;
        this.head = thread.next!;
        this.nodes.pointer('head', this.head);
        const value = this.head.value;
        this.head.mark('visited'); // the node whose value was taken is the new dummy
        this.nodes.free(old);
        this.taken.append(value);
        this.results.push(value);
        this.show(i, CAS_HEAD, 'ok');
        this.finish(i);
      } else {
        this.fail(i, CAS_HEAD, 'the head has moved: another thread took that value. Read again');
        this.retry(i, HEAD);
      }
    }
  }

  /** The values in the queue, front first, untraced. */
  contents(): number[] {
    const values: number[] = [];
    let node = this.head.next;
    while (node !== null) {
      values.push(node.peek());
      node = node.next;
    }
    return values;
  }
}

/** A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first. */
class TreiberStack extends Machine {
  private readonly versioned: boolean;
  private readonly nodes: TracedNodes;
  private readonly taken: TracedList<number>;
  private readonly value: number[] = []; // by node number
  private readonly free: TracedNode[] = [];
  private top: TracedNode | null = null;
  private changes = 0; // successful compare-and-swaps of top: the version counter, when one is used

  constructor(initial: number[], threads: Op[][], versioned: boolean, t: Tracer) {
    super(versioned ? STACK_COLUMNS : STACK_COLUMNS.slice(0, 4), threads, t);
    this.versioned = versioned;
    this.nodes = t.nodes('stack', 'list');
    this.taken = t.list('popped');
    let below: TracedNode | null = null;
    for (const value of initial) {
      // the top of the stack comes first
      const node = this.allocate(value);
      if (below === null) {
        this.top = node;
      } else {
        below.next = node;
      }
      below = node;
    }
    this.nodes.pointer('top', this.top);
    if (versioned) {
      t.set('version', 0);
    }
  }

  /** A node for the value: the one freed longest ago, or a new one if none is free. */
  private allocate(value: number): TracedNode {
    let node: TracedNode;
    if (this.free.length > 0) {
      node = this.free.shift()!;
      node.mark('idle');
      this.value[node.id] = value;
    } else {
      const label = String.fromCharCode(65 + this.label.length);
      node = this.nodes.create(value, label);
      this.label.push(label);
      this.value.push(value);
    }
    node.note(String(value));
    return node;
  }

  protected begin(i: number): void {
    const thread = this.threads[i];
    this.table.setText(i, OP, thread.ops[thread.at][0]);
    thread.node = null;
    this.goto(i, TOP);
  }

  /** Thread i takes its next step: one read or one compare-and-swap of shared memory. */
  protected step(i: number): void {
    const thread = this.threads[i];
    const op = thread.ops[thread.at];
    if (thread.pc === TOP) {
      if (op[0] === 'push' && thread.node === null) {
        thread.node = this.allocate(op[1]);
      }
      thread.first = this.top;
      thread.version = this.changes;
      this.show(i, TOP, this.name(thread.first));
      if (this.versioned) {
        this.show(i, VERSION, String(thread.version));
      }
      if (op[0] === 'push') {
        thread.node!.next = thread.first; // its own node, not yet shared
        this.goto(i, CAS_TOP);
      } else if (thread.first === null) {
        this.t.note(`T${i}: top is nil: the stack is empty`);
        this.finish(i);
      } else {
        this.goto(i, AFTER);
      }
    } else if (thread.pc === AFTER) {
      thread.next = thread.first!.next;
      this.show(i, AFTER, this.name(thread.next));
      this.goto(i, CAS_TOP);
    } else {
      // CAS_TOP: change the shared top, if it is still the node (and the version) this thread read
      const sameNode = this.top === thread.first;
      if (sameNode && (thread.version === this.changes || !this.versioned)) {
        if (thread.version !== this.changes) {
          this.t.note(
            `T${i}: top is ${this.name(this.top)}, as it was when T${i} read it, so the compare-and-swap ` +
              `succeeds. But top changed ${this.changes - thread.version} times in between: ` +
              `this is not the ${this.name(this.top)} that T${i} saw`,
          );
        }
        if (op[0] === 'push') {
          this.top = thread.node;
        } else {
          const first = thread.first!;
          this.top = thread.next;
          this.taken.append(this.value[first.id]);
          this.results.push(this.value[first.id]);
          this.free.push(first);
          first.mark('frontier');
        }
        this.changes += 1;
        this.nodes.pointer('top', this.top);
        if (this.versioned) {
          this.t.set('version', this.changes);
        }
        this.show(i, CAS_TOP, 'ok');
        this.finish(i);
      } else {
        if (sameNode) {
          this.fail(
            i,
            CAS_TOP,
            `top is ${this.name(this.top)} again, but the version is ${this.changes}, ` +
              `not ${thread.version}: the stack changed in between. Read again`,
          );
        } else {
          this.fail(i, CAS_TOP, 'top has changed. Read again');
        }
        this.retry(i, TOP);
      }
    }
  }

  /** The values on the stack, top first, untraced. Follows at most as many links as there are nodes. */
  contents(): number[] {
    const values: number[] = [];
    let node = this.top;
    while (node !== null && values.length < this.label.length) {
      values.push(this.value[node.id]);
      node = node.next;
    }
    return values;
  }

  /** Is free memory linked into the stack? */
  corrupt(): boolean {
    let node = this.top;
    for (let k = 0; k <= this.label.length; k++) {
      if (node === null) {
        return false;
      }
      if (this.free.includes(node)) {
        return true;
      }
      node = node.next;
    }
    return true; // more links than nodes: the stack goes round in a circle
  }
}

interface Input {
  structure: string;
  initial: number[];
  threads: Op[][];
  schedule: string;
  versioned: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Next step');
  t.legend('target', 'Failed compare-and-swap');
  t.legend('done', 'Thread finished');
  if (input.structure === 'queue') {
    t.legend('visited', 'Dummy node');
    const queue = new MichaelScottQueue(input.initial, input.threads, t);
    queue.simulate(input.schedule);
    t.set(
      'left in the queue',
      queue
        .contents()
        .map((value) => String(value))
        .join(' '),
    );
  } else {
    t.legend('frontier', 'Free memory');
    const stack = new TreiberStack(input.initial, input.threads, input.versioned, t);
    stack.simulate(input.schedule);
    t.set(
      'left on the stack',
      stack
        .contents()
        .map((value) => String(value))
        .join(' '),
    );
    if (stack.corrupt()) {
      t.note('The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time');
    }
  }
}
