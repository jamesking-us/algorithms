## The idea

A score such as "62% on this suite" says little about what a system can be trusted with. The
**time horizon** is a different summary: the length of task, measured by how long it takes a
skilled person, at which the system succeeds half the time. It turns a pile of pass/fail
results into one number with a unit, minutes, that can be compared across suites and tracked
over years. It is a **capability eval** in the plain sense: it is built from tasks hard enough
that the system fails many of them, so it measures how far the system reaches, not whether
something that used to work still does.

The `tasks` plane has task length on the horizontal axis, on a log scale: each unit is a
doubling, so 0 is one minute and 9 is about eight and a half hours. Each task is a dot, along the
top if the system passed and along the bottom if it failed; with two systems, the second
one's dots sit just inside the first's, in its own colour. The algorithm fits a
logistic curve, p(pass) = sigmoid(bias + slope × (x − centre)), by gradient descent on the
log loss. The curve is redrawn as it settles and the `log loss` chart shows the error
falling. Where the curve crosses the 50% line, a diamond marks the horizon.

The fitting and the read-off are the real mechanism. The data are not: every task length and
outcome in the inputs was written by hand to show a shape. No system was run and the minutes
mean nothing outside this page.

## Why it works

Success falls with length, but not as a cliff: a system passes some long tasks and fails some
short ones. A logistic curve in log length is the simplest model with that shape, and it has
two parameters with clear meanings. The slope says how sharp the drop is. The crossing point,
x = centre − bias / slope, is where the odds are even. Converting back, 2^x minutes is the
horizon. Using the logarithm matters: task lengths span from a minute to a day, and a system's
competence tends to change per doubling, not per minute.

- **two-systems**: the same 18 tasks, two sets of outcomes. System A's curve crosses 50% at
  about 11 minutes and system B's at about 108. B also passes a 480-minute task and fails a
  30-minute one; the fit absorbs both as noise.
- **clean-cutoff**: every task up to 15 minutes passes and every task from 30 minutes fails.
  The crossing lands between them, at about 21 minutes. The curve keeps steepening for as
  long as the descent runs, because with no overlap there is no best slope.
- **near-the-ceiling**: the system passes most tasks, including some of the longest, 120
  minutes. The fitted crossing is 256 minutes, beyond anything in the suite. The note says
  so: this is an extrapolation of a curve, not an observation.

## Cost

Each epoch of gradient descent touches every task once: O(e · n) for e epochs and n tasks,
here 300 epochs. Newton's method reaches the same fit in a handful of steps. Both are
negligible next to the cost of the data: people must do each task to time it, and the system
must attempt each one, some of them for hours.

## Pitfalls

- **These numbers are invented.** Nothing here is a measurement of any system.
- **A horizon outside the data is a guess.** **near-the-ceiling** shows the fit will happily
  report one. A suite needs tasks on both sides of the crossing.
- **50% is not reliable.** A system with a two-hour horizon fails half of two-hour tasks. The
  length at which it succeeds 80% or 99% of the time is much shorter, and depends on the
  slope, which the 50% point hides.
- **"How long a person takes" is soft.** It depends on who the person is and what they
  already know. The horizon inherits that uncertainty.
- **Length is not difficulty.** A long, routine task can be easier than a short, subtle one.
  The curve averages over this, and the scatter around it is large.
- **Few tasks, wide error bars.** With 15 to 18 tasks one changed outcome moves the horizon
  noticeably. Real analyses use many more tasks and report intervals by resampling.

## In practice

This way of summarising agent capability comes from research that timed people on software
and research tasks, ran AI systems on the same tasks, and fitted this curve; the headline
finding was that the horizon has been lengthening at a steady exponential rate. The same
method is item response theory from educational testing with task length standing in for
item difficulty. Teams use it internally as a rough guide to which tasks to hand to an agent
unattended and which still need a person checking in along the way.
