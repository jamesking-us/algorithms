// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
import type { TracedGrid, Tracer } from '#algoviz';

const VERDICT = 0; // the rows of the history: what the test said, and which test it was
const ORDER = 1;

/** Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the
 * commit does not build. On a commit listed as flaky the test gives the wrong verdict. */
function runTest(commit: number, firstBad: number, untestable: number[], flaky: number[]): string {
  if (untestable.includes(commit)) {
    return 'skip';
  }
  let broken = commit >= firstBad;
  if (flaky.includes(commit)) {
    broken = !broken;
  }
  return broken ? 'fail' : 'pass';
}

/** The commit to test next: the one nearest the middle of the range that has not been skipped,
 * or -1 if every commit strictly between `good` and `bad` has been. */
function pick(good: number, bad: number, skipped: boolean[]): number {
  const middle = Math.floor((good + bad) / 2);
  for (let step = 0; step < bad - good; step++) {
    for (const commit of [middle - step, middle + step]) {
      if (good < commit && commit < bad && !skipped[commit]) {
        return commit;
      }
    }
  }
  return -1;
}

/** Search between commit 0, known to be good, and the last commit, known to be bad. Return
 * (good, bad, tests run): the first bad commit is one of good + 1 .. bad. */
function bisect(history: TracedGrid, commits: number, firstBad: number, untestable: number[], flaky: number[],
  t: Tracer): [number, number, number] {
  let good = 0;
  let bad = commits - 1;
  const skipped = new Array<boolean>(commits).fill(false);
  let tests = 0;
  history.setText(VERDICT, good, 'pass');
  history.mark(VERDICT, good, 'done');
  history.setText(VERDICT, bad, 'fail');
  history.mark(VERDICT, bad, 'path');
  t.set('in doubt', bad - good);
  while (true) {
    const commit = pick(good, bad, skipped);
    if (commit === -1) {
      break;
    }
    history.mark(VERDICT, commit, 'active');
    const verdict = runTest(commit, firstBad, untestable, flaky);
    tests += 1;
    t.set('tests run', tests);
    history.set(ORDER, commit, tests);
    history.setText(VERDICT, commit, verdict);
    if (verdict === 'skip') {
      skipped[commit] = true;
      history.mark(VERDICT, commit, 'visited');
    } else if (verdict === 'pass') { // everything up to here is good
      for (let c = good + 1; c < commit + 1; c++) {
        history.mark(VERDICT, c, 'done');
      }
      good = commit;
    } else { // everything from here on is bad
      for (let c = commit; c < bad; c++) {
        history.mark(VERDICT, c, 'path');
      }
      bad = commit;
    }
    t.set('in doubt', bad - good);
  }
  return [good, bad, tests];
}

interface Input {
  commits: number;
  first_bad: number;
  untestable: number[];
  flaky: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Good');
  t.legend('path', 'Bad');
  t.legend('active', 'Being tested');
  t.legend('visited', 'Cannot be tested');
  t.legend('target', 'First bad commit');
  t.legend('pivot', 'The commit that really broke it');
  const commits = input.commits;
  const firstBad = input.first_bad;
  const history = t.table('history', ['verdict', 'test number'], [...Array(commits).keys()].map((c) => `c${c + 1}`));
  const [good, bad, tests] = bisect(history, commits, firstBad, input.untestable, input.flaky, t);
  for (let c = good + 1; c < bad + 1; c++) {
    history.mark(VERDICT, c, 'target');
  }
  if (bad - good > 1) {
    t.note(`The first bad commit is one of c${good + 2} to c${bad + 1}. The others in that range cannot be `
      + `tested, so ${tests} tests narrow the search to ${bad - good} commits and no further`);
  } else if (bad === firstBad) {
    t.note(`c${bad + 1} is the first bad commit, found with ${tests} tests. Testing the commits one at a `
      + `time from c2 would have taken ${firstBad}`);
  } else {
    history.mark(VERDICT, firstBad, 'pivot');
    t.note(`The search reports c${bad + 1}, but the change that broke the test is in c${firstBad + 1}. `
      + 'One wrong verdict threw away the half that held it, and no later test looks there again');
  }
}
