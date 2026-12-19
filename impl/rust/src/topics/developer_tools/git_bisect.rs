//! Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
//! in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
//! and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
//! the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.

use algoviz::prelude::*;

const VERDICT: usize = 0; // the rows of the history: what the test said, and which test it was
const ORDER: usize = 1;

/// Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the commit
/// does not build. On a commit listed as flaky the test gives the wrong verdict.
fn run_test(commit: i64, first_bad: i64, untestable: &[i64], flaky: &[i64]) -> &'static str {
    if untestable.contains(&commit) {
        return "skip";
    }
    let mut broken = commit >= first_bad;
    if flaky.contains(&commit) {
        broken = !broken;
    }
    if broken { "fail" } else { "pass" }
}

/// The commit to test next: the one nearest the middle of the range that has not been skipped, or None
/// if every commit strictly between `good` and `bad` has been.
fn pick(good: i64, bad: i64, skipped: &[bool]) -> Option<i64> {
    let middle = (good + bad) / 2;
    for step in 0..bad - good {
        for commit in [middle - step, middle + step] {
            if good < commit && commit < bad && !skipped[commit as usize] {
                return Some(commit);
            }
        }
    }
    None
}

struct Outcome {
    good: i64, // the first bad commit is one of good + 1 .. bad
    bad: i64,
    tests: i64, // how many tests were run
}

/// Search between commit 0, known to be good, and the last commit, known to be bad.
fn bisect(
    history: &mut TracedGrid,
    commits: i64,
    first_bad: i64,
    untestable: &[i64],
    flaky: &[i64],
    t: &Tracer,
) -> Outcome {
    let mut good = 0;
    let mut bad = commits - 1;
    let mut skipped = vec![false; commits as usize];
    let mut tests = 0;
    history.set_text(VERDICT, good, "pass");
    history.mark(VERDICT, good, "done");
    history.set_text(VERDICT, bad, "fail");
    history.mark(VERDICT, bad, "path");
    t.set("in doubt", bad - good);
    while let Some(commit) = pick(good, bad, &skipped) {
        history.mark(VERDICT, commit, "active");
        let verdict = run_test(commit, first_bad, untestable, flaky);
        tests += 1;
        t.set("tests run", tests);
        history.set(ORDER, commit, tests);
        history.set_text(VERDICT, commit, verdict);
        if verdict == "skip" {
            skipped[commit as usize] = true;
            history.mark(VERDICT, commit, "visited");
        } else if verdict == "pass" {
            // everything up to here is good
            for c in good + 1..=commit {
                history.mark(VERDICT, c, "done");
            }
            good = commit;
        } else {
            // everything from here on is bad
            for c in commit..bad {
                history.mark(VERDICT, c, "path");
            }
            bad = commit;
        }
        t.set("in doubt", bad - good);
    }
    Outcome { good, bad, tests }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Good");
    t.legend("path", "Bad");
    t.legend("active", "Being tested");
    t.legend("visited", "Cannot be tested");
    t.legend("target", "First bad commit");
    t.legend("pivot", "The commit that really broke it");
    let commits = input["commits"].as_i64();
    let first_bad = input["first_bad"].as_i64();
    let labels: Vec<String> = (0..commits).map(|c| format!("c{}", c + 1)).collect();
    let mut history = t.table("history", &["verdict", "test number"], &labels);
    let found =
        bisect(&mut history, commits, first_bad, &input["untestable"].as_i64_vec(), &input["flaky"].as_i64_vec(), t);
    let good = found.good;
    let bad = found.bad;
    for c in good + 1..=bad {
        history.mark(VERDICT, c, "target");
    }
    if bad - good > 1 {
        t.note(format!(
            "The first bad commit is one of c{} to c{}. The others in that range cannot be tested, so {} tests narrow \
             the search to {} commits and no further",
            good + 2,
            bad + 1,
            found.tests,
            bad - good
        ));
    } else if bad == first_bad {
        t.note(format!(
            "c{} is the first bad commit, found with {} tests. Testing the commits one at a time from c2 would have \
             taken {first_bad}",
            bad + 1,
            found.tests
        ));
    } else {
        history.mark(VERDICT, first_bad, "pivot");
        t.note(format!(
            "The search reports c{}, but the change that broke the test is in c{}. One wrong verdict threw away the \
             half that held it, and no later test looks there again",
            bad + 1,
            first_bad + 1
        ));
    }
}
