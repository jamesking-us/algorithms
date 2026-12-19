// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
import type { TracedGrid, Tracer } from '#algoviz';

const LATENCY = new Map([
  ['ADD', 2],
  ['SUB', 2],
  ['MUL', 4],
  ['DIV', 8],
]); // cycles of execution
const ISSUE = 0; // columns of the instructions table
const EXECUTE = 1;
const WRITE = 2;
const OP = 0; // columns of the stations table
const VJ = 1;
const VK = 2;
const QJ = 3;
const QK = 4;
const LEFT = 5;
const VALUE = 0; // rows of the registers table
const WAITING = 1;
const REGISTERS = 8;

function compute(op: string, a: number, b: number): number {
  if (op === 'ADD') {
    return a + b;
  }
  if (op === 'SUB') {
    return a - b;
  }
  if (op === 'MUL') {
    return a * b;
  }
  if (b === 0) {
    return 0; // this toy machine defines x / 0 as 0
  }
  const quotient = Math.floor(Math.abs(a) / Math.abs(b)); // division truncates toward zero, as in the other languages
  return a < 0 !== b < 0 ? -quotient : quotient;
}

/** A reservation station: the instruction it holds, and for each operand a value or the tag of the
 * station that will produce it. */
class Station {
  readonly name: string;
  readonly kind: string; // "add" for ADD and SUB, "mul" for MUL and DIV
  busy = false;
  instruction = -1;
  op = '';
  sources: [number, number] = [0, 0]; // the registers it reads, to explain renaming
  vj = 0;
  vk = 0;
  qj = ''; // "" when the value is present
  qk = '';
  readyAt = 0; // the cycle its last operand arrived; it may start the cycle after
  started = 0; // 0 until execution starts
  left = 0;
  finished = 0; // the cycle execution finished, 0 until then
  result = 0;

  constructor(name: string, kind: string) {
    this.name = name;
    this.kind = kind;
  }
}

/** [op, destination, left source, right source], registers written F0 to F7. */
type Instruction = [string, string, string, string];

class Machine {
  private readonly t: Tracer;
  private broadcasting = false; // the common data bus variable is showing a result
  private readonly program: Instruction[];
  private readonly instructions: TracedGrid;
  private readonly stations: Station[];
  private readonly table: TracedGrid;
  private readonly registers: TracedGrid;
  private readonly value: number[];
  private readonly status: string[]; // the tag of the station that will write each register
  private issued = 0;
  private written = 0;
  private readonly explained = new Set<string>();

  constructor(program: Instruction[], values: number[], adders: number, multipliers: number, t: Tracer) {
    this.t = t;
    this.program = program;
    const labels = program.map((op, i) => `${i + 1} ${op[0]} ${op[1]},${op[2]},${op[3]}`);
    this.instructions = t.table('instructions', labels, ['issue', 'execute', 'write']);
    this.stations = [
      ...Array.from({ length: adders }, (_, k) => new Station(`Add${k + 1}`, 'add')),
      ...Array.from({ length: multipliers }, (_, k) => new Station(`Mult${k + 1}`, 'mul')),
    ];
    this.table = t.table(
      'stations',
      this.stations.map((s) => s.name),
      ['op', 'Vj', 'Vk', 'Qj', 'Qk', 'left'],
    );
    this.registers = t.table(
      'registers',
      ['value', 'waiting for'],
      Array.from({ length: REGISTERS }, (_, r) => `F${r}`),
    );
    this.value = [...values];
    this.status = new Array<string>(REGISTERS).fill('');
    for (let r = 0; r < REGISTERS; r++) {
      this.registers.set(VALUE, r, values[r]);
    }
  }

  private explain(key: string, text: string): void {
    if (!this.explained.has(key)) {
      this.explained.add(key);
      this.t.note(text);
    }
  }

  /** The oldest finished instruction broadcasts its result on the common data bus. */
  private writeResult(cycle: number): void {
    let best: Station | null = null;
    for (const s of this.stations) {
      if (s.busy && 0 < s.finished && s.finished < cycle && (best === null || s.instruction < best.instruction)) {
        best = s;
      }
    }
    if (best === null) {
      if (this.broadcasting) {
        this.broadcasting = false;
        this.t.set('common data bus', null);
      }
      return;
    }
    this.instructions.set(best.instruction, WRITE, cycle);
    this.instructions.mark(best.instruction, WRITE, 'done');
    this.broadcasting = true;
    this.t.set('common data bus', `${best.name} = ${best.result}`);
    this.stations.forEach((s, k) => {
      if (s.busy && s.qj === best.name) {
        s.vj = best.result;
        s.qj = '';
        s.readyAt = cycle;
        this.table.clear(k, QJ);
        this.table.set(k, VJ, best.result);
      }
      if (s.busy && s.qk === best.name) {
        s.vk = best.result;
        s.qk = '';
        s.readyAt = cycle;
        this.table.clear(k, QK);
        this.table.set(k, VK, best.result);
      }
    });
    const target = Number(this.program[best.instruction][1].slice(1));
    if (this.status[target] === best.name) {
      this.status[target] = '';
      this.value[target] = best.result;
      this.registers.set(VALUE, target, best.result);
      this.registers.clear(WAITING, target);
    } else {
      this.explain(
        'waw',
        `A later instruction has taken over F${target} since ${best.name} issued, so this ` +
          `result goes only to the stations waiting for ${best.name}, never into F${target}: ` +
          'the write-after-write hazard is gone',
      );
    }
    const k = this.stations.indexOf(best);
    for (let column = 0; column < 6; column++) {
      this.table.clear(k, column);
    }
    this.table.mark(k, OP, 'idle');
    best.busy = false;
    this.written += 1;
  }

