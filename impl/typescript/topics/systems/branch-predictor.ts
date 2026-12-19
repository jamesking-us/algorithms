// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const SLOTS = 4; // entries in a table: a branch at address pc uses entry pc mod 4, and two history bits make 4 patterns
const ONE_BIT = 1; // rows of the predictors table; row 0 is always taken
const TWO_BIT = 2;
const HISTORY = 3;
const NAMES = ['always taken', 'one-bit', 'two-bit', 'history'];
const MISSES = SLOTS; // the column of wrong guesses

interface Branch {
  pc: number;
  pattern?: string;
  percent?: number;
}

/** The branches a small program executes, as [address, taken] pairs. Each round every branch runs
 * once, in order. A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever;
 * a branch with a percentage is taken at random that often. */
function branchTrace(branches: Branch[], rounds: number, prng: Prng): [number, boolean][] {
  const trace: [number, boolean][] = [];
  for (let r = 0; r < rounds; r++) {
    for (const branch of branches) {
      let taken: boolean;
      if (branch.pattern !== undefined) {
        const pattern = branch.pattern;
        taken = pattern[r % pattern.length] === 'T';
      } else {
        taken = prng.nextInt(100) < branch.percent!;
      }
      trace.push([branch.pc, taken]);
    }
  }
  return trace;
}

/** A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3. */
function counted(counter: number, taken: boolean): number {
  if (taken) {
    return counter < 3 ? counter + 1 : 3;
  }
  return counter > 0 ? counter - 1 : 0;
}

class Predictors {
  private readonly table: TracedGrid;
  private history = 0; // the last two outcomes as a number: older outcome in the high bit, taken = 1
  readonly misses = [0, 0, 0, 0];

  constructor(table: TracedGrid) {
    this.table = table;
    for (let slot = 0; slot < SLOTS; slot++) {
      table.set(ONE_BIT, slot, 0); // "not taken last time"
      table.set(TWO_BIT, slot, 1); // weakly not taken
      table.set(HISTORY, slot, 1);
    }
    for (let row = 0; row < 4; row++) {
      table.set(row, MISSES, 0);
    }
  }

  /** Every predictor guesses the branch at `pc`, then learns the outcome. Returns the four guesses. */
  branch(pc: number, taken: boolean): boolean[] {
    const table = this.table;
    const slot = pc % SLOTS;
    const last = table.get(ONE_BIT, slot);
    const counter = table.get(TWO_BIT, slot);
    const byHistory = table.get(HISTORY, this.history);
    const guesses = [true, last === 1, counter >= 2, byHistory >= 2];
    for (let row = 0; row < 4; row++) {
      if (guesses[row] !== taken) {
        this.misses[row] += 1;
        table.set(row, MISSES, this.misses[row]);
      }
    }
    if ((last === 1) !== taken) {
      table.set(ONE_BIT, slot, taken ? 1 : 0);
    }
    if (counted(counter, taken) !== counter) {
      table.set(TWO_BIT, slot, counted(counter, taken));
    }
    if (counted(byHistory, taken) !== byHistory) {
      table.set(HISTORY, this.history, counted(byHistory, taken));
    }
    this.history = (this.history * 2 + (taken ? 1 : 0)) % SLOTS;
    return guesses;
  }
}

export function run(input: { branches: Branch[]; rounds: number; seed: number }, t: Tracer): void {
  const trace = branchTrace(input.branches, input.rounds, new Prng(input.seed));
  const outcomes = t.text('outcomes', trace.map(([, taken]) => (taken ? 'T' : 'N')).join(''));
  const table = t.table('predictors', NAMES, ['0 / NN', '1 / NT', '2 / TN', '3 / TT', 'misses']);
  const chart = t.plot('accuracy', NAMES, 'branches seen', 'percent right');
  const predictors = new Predictors(table);
  let shown = -1;
  trace.forEach(([pc, taken], i) => {
    outcomes.pointer('now', i);
    if (pc !== shown) {
      shown = pc;
      t.set('branch', `address ${pc}, entry ${pc % SLOTS}`);
    }
    predictors.branch(pc, taken);
    for (let row = 0; row < 4; row++) {
      chart.add(NAMES[row], i + 1, (100.0 * (i + 1 - predictors.misses[row])) / (i + 1));
    }
  });
  outcomes.pointer('now', -1);
  const wrong = NAMES.map((name, row) => `${name} ${predictors.misses[row]}`).join(', ');
  t.note(`Wrong guesses out of ${trace.length}: ${wrong}`);
}
