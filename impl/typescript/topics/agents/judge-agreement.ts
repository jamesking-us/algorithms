// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these pass
// rates would reach by chance.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const HUMAN = 0; // the rows of the table of labels
const JUDGE = 1;
const PASS = 0; // rows and columns of the confusion matrix
const FAIL = 1;

/** A stand-in for a model judging each item: it gives the human's label, except that it turns a pass
 * into a fail with probability passToFail percent and a fail into a pass with failToPass percent. */
function biasedJudge(human: number[], passToFail: number, failToPass: number, prng: Prng): number[] {
  const judge: number[] = [];
  for (const label of human) {
    const flip = prng.nextInt(100) < (label === 1 ? passToFail : failToPass);
    judge.push(flip ? 1 - label : label);
  }
  return judge;
}

/** Count the items by (human label, judge label). Rows are the human's label, columns the judge's. */
function confusion(labels: TracedGrid, matrix: TracedGrid): number[][] {
  const counts = [
    [0, 0],
    [0, 0],
  ];
  for (let item = 0; item < labels.cols(); item++) {
    const human = labels.get(HUMAN, item) === 1 ? PASS : FAIL;
    const judge = labels.get(JUDGE, item) === 1 ? PASS : FAIL;
    counts[human][judge] += 1;
    matrix.set(human, judge, counts[human][judge]);
  }
  return counts;
}

/** Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
 * always give the same single label, where the formula would divide by zero. */
function agreement(counts: number[][]): [number, number, number] {
  const n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1];
  const agree = counts[0][0] + counts[1][1];
  const humanPass = counts[0][0] + counts[0][1];
  const judgePass = counts[0][0] + counts[1][0];
  // By chance both say pass with probability (humanPass / n) * (judgePass / n), and likewise for fail.
  const chance = humanPass * judgePass + (n - humanPass) * (n - judgePass); // times n * n
  const observed = agree / n;
  const expected = chance / (n * n);
  if (chance === n * n) {
    return [observed, expected, 0.0];
  }
  return [observed, expected, (agree * n - chance) / (n * n - chance)];
}

interface Input {
  human: number[];
  judge?: number[];
  pass_to_fail: number;
  fail_to_pass: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Agree');
  t.legend('rejected', 'Disagree');
  const human = input.human;
  const judge =
    input.judge !== undefined ? input.judge : biasedJudge(human, input.pass_to_fail, input.fail_to_pass, new Prng(input.seed));
  const labels = t.table(
    'labels',
    ['human', 'judge'],
    human.map((_, i) => String(i + 1)),
  );
  for (let item = 0; item < human.length; item++) {
    labels.set(HUMAN, item, human[item]);
    labels.set(JUDGE, item, judge[item]);
    labels.mark(JUDGE, item, judge[item] === human[item] ? 'done' : 'rejected');
  }
  const matrix = t.table('confusion matrix', ['human: pass', 'human: fail'], ['judge: pass', 'judge: fail']);
  for (let row = 0; row < 2; row++) {
    for (let column = 0; column < 2; column++) {
      matrix.set(row, column, 0);
      matrix.mark(row, column, row === column ? 'done' : 'rejected');
    }
  }
  const counts = confusion(labels, matrix);
  const [observed, expected, kappa] = agreement(counts);
  t.set('raw agreement', observed);
  t.set('agreement by chance', expected);
  t.set('kappa', kappa);
  const n = human.length;
  const agree = counts[PASS][PASS] + counts[FAIL][FAIL];
  t.note(
    `The judge agrees with the human on ${agree} of ${n} items. Labellers who pass ` +
      `${counts[PASS][PASS] + counts[PASS][FAIL]} and ${counts[PASS][PASS] + counts[FAIL][PASS]} of ${n} ` +
      `would agree on about ${Math.trunc(expected * n + 0.5)} by chance alone`,
  );
  if (counts[FAIL][PASS] > counts[PASS][FAIL] && counts[FAIL][PASS] * 2 >= counts[FAIL][PASS] + counts[FAIL][FAIL]) {
    t.note(
      `The judge is lenient: it passes ${counts[FAIL][PASS]} of the ` +
        `${counts[FAIL][PASS] + counts[FAIL][FAIL]} items the human failed`,
    );
  }
}