  /** Every station whose operands are all present counts down its latency. */
  private execute(cycle: number): void {
    this.stations.forEach((s, k) => {
      if (!s.busy || s.finished > 0 || s.qj !== '' || s.qk !== '' || s.readyAt >= cycle) {
        return;
      }
      if (s.started === 0) {
        s.started = cycle;
        s.left = LATENCY.get(s.op)!;
        this.instructions.setText(s.instruction, EXECUTE, `${cycle}-`);
        this.instructions.mark(s.instruction, EXECUTE, 'active');
        this.table.mark(k, OP, 'active');
      }
      s.left -= 1;
      this.table.set(k, LEFT, s.left);
      if (s.left === 0) {
        s.finished = cycle;
        s.result = compute(s.op, s.vj, s.vk);
        this.instructions.setText(s.instruction, EXECUTE, `${s.started}-${cycle}`);
        this.instructions.mark(s.instruction, EXECUTE, 'idle');
        this.table.mark(k, OP, 'target');
      }
    });
  }

  /** The next instruction in program order goes to a free station of its kind, if there is one. */
  private issue(cycle: number): void {
    if (this.issued === this.program.length) {
      return;
    }
    const [op, dest, left, right] = this.program[this.issued];
    const kind = op === 'ADD' || op === 'SUB' ? 'add' : 'mul';
    let free = -1;
    for (let k = 0; k < this.stations.length; k++) {
      if (this.stations[k].kind === kind && !this.stations[k].busy) {
        free = k;
        break;
      }
    }
    if (free < 0) {
      this.explain(
        'stall',
        `No ${kind === 'add' ? 'add' : 'multiply'} station is free: instruction ` +
          `${this.issued + 1} cannot issue, and the ones behind it wait too, since issue is in order`,
      );
      return;
    }
    const s = this.stations[free];
    const d = Number(dest.slice(1));
    const j = Number(left.slice(1));
    const k = Number(right.slice(1));
    for (const other of this.stations) {
      // does a waiting instruction still need the old value of dest?
      if (other.busy && other.started === 0 && other.sources.includes(d)) {
        const tag = other.sources[0] === d ? other.qj : other.qk;
        const held = tag === '' ? `the value of F${d}` : `the tag ${tag}`;
        this.explain(
          'war',
          `${other.name} has not started and reads F${d}, which instruction ${this.issued + 1} ` +
            `is about to overwrite. It already holds ${held}, so the overwrite may go ` +
            'ahead: the write-after-read hazard is gone',
        );
      }
    }
    s.busy = true;
    s.instruction = this.issued;
    s.op = op;
    s.sources = [j, k];
    s.started = 0;
    s.finished = 0;
    s.readyAt = cycle;
    this.instructions.set(this.issued, ISSUE, cycle);
    this.table.setText(free, OP, `${this.issued + 1} ${op}`);
    this.table.mark(free, OP, 'frontier');
    if (this.status[j] !== '') {
      s.qj = this.status[j];
      this.table.setText(free, QJ, s.qj);
    } else {
      s.qj = '';
      s.vj = this.registers.get(VALUE, j);
      this.table.set(free, VJ, s.vj);
    }
    if (this.status[k] !== '') {
      s.qk = this.status[k];
      this.table.setText(free, QK, s.qk);
    } else {
      s.qk = '';
      s.vk = this.registers.get(VALUE, k);
      this.table.set(free, VK, s.vk);
    }
    this.status[d] = s.name;
    this.registers.setText(WAITING, d, s.name);
    this.issued += 1;
  }

  /** Cycle until every instruction has written its result. Returns the number of cycles. */
  run(): number {
    let cycle = 0;
    while (this.written < this.program.length) {
      cycle += 1;
      this.t.set('cycle', cycle);
      this.writeResult(cycle);
      this.execute(cycle);
      this.issue(cycle);
    }
    return cycle;
  }
}

export function run(
  input: { program: Instruction[]; registers: number[]; adders: number; multipliers: number },
  t: Tracer,
): void {
  t.legend('frontier', 'Waiting for an operand');
  t.legend('active', 'Executing');
  t.legend('target', 'Result waiting for the bus');
  t.legend('done', 'Result written');
  const program = input.program;
  const machine = new Machine(program, input.registers, input.adders, input.multipliers, t);
  const cycles = machine.run();
  const serial = program.reduce((sum, op) => sum + LATENCY.get(op[0])! + 2, 0);
  t.note(
    `${program.length} instructions in ${cycles} cycles; one at a time, issue, execute and write would take ${serial}`,
  );
}
