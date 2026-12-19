// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
import type { TracedGrid, Tracer } from '#algoviz';

const STATE = 0; // the columns of the saga's table
const EFFECT = 1;
const TRIES = 2;
const RESULT = 0; // the column of the log

/** Run the steps in order; step `failAt` fails (-1: none does). On a failure, compensate the steps
 * done so far, last first. undos[s] names the compensation of step s ("" if it has none), and
 * undoFails[s] scripts its first attempts: "error" fails before doing anything, "lost" undoes the
 * step but loses the reply. Return how the saga ended ("completed", "compensated" or "inconsistent")
 * and, for every step, whether its effect is in the world (1) or not (0). */
function runSaga(
  saga: TracedGrid,
  log: TracedGrid,
  t: Tracer,
  names: string[],
  undos: string[],
  undoFails: string[][],
  failAt: number,
  maxTries: number,
): [string, number[]] {
  const n = names.length;
  const effect = new Array<number>(n).fill(0);
  let done = 0;
  for (let s = 0; s < n; s++) {
    const row = log.addRow(names[s]);
    if (s === failAt) {
      log.setText(row, RESULT, 'fail');
      log.mark(row, RESULT, 'rejected');
      saga.setText(s, STATE, 'fail');
      saga.mark(s, STATE, 'rejected');
      break;
    }
    effect[s] = 1;
    done += 1;
    log.setText(row, RESULT, 'ok');
    saga.setText(s, STATE, 'done');
    saga.mark(s, STATE, 'done');
    saga.set(s, EFFECT, 1);
  }
  if (done === n) {
    return ['completed', effect];
  }
  t.note(
    `"${names[failAt]}" failed: there is no transaction to roll back, so the ${done} ` +
      `${done === 1 ? 'step' : 'steps'} already done must be undone one by one, last first`,
  );
  let clean = true;
  for (let s = done - 1; s >= 0; s--) {
    if (undos[s] === '') {
      clean = false;
      saga.setText(s, STATE, 'kept');
      saga.mark(s, STATE, 'target');
      t.note(`"${names[s]}" has no compensation: its effect stays although the saga is being undone`);
      continue;
    }
    let tries = 0;
    let undone = false;
    while (!undone && tries < maxTries) {
      tries += 1;
      saga.set(s, TRIES, tries);
      const row = log.addRow(`undo: ${undos[s]}`);
      const fate = tries <= undoFails[s].length ? undoFails[s][tries - 1] : 'ok';
      if (fate === 'error') {
        // the compensation did nothing
        log.setText(row, RESULT, 'fail');
        log.mark(row, RESULT, 'rejected');
        continue;
      }
      if (effect[s] === 1) {
        effect[s] = 0;
        saga.set(s, EFFECT, 0);
      }
      if (fate === 'lost') {
        // the step is undone, but the saga was not told
        log.setText(row, RESULT, 'lost');
        log.mark(row, RESULT, 'frontier');
        t.note(
          `"${undos[s]}" worked but its reply was lost. The saga cannot tell, so it runs the ` +
            'compensation again: undoing what is already undone must count as success',
        );
        continue;
      }
      undone = true;
      log.setText(row, RESULT, 'ok');
      saga.setText(s, STATE, 'undo');
      saga.mark(s, STATE, 'visited');
    }
    if (!undone) {
      clean = false;
      saga.setText(s, STATE, 'help');
      saga.mark(s, STATE, 'rejected');
      t.note(
        `"${undos[s]}" did not succeed in ${maxTries} tries: the saga stops retrying and a person ` +
          'must finish the clean-up',
      );
    }
  }
  return [clean ? 'compensated' : 'inconsistent', effect];
}

interface Step {
  name: string;
  undo: string;
  undo_fails: string[];
}

interface Input {
  steps: Step[];
  fail_at: number;
  max_tries: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Done');
  t.legend('rejected', 'Failed');
  t.legend('visited', 'Compensated');
  t.legend('frontier', 'Reply lost');
  t.legend('target', 'Cannot be undone');
  const steps = input.steps;
  const names = steps.map((step) => step.name);
  const saga = t.table('saga', names, ['state', 'effect', 'undo tries']);
  const log = t.table('log', [], ['result']);
  const [outcome, effect] = runSaga(
    saga,
    log,
    t,
    names,
    steps.map((step) => step.undo),
    steps.map((step) => step.undo_fails),
    input.fail_at,
    input.max_tries,
  );
  const left = names.filter((_, s) => effect[s] === 1);
  if (outcome === 'completed') {
    t.note(`All ${names.length} steps succeeded: the saga is complete and nothing had to be undone`);
  } else if (outcome === 'compensated') {
    t.note('Every completed step has been compensated: the systems are back where they started');
  } else {
    t.note(
      'The saga failed and its clean-up is not finished. Still in effect: ' +
        `${left.length > 0 ? left.join(', ') : 'nothing, but the saga could not confirm it'}`,
    );
  }
}
