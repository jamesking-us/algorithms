// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const TURN = 2; // rows 0 and 1 of the shared table are the flags
// The steps of each thread's loop.
const RAISE = 0;
const GIVE_TURN = 1;
const CHECK_FLAG = 2;
const CHECK_TURN = 3;
const CRITICAL = 4;
const LOWER = 5;
const LINES = [
  'flag[me] = 1',
  'turn = other',
  'while flag[other]',
  'and turn == other',
  'critical section',
  'flag[me] = 0',
];
// Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all.
const PROGRAMS = new Map<string, number[]>([
  ['peterson', [RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER]],
  ['turn-first', [GIVE_TURN, RAISE, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER]],
  ['flags-only', [RAISE, CHECK_FLAG, CRITICAL, LOWER]],
]);
const MAX_STEPS = 200; // the scheduler stops here even if a thread has not finished

class Peterson {
  private readonly program: number[];
  private readonly rounds: number;
  private readonly t: Tracer;
  private readonly shared: TracedGrid;
  private readonly code: TracedGrid;
  private readonly chart: TracedPlot;
  private readonly pc = [0, 0]; // the position in the program of each thread's next step
  private readonly done = [0, 0]; // rounds finished
  private inside = 0;
  private most = 0;

  constructor(variant: string, rounds: number, t: Tracer) {
    this.program = PROGRAMS.get(variant)!;
    this.rounds = rounds;
    this.t = t;
    this.shared = t.table('shared', ['flag[0]', 'flag[1]', 'turn'], ['value']);
    this.code = t.table(
      'program',
      ['T0', 'T1'],
      this.program.map((step) => LINES[step]),
    );
    this.chart = t.plot('critical section', ['threads inside'], 'step', 'threads');
    for (let row = 0; row < 3; row++) {
      this.shared.set(row, 0, 0);
    }
    for (let i = 0; i < 2; i++) {
      this.code.mark(i, 0, 'active');
    }
    this.chart.add('threads inside', 0, 0);
  }

  private at(i: number): number {
    return this.program[this.pc[i]];
  }

  /** Move thread i's program counter to `step`, and show where it is. */
  private go(i: number, step: number): void {
    this.code.mark(i, this.pc[i], 'idle');
    this.pc[i] = this.program.indexOf(step);
    this.code.mark(i, this.pc[i], step === CRITICAL ? 'path' : 'active');
  }

  /** Is every unfinished thread spinning on a flag that can no longer change? */
  private stuck(): boolean {
    for (let i = 0; i < 2; i++) {
      if (this.done[i] < this.rounds) {
        if (this.at(i) !== CHECK_FLAG || this.program.includes(CHECK_TURN) || this.shared.value(1 - i, 0) === 0) {
          return false;
        }
      }
    }
    return true;
  }

  /** Thread i carries out its next step, which reads or writes one shared variable. */
  private step(i: number, now: number): void {
    const other = 1 - i;
    const at = this.at(i);
    if (at === RAISE) {
      this.shared.set(i, 0, 1);
      this.go(i, this.program[this.pc[i] + 1]);
    } else if (at === GIVE_TURN) {
      this.shared.set(TURN, 0, other);
      this.go(i, this.program[this.pc[i] + 1]);
    } else if (at === CHECK_FLAG) {
      if (this.shared.get(other, 0) === 0) {
        this.enter(i, now); // the other thread does not want in
      } else if (this.program.includes(CHECK_TURN)) {
        this.go(i, CHECK_TURN);
      }
      // otherwise spin on the flag
    } else if (at === CHECK_TURN) {
      if (this.shared.get(TURN, 0) === other) {
        this.go(i, CHECK_FLAG); // the other thread has the turn: keep waiting
      } else {
        this.enter(i, now);
      }
    } else if (at === CRITICAL) {
      // leave the critical section
      this.chart.add('threads inside', now, this.inside);
      this.inside -= 1;
      this.chart.add('threads inside', now, this.inside);
      this.go(i, LOWER);
    } else {
      // LOWER
      this.shared.set(i, 0, 0);
      this.done[i] += 1;
      if (this.done[i] === this.rounds) {
        this.code.mark(i, this.pc[i], 'done');
      } else {
        this.go(i, this.program[0]);
      }
    }
  }

  private enter(i: number, now: number): void {
    this.go(i, CRITICAL);
    this.chart.add('threads inside', now, this.inside);
    this.inside += 1;
    this.chart.add('threads inside', now, this.inside);
    this.most = Math.max(this.most, this.inside);
    if (this.inside > 1) {
      this.t.note('Both threads are in the critical section: mutual exclusion is broken');
    }
  }

  /** Run the threads until both have finished their rounds. Return the most that were ever
   * inside the critical section at once. */
  simulate(schedule: string, seed: number): number {
    const prng = new Prng(seed);
    let running = -1;
    for (let now = 1; now <= MAX_STEPS; now++) {
      if (this.done[0] === this.rounds && this.done[1] === this.rounds) {
        break;
      }
      if (this.stuck()) {
        this.t.note("Both flags are up and each thread waits for the other's to fall: they wait for ever");
        break;
      }
      let i = now <= schedule.length ? Number(schedule[now - 1]) : prng.nextInt(2);
      if (this.done[i] === this.rounds) {
        i = 1 - i; // a finished thread has nothing left to run
      }
      if (i !== running) {
        running = i;
        this.t.set('running', `T${i}`);
      }
      this.step(i, now);
    }
    this.t.set('most inside at once', this.most);
    return this.most;
  }
}

export function run(input: { variant: string; rounds: number; schedule: string; seed: number }, t: Tracer): void {
  t.legend('active', 'Next step');
  t.legend('path', 'In critical section');
  t.legend('done', 'Finished');
  const peterson = new Peterson(input.variant, input.rounds, t);
  peterson.simulate(input.schedule, input.seed);
}
