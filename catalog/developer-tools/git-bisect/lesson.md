## The idea

A test passed last month and fails today. Somewhere among the commits in between, one change
broke it. Reading every diff is slow, and so is testing every commit in turn. But the history
has an order: if the breaking change is in commit k, the test passes on every commit before k
and fails on k and every commit after it. A row of passes followed by a row of fails is exactly
what binary search needs. Test the commit in the middle of the range still in doubt. If it
passes, the break is later; if it fails, the break is here or earlier. Either way half of the
range is settled by one test.

The `history` table is the commit history, oldest on the left. The first row is the verdict
on each commit, and the second row numbers the tests in the order they were run, so you can
see the search jump about. It starts knowing only the two ends: `c1` passes and the newest
commit fails. Each test colours the commit being tested, writes its verdict, and then colours
every commit that verdict settles: all those up to a pass are good, all those from a fail
onward are bad. `in doubt` counts the commits that could still be the first bad one.

The search is the real algorithm. The test is a stand-in: no code is checked out or run, and
the verdict comes from a rule that fails from the breaking commit onward. The history is also
simpler than a real one. It is a straight line, where a real history has branches and merges.

## Why it works

The search keeps two commits: the newest one known to be good and the oldest one known to be
bad. The first bad commit always lies after the first and at or before the second. Each test
moves one of the two to the middle, so the gap halves, and when the two are neighbours the
bad one is the answer.

- **one-breaking-change**: sixteen commits, with fifteen that could be the first bad one.
  Four tests find `c11`. Walking forward from `c2` one commit at a time would take ten.
- **long-history**: thirty-two commits, and the break is in `c31`, near the end. Five tests
  find it where a walk would take thirty. Doubling the history cost one more test.
- **untestable-commits**: `c9` and `c10` do not build, so the test can say nothing about
  them. The search skips each and tries a neighbour. It ends knowing that `c8` is good and
  `c11` is bad, and reports the range `c9` to `c11`: the two commits in between cannot be
  told apart by any test.
- **flaky-test**: the break is in `c6`, but the first test, on `c8`, wrongly passes. That one
  verdict marks `c2` to `c8` as good, and the search then narrows correctly inside the wrong
  half and reports `c9`. The table shows the true culprit in its own colour, sitting among
  commits the search believes are good.

## Cost

With n commits there are n − 1 candidates, and each test halves them, so the search takes
about log₂ n tests: 4 for 16 commits, 5 for 32, 20 for a million. Each test is a checkout,
a build and a test run, which is what the count is worth saving. Skipped commits cost a test
each and settle nothing, so a history with many untestable commits degrades towards one test
per commit. The search itself stores two positions.

## Pitfalls

- **One wrong verdict is fatal.** Binary search never revisits the half it discarded.
  **flaky-test** ends at a commit that has nothing to do with the bug, with no sign that
  anything went wrong. Run a flaky test several times per commit, and check the answer:
  the commit before it must pass and it must fail.
- **The history must go from good to bad once.** If the bug was introduced, fixed, and
  introduced again, there are several good-to-bad steps and the search finds one of them,
  not necessarily the one you care about.
- **"Fails" must mean the same failure.** An old commit may fail the test for an unrelated
  reason, such as a missing file that was added later. Treat that as "cannot be tested", not
  as "bad".
- **Skips widen the answer.** **untestable-commits** cannot do better than three commits.
  That is still useful, but it is a range to read, not a verdict.
- **Real histories are graphs.** With branches and merges there is no single middle. The
  tool then picks the commit that splits the remaining commits most evenly by ancestry, and
  the count stays near log₂ n.

## In practice

This is `git bisect`. You mark one commit good and one bad, and it checks out the next
commit to test until one is left. `git bisect run` takes a script and does the whole search
unattended: exit status 0 means good, 125 means "skip this commit", and other small non-zero
statuses mean bad. A coding agent given a regression can write that script, start the search,
and come back to a single commit: it then reads one diff, not the whole history, which
saves both time and context. The agent should distrust the result in the same ways a person
should, and confirm that the commit named really flips the test.
