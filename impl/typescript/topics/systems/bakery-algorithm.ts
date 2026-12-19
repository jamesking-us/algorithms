// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const CHOOSING = 0; // columns of the shared table
const NUMBER = 1;
// Where each thread is in its loop.
const OUTSIDE = 0;
const READING = 1;
const TAKING = 2;
const CHOSEN = 3;
const WAIT_CHOOSING = 4;
const WAIT_NUMBER = 5;
const INSIDE = 6;
const DONE = 7;
const MAX_STEPS = 400; // the scheduler stops here even if some thread has not finished

/** The next thread from j on that is not thread i itself. */
function after(i: number, j: number): number {
  return j === i ? j + 1 : j;
}

/** Does thread j, holding `other`, go before thread i, holding `mine`? Lower numbers go
 * first, and equal numbers are ordered by thread. */
function goesFirst(other: number, j: number, mine: number, i: number): boolean {
  return other !== 0 && (other < mine || (other === mine && j < i));
}

/** Run n threads that each enter the critical section `rounds` times. Return the most threads
 * that were ever inside it at once. */
function simulate(n: number, rounds: number, seed: number, useChoosing: boolean, t: Tracer): number {
  const names = Array.from({ length: n }, (_, i) => `T${i}`);
  const shared = t.table('shared', names, ['choosing', 'number']);
  const chart = t.plot('critical section', ['threads inside'], 'step', 'threads');
  for (let i = 0; i < n; i++) {
    shared.set(i, CHOOSING, 0);
    shared.set(i, NUMBER, 0);
  }
  const prng = new Prng(seed);
  const at: number[] = new Array<number>(n).fill(OUTSIDE);
  const j: number[] = new Array<number>(n).fill(0); // the thread each one is reading or waiting for
  const largest: number[] = new Array<number>(n).fill(0); // the largest number each has seen while choosing
  const entered: number[] = new Array<number>(n).fill(0);
  let inside = 0;
  let most = 0;
  let running = -1;
  chart.add('threads inside', 0, 0);
  for (let step = 1; step <= MAX_STEPS; step++) {
    const ready: number[] = [];
    for (let k = 0; k < n; k++) {
      if (at[k] !== DONE) {
        ready.push(k);
      }
    }
    if (ready.length === 0) {
      break;
    }
    const i = ready[prng.nextInt(ready.length)];
    if (i !== running) {
      running = i;
      t.set('running', names[i]);
    }

    if (at[i] === OUTSIDE) {
      // the doorway: announce, then look at every number
      markRow(shared, i, 'active');
      if (useChoosing) {
        shared.set(i, CHOOSING, 1);
      }
      largest[i] = 0;
      j[i] = after(i, 0);
      at[i] = READING;
    } else if (at[i] === READING) {
      const seen = shared.get(j[i], NUMBER);
      largest[i] = Math.max(largest[i], seen);
      j[i] = after(i, j[i] + 1);
      if (j[i] === n) {
        at[i] = TAKING;
      }
    } else if (at[i] === TAKING) {
      const number = largest[i] + 1;
      shared.set(i, NUMBER, number);
      for (let k = 0; k < n; k++) {
        if (k !== i && shared.value(k, NUMBER) === number) {
          t.note(`${names[i]} takes number ${number}, the same as ${names[k]}: a tie goes to the lower thread`);
        }
      }
      at[i] = CHOSEN;
    } else if (at[i] === CHOSEN) {
      // leave the doorway and start waiting for the others in turn
      if (useChoosing) {
        shared.set(i, CHOOSING, 0);
      }
      markRow(shared, i, 'frontier');
      j[i] = after(i, 0);
      at[i] = useChoosing ? WAIT_CHOOSING : WAIT_NUMBER;
    } else if (at[i] === WAIT_CHOOSING) {
      if (shared.get(j[i], CHOOSING) === 0) {
        // otherwise spin: j is still choosing
        at[i] = WAIT_NUMBER;
      }
    } else if (at[i] === WAIT_NUMBER) {
      const other = shared.get(j[i], NUMBER);
      if (!goesFirst(other, j[i], shared.value(i, NUMBER), i)) {
        // otherwise spin: j goes first
        j[i] = after(i, j[i] + 1);
        at[i] = useChoosing ? WAIT_CHOOSING : WAIT_NUMBER;
        if (j[i] === n) {
          // nobody goes first: enter
          at[i] = INSIDE;
          markRow(shared, i, 'path');
          chart.add('threads inside', step, inside);
          inside += 1;
          chart.add('threads inside', step, inside);
          most = Math.max(most, inside);
          if (inside > 1) {
            t.note(`${inside} threads are in the critical section at once: mutual exclusion is broken`);
          }
        }
      }
    } else if (at[i] === INSIDE) {
      // leave the critical section
      shared.set(i, NUMBER, 0);
      chart.add('threads inside', step, inside);
      inside -= 1;
      chart.add('threads inside', step, inside);
      entered[i] += 1;
      if (entered[i] === rounds) {
        at[i] = DONE;
        markRow(shared, i, 'done');
      } else {
        at[i] = OUTSIDE;
        markRow(shared, i, 'idle');
      }
    }
  }
  t.set('most inside at once', most);
  return most;
}

function markRow(shared: TracedGrid, i: number, state: string): void {
  shared.mark(i, CHOOSING, state);
  shared.mark(i, NUMBER, state);
}

export function run(input: { threads: number; rounds: number; seed: number; choosing: boolean }, t: Tracer): void {
  t.legend('active', 'Choosing');
  t.legend('frontier', 'Waiting');
  t.legend('path', 'In critical section');
  t.legend('done', 'Finished');
  simulate(input.threads, input.rounds, input.seed, input.choosing, t);
}
