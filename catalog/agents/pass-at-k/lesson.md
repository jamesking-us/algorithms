## The idea

An **eval** is a set of tasks, a way to run an agent on each, and a check that says whether
the result is right. The headline number is usually the **resolve rate**: the share of tasks
that passed. That number hides something, because an agent built on a language model shows
**non-determinism**: run it twice on the same task and it may pass once and fail once. So one
run per task is one sample, not the answer.

Running every task several times gives two different numbers. **pass@k** is the share of tasks
where *at least one* of the first k attempts passed. **pass^k** (read "pass to the k") is the
share where *all* of the first k attempts passed. The first answers "can it do this if I let it
retry?", the second "can I rely on it every time?".

The `attempts` table has one row per task and one column per attempt: green cells passed,
grey cells failed. Nothing here calls a real model. The function `noisy_attempts` is a
stand-in: each task has a fixed pass rate, and each attempt passes with that probability,
drawn from a seeded random number generator. The counting below it is the real mechanism.
For each k, the `tasks counted` table reads column k of every row and updates two counts, and
the `share of tasks` chart draws them as two lines.

## Why it works

At k = 1 the two numbers are the same thing, the ordinary resolve rate. Adding an attempt can
only add tasks to "passed at least once" and can only remove tasks from "passed every time",
so pass@k never falls and pass^k never rises. If a task passes each attempt independently
with probability p, it is counted by pass@k with probability 1 − (1 − p)^k and by pass^k with
probability p^k.

All three inputs start at the same place: 5 of 10 tasks pass on the first attempt.

- **consistent**: five tasks always pass and five never do. Both lines stay flat at 5 of 10.
  Repeating the run teaches nothing new, and that is what a deterministic system looks like.
- **flaky**: every task passes half the time. After six attempts all 10 tasks have passed at
  least once and none has passed every time. The same agent scores 100% or 0% depending on
  which question you ask.
- **easy-and-hard**: pass rates from 98% down to 5%, closer to a real suite. pass@6 climbs
  to 8 of 10 and pass^6 falls to 3 of 10. The gap between the lines is the set of tasks
  the agent can do but cannot be trusted to do.

## Cost

The counting is O(n · k) for n tasks and k attempts, and trivial. The cost that matters is
running the agent n · k times: an eval that takes an hour and a known sum of money per run
takes k times as much of both. That is why k is usually small, and why the choice between
spending runs on more tasks or on more attempts per task is a real one.

## Pitfalls

- **The pass rates here are made up.** They are inputs to the stand-in, chosen to show the
  shapes of the two curves. They are not measurements of any system.
- **Report which number you mean.** "Solves 80%" could be pass@1, pass@5 or the best of five
  runs. A pass@k figure with a large k says little about a product where the user gets one
  attempt.
- **pass@k needs something to pick the winner.** At least one attempt passed, but someone has
  to know which. With hidden tests as the check that is fine for scoring; in use, there is
  often no such check, and the user sees a random attempt.
- **Attempts must be independent.** If a retry sees the previous failure, or shares a cache,
  the formulas above do not apply and the runs are not comparable with other people's.
- **Small k is noisy.** With ten tasks and six attempts, one lucky draw moves a line by ten
  points. Real suites use hundreds of tasks and still report confidence intervals.

## In practice

Code-generation research introduced pass@k for sampling several candidate programs and
running unit tests on each. Agent benchmarks for customer-service style tasks later added
pass^k, because there an agent that succeeds four times in five is still not something to
deploy. Teams running their own evals tend to track pass@1 as the headline, pass^k on the
tasks that must never fail, and the flaky tasks (those that both passed and failed) as a
work list of their own.
