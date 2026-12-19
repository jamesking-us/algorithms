// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
import type { TracedGrid, Tracer } from '#algoviz';

const RUNS = 0; // the columns of a workflow's table
const RESULT = 1;
const UNDONE = 2;
const LOGGED = 0; // the column of the log

type Crash = [number, string];

/** Is the next crash point the one given? */
function strikes(crashes: Crash[], next: number, s: number, when: string): boolean {
  return next < crashes.length && crashes[next][0] === s && crashes[next][1] === when;
}

/** Run the steps in order until all are done, restarting from the top after every crash. With a
 * log, a step that is in it is replayed, not run. crashes lists the crash points in the order they
 * strike: [s, "before"] just before step s really runs, [s, "after"] after its side effect but
 * before its result is logged. With a log, once step rewindAfter is first logged the workflow is
 * rewound to the checkpoint after the first rewindTo steps (-1 for no rewind). Return how often
 * each step really ran, how often it was undone, and the results of the last run. */
function runWorkflow(
  t: Tracer,
  names: string[],
  table: TracedGrid,
  log: TracedGrid | null,
  crashes: Crash[],
  rewindAfter: number,
  rewindTo: number,
): [number[], number[], number[]] {
  const n = names.length;
  const runs = new Array<number>(n).fill(0);
  const undone = new Array<number>(n).fill(0);
  const results = new Array<number>(n).fill(0);
  let entries = 0; // steps whose results are in the log
  let nextCrash = 0;
  let rewound = false;
  let starts = 0;
  while (true) {
    starts += 1;
    t.set('process starts', starts);
    let crashed = false;
    let s = 0;
    while (s < n && !crashed) {
      if (log !== null && s < entries) {
        // replay: take the logged result, do nothing
        results[s] = log.get(s, LOGGED);
        table.set(s, RESULT, results[s]);
        table.mark(s, RESULT, 'visited');
        s += 1;
        continue;
      }
      if (strikes(crashes, nextCrash, s, 'before')) {
        nextCrash += 1;
        crashed = true;
        continue;
      }
      runs[s] += 1; // the side effect happens in the world
      table.set(s, RUNS, runs[s]);
      if (runs[s] - undone[s] > 1) {
        table.mark(s, RUNS, 'rejected');
      }
      results[s] = 100 * (s + 1) + runs[s];
      table.set(s, RESULT, results[s]);
      if (strikes(crashes, nextCrash, s, 'after')) {
        nextCrash += 1;
        crashed = true;
        continue;
      }
      if (log !== null) {
        // the checkpoint: the result is safe before the next step starts
        if (entries === log.rows()) {
          log.addRow(names[s]);
        }
        log.set(entries, LOGGED, results[s]);
        log.mark(entries, LOGGED, 'done');
        entries += 1;
        if (s === rewindAfter && !rewound) {
          rewound = true;
          t.note(
            `Rewind to the checkpoint after ${rewindTo > 0 ? names[rewindTo - 1] : 'the start'}: ` +
              'the later steps are undone, newest first, and their log records dropped',
          );
          for (let k = entries - 1; k > rewindTo - 1; k--) {
            undone[k] += 1;
            results[k] = 0;
            table.set(k, UNDONE, undone[k]);
            table.clear(k, RESULT);
            log.clear(k, LOGGED);
            log.mark(k, LOGGED, 'idle');
          }
          entries = rewindTo;
          s = rewindTo;
          continue;
        }
      }
      s += 1;
    }
    if (!crashed) {
      return [runs, undone, results];
    }
    if (log === null) {
      t.note('Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again');
    } else if (entries === 0) {
      t.note('Crash: the process dies and its memory is lost. The log is empty, so the restart begins again');
    } else {
      t.note(
        `Crash: the process dies and its memory is lost. The log survives: the restart replays ${entries} ` +
          `${entries === 1 ? 'step' : 'steps'} from it`,
      );
    }
    for (let k = 0; k < n; k++) {
      // the results held in memory are gone
      if (results[k] !== 0) {
        results[k] = 0;
        table.clear(k, RESULT);
        table.mark(k, RESULT, 'idle');
      }
    }
  }
}

/** The names of the steps whose side effect happened more than once without being undone. */
function repeated(names: string[], runs: number[], undone: number[]): string {
  return names.filter((_, s) => runs[s] - undone[s] > 1).join(', ');
}

interface Input {
  steps: string[];
  crashes: Crash[];
  rewind_after: number;
  rewind_to: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Replayed from the log');
  t.legend('done', 'Logged');
  t.legend('rejected', 'Side effect repeated');
  const names = input.steps;
  const crashes = input.crashes;
  const plain = t.table('without log', names, ['runs', 'result']);
  let [runs, undone] = runWorkflow(t, names, plain, null, crashes, -1, 0);
  let twice = repeated(names, runs, undone);
  if (twice !== '') {
    t.note(`Without a log, the restart repeated the side effects of: ${twice}`);
  }
  const rewindAfter = input.rewind_after;
  const durable = t.table('with log', names, rewindAfter >= 0 ? ['runs', 'result', 'undone'] : ['runs', 'result']);
  const log = t.table('log', [], ['result']);
  [runs, undone] = runWorkflow(t, names, durable, log, crashes, rewindAfter, input.rewind_to);
  twice = repeated(names, runs, undone);
  if (twice !== '') {
    t.note(
      `Even with the log, this ran twice: ${twice}. The crash fell between its side effect and its log ` +
        'record, so the step must be safe to repeat',
    );
  } else if (rewindAfter < 0) {
    t.note('With the log, every side effect happened exactly once');
  }
}
