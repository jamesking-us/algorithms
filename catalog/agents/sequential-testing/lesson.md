## The idea

Running an eval costs time and money for every task. If version B is clearly better than
version A, that is often obvious long before the last task has run. A **sequential test** is
a way to stop early without cheating: it looks at the results after every task, and it is
built so that looking does no harm.

The test here is Wald's **sequential probability ratio test**. Both versions run the same
task. If both pass or both fail, the task says nothing about which is better. If they
**disagree**, the task is a point for one of them. Two claims are compared: "B is no better",
under which B wins half the disagreements, and "B is better by the margin we care about",
here that B wins 75% of them. After each task the test holds one number, the **log likelihood
ratio**: how much more probable the results so far are under the second claim than under the
first, on a log scale. A disagreement won by B adds log(0.75 / 0.5), about 0.41. One won by
A adds log(0.25 / 0.5), about −0.69. Two boundaries are fixed before the first task from the
error rates chosen: with a 5% chance of a false alarm and a 20% chance of missing a real
margin, the upper line is at log(0.80 / 0.05), about 2.77, and the lower at
log(0.20 / 0.95), about −1.56. The test stops at the first line the ratio reaches.

The `outcomes` table counts the tasks by what the two versions did, with the two rows that
count as evidence marked. The chart `log likelihood ratio` draws the evidence after each
task between the lines `B is better` and `B is no better`. `a fixed-size test needs` is the
smallest number of disagreements at which a test planned in advance would have the same two
error rates: 23.

The pass and fail results are illustrative data, not measurements of any system: each task
gets a random difficulty, and a version passes when its skill, moved up or down by some luck,
is above it. The test, its boundaries and the fixed-size comparison are the real method.

## Why it works

Under either claim, the likelihood ratio of a long run of results is very unlikely to wander
across the line that favours the other claim. Wald showed that boundaries at
log((1 − β) / α) and log(β / (1 − α)) keep the false alarm rate at about α and the miss rate
at about β whenever the test stops, and no test with those error rates needs fewer
observations on average when one of the two claims is true. A fixed-size test must be planned
for the hard case; the sequential test pays only for the evidence it turns out to need.

- **large-difference**: B is much the stronger. Of the first 10 disagreements 9 go to B, the
  evidence crosses the upper line after 36 tasks, and B is called better. A fixed-size test
  would have waited for 23 disagreements, about 80 tasks at this rate.
- **no-difference**: two equal versions. The evidence drifts down, because a loss moves it
  further than a win, and after 65 tasks, with 4 of 9 disagreements going to B, it crosses
  the lower line: B is no better by the margin asked for.
- **small-difference**: B is a little better, between the two claims. Of 22 disagreements 14
  go to B, which is neither a half nor three quarters, and the evidence is still between the
  lines when the limit of 120 tasks is reached. The verdict is "undecided". Here the test
  costs more than a fixed-size one, which is why a limit is set.
- **peeking**: the mistake this method replaces. Two equal versions are compared in 400
  experiments of 200 tasks. The first chart follows the p-value of an ordinary test in
  experiment 1: it dips below 0.05 at task 84 and ends at 0.106. Someone who checks after
  every task and stops at the first "significant" result calls B better in 64 of the 400
  experiments, 16%, when the test promises 5%. One test at the end does so in 12, and the
  sequential test in 16. All of these are false alarms; only the first rate is out of
  control.

## Cost

Each task costs O(1) work and the test keeps O(1) state: one running sum. The number of
tasks is the real cost, and it is random. With p the true share of disagreements that go to
B, the evidence moves by p·log(1.5) + (1 − p)·log(0.5) per disagreement on average, and the
expected number of disagreements is about the distance to the boundary the test usually ends
at, divided by that drift. Wald's approximation gives about 9 when p is a half and about 15
when p is three quarters, against 23 for the fixed-size test every time. Near p = 0.63 the
drift is zero and the test can run long; the task limit bounds it.

## Pitfalls

- **Illustrative data.** The results on screen come from a stated rule and a random
  generator. The counts say nothing about any real system.
- **The margin and the error rates are chosen before the first task.** Moving a line after
  seeing the evidence is peeking by another name.
- **In between the claims the test is slow.** A true difference smaller than the margin
  gives a slow drift. Set a task limit, and report "undecided" honestly when it is hit.
- **"No better" is about the margin.** Crossing the lower line says the data fit "no
  difference" much better than "better by the margin". It does not show the versions are
  equal.
- **The effect measured at the stopping point is too large.** The test stops when the
  evidence happens to be strong, so the share of wins at that moment overstates the true
  one. To report a size, run a fixed set and use an interval, as the **Paired bootstrap: is
  the difference real?** topic does.
- **Task order must not be informative.** If the easy tasks come first, the test may stop
  before it meets the kind of task where the versions differ. Shuffle the tasks.
- **Many sequential tests are still many tests.** Stopping each one correctly does not
  correct for running twenty of them; see the **False discovery control** topic.

## In practice

Abraham Wald developed the test in the 1940s for inspecting production lots, where each item
tested was destroyed. Clinical trials stop early for benefit or harm with group-sequential
versions of the same idea, which look a planned number of times instead of after every
patient. Online experiments use "always-valid" p-values and confidence sequences, descendants
of Wald's ratio, so that a dashboard can be watched while the experiment runs. For model and
agent evals the saving is direct: an expensive task that is not run is money not spent, and
the same rule can stop a regression check as soon as the new version is clearly no worse or
clearly broken.
