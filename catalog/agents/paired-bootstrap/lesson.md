## The idea

Two versions of an agent are run on the same set of eval tasks, and one passes more of them.
Before believing that it is better, ask how much of the gap comes from which tasks happened
to be in the set. A different set of the same size would have given different numbers. The
**bootstrap** estimates how different, using nothing but the results in hand.

Treat the eval set as a stand-in for the endless supply of tasks it was drawn from. Draw a
new set of the same size from it **with replacement**, so that some tasks appear twice and
some not at all, and recompute the difference in passes. Do that many times. The spread of
the differences shows how much the result moves when the task set changes. The range holding
the middle 95% of them is a **confidence interval**, and the share of resamples in which the
first system is ahead says how firmly the ranking holds.

**Paired** means that each resample draws tasks, and both systems are scored on the same
draws. The alternative draws separately for each system, as if they had been tested on
different task sets.

The `outcomes` table sorts the tasks by what the two systems did: both passed, only A, only
B, both failed. The column `tasks` is the real result and `drawn` shows the same counts for
the resample just made; the first four resamples are shown one at a time and the rest in
batches. The bars of `differences` are a histogram of the resampled differences, with the
bar that holds zero marked and the 95% range bracketed. `interval` and `A ahead` give the
result.

The outcomes are illustrative data, not measurements of any system. Each task gets a random
difficulty, and a system passes when its skill, moved up or down by some luck, is above that
difficulty. Both systems meet the same difficulty. The resampling, the histogram and the
interval are the real method, and every random draw comes from the shared generator.

## Why it works

The eval set is a sample, and the bootstrap asks what other samples would have looked like
by resampling the one there is. That is sound when the tasks are independent of each other
and there are enough of them for the sample to resemble its source.

Pairing matters because the two systems' results go together. Easy tasks are passed by both
and hard tasks failed by both, and such tasks add nothing to the difference whichever
resample they land in. Only the tasks the systems disagree on can move it. The table makes
this visible: paired, the difference is just "only A" minus "only B".

- **clear-difference**: 20 tasks, A passes 14 and B 6. There are 8 tasks only A passes and
  none only B passes. A is ahead in all 400 resamples, and the interval runs from 4 to 13.
- **small-difference-few-tasks**: A passes 12 of 20 and B 10. The disagreements are 4
  against 2. A is ahead in 302 resamples of 400 and level in 48, and the interval runs from
  −2 to 7. It includes zero: on this evidence B could as well be the better system.
- **small-difference-many-tasks**: the same two systems on 200 tasks: 106 against 91. The
  disagreements are 22 against 7, the interval runs from 5 to 25, and A is ahead in 399
  resamples. The gap in pass rate is no larger than before. There is ten times the evidence.
- **unpaired-many-tasks**: the same 200 results, resampled separately for each system. Now
  the 171 tasks the systems agree on add noise to both sides, the interval widens to −5 to
  32, and it includes zero again. The data did not change; the analysis threw part of it
  away.

## Cost

Each resample draws n tasks, so B resamples cost O(B × n) time. Memory is O(n) for the
results plus the tally of differences. A few hundred resamples show the shape; a few thousand
are usual when the ends of the interval matter, since the 2.5% tail of 400 resamples is only
ten of them. This is cheap next to running the eval, which is the point: the interval comes
free with results already paid for.

## Pitfalls

- **Illustrative data.** The pass and fail results on screen come from a stated rule and a
  random generator. They say nothing about any real model or benchmark.
- **The bootstrap cannot see what the eval set lacks.** It measures the wobble from drawing
  tasks, on the assumption that the set represents the work that matters. A set made only of
  easy tasks gives a narrow, confident, misleading interval.
- **Tasks must be independent.** Twenty variants of one task are closer to one task than to
  twenty. Resample the groups, not the variants.
- **Agents are not deterministic.** One run per task mixes the luck of the run with the
  luck of the task. Run each task several times and resample both; the **pass@k and
  pass^k** topic shows what repeated runs of a task reveal.
- **Tiny sets.** With 20 tasks the differences can take only a few values and the interval
  is coarse. That is a true picture of how little 20 tasks say.
- **An interval that excludes zero is not a large effect.** With enough tasks any difference
  becomes significant. Report the size of the difference and its interval, not only the
  verdict.
- **Check the grader too.** If a model judged the passes and fails, its mistakes are in the
  data and no resampling removes them. The **Calibrating an LLM judge** topic measures
  that.
- **Compare many variants and one will win by chance.** Ten comparisons at 95% leave a good
  chance that one of them looks significant with no real difference behind it.

## In practice

Paired resampling has long been used to compare machine translation and speech systems on a
shared test set, and it is now ordinary practice for model and agent evals: leaderboards
show intervals, and careful reports say whether a gap between two systems survives one. For
pass and fail results the paired comparison has a closed-form relative, the sign test on the
tasks where the systems disagree (McNemar's test), which asks the same question of the same
two cells of the table. The bootstrap's advantage is that it works unchanged for any score:
partial credit, cost per task, or time to finish.
