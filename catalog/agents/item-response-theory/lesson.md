## The idea

A benchmark score is a count: this system passed 7 tasks of 8. The count treats every task
alike, and it cannot compare two systems that ran different tasks. **Item response theory**
replaces the count with a small model. Every system gets one number, its **ability**. Every
task gets one number, its **difficulty**. Both are on the same scale, and the chance that a
system passes a task depends only on the difference:

P(pass) = sigmoid(ability − difficulty)

A system meeting a task of its own level passes half the time. Each unit of advantage
multiplies the odds of passing by e. This one-parameter form is the **Rasch model**.

The numbers are found by fitting. Start every ability and difficulty at zero. The **log
likelihood** is the log of the probability the model gives to the whole table of results.
Its slope in a system's ability is simple: the passes the system got minus the passes the
model expected of it. The slope in a task's difficulty is the same thing for the task with
the sign reversed. Each epoch moves every number a short step along its slope, which is
gradient ascent, and the chart `log likelihood` shows the climb over 400 epochs.

The table `results` is the pass/fail matrix as given, one row per system and one column per
task, with the fitted `ability` in the last column and the `difficulty` in the bottom row;
both are filled in as the fit runs. The table `sorted` is the same matrix with the strongest
system at the top and the easiest task on the left. A well-behaved matrix sorts into a
staircase: passes in the upper left, fails in the lower right. A result the model gave less
than a 20% chance is marked as surprising, and the row `misfit` scores each task by how
surprising its column is.

The matrix is invented: the systems are six rows of made-up passes and fails, not real
models, and nothing here measures one. The fit is real. Every ability, difficulty and misfit
on screen is computed from the matrix by the code shown.

## Why it works

The log likelihood of this model is concave: it has a single peak and no false summits, so
climbing the slope with small enough steps reaches it. At the peak every slope is zero,
which says something concrete: for each system the expected number of passes equals the
actual number, and likewise for each task.

Only differences matter, so adding a constant to every ability and every difficulty changes
nothing. The fit starts with every number at zero, and its steps keep the abilities and
difficulties summing to zero together; read the numbers relative to each other.

- **clean-matrix**: six systems on eight tasks. The fitted values sort the matrix into a
  staircase with a few steps out of place, and no task has a misfit above 2. When every
  system runs every task, the abilities come out in the order of the raw scores: the model
  adds a scale, and no new ranking.
- **different-task-subsets**: systems B and D were each given five of the ten tasks, and
  each passed three. On raw score they tie. But D was given the hard half and B the easy
  half, which the four systems that ran everything establish. The fit puts D at 1.74 and B
  at −1.29. This is what the model is for.
- **task-everyone-passes**: every system passes t4. No finite difficulty fits it: the lower
  the estimate, the better the likelihood, without end. The fit clamps every number to
  ±5, and t4 stops at −5.00 and is marked. The same happens to a system that passes or fails
  everything. Such a row or column carries no information about where on the scale it sits.
- **mislabelled-task**: t4 is failed by the two strongest systems and passed by the two
  weakest.
  The model can only place it in the middle and be surprised in both directions: its misfit
  is 2.60 against 1.13 for the next worst. That pattern is what a wrong answer key or a
  broken grader looks like, and it is a reason to read the task, not to trust the number.

## Cost

One epoch visits every result once: O(S × T) for S systems and T tasks, and E epochs cost
O(E × S × T). Memory is the matrix plus S + T numbers. Here that is 400 epochs over at most
60 results. Production fits use Newton steps or alternating one-dimensional solves and
converge in tens of iterations, not hundreds; plain gradient ascent is used because each
step can be read.

## Pitfalls

- **Invented matrix.** The systems and their results are made up to show the method. No
  number on screen describes a real model or benchmark.
- **A fixed step size is safe only up to a point.** Each slope changes by at most a quarter
  per result in its row or column, so a step of 0.2 never overshoots for matrices of this
  size. A much larger matrix would need a smaller step, or a method that picks its own.
- **Six systems are very few.** A difficulty estimated from six results is rough: change one
  cell and it moves by a unit. The staircase is a description of this matrix, with wide
  error bars that the fit does not show.
- **One number per system is an assumption.** If tasks need different skills, a system can
  be strong on one kind and weak on another, and a single ability averages them. High misfit
  spread over many tasks is a sign of this.
- **Runaway estimates.** All-pass and all-fail rows and columns have no finite fit. The
  clamp makes the number finite; it does not make it meaningful. Real tools drop such items
  or add a prior that pulls estimates toward zero.
- **Misfit points, it does not prove.** A task can misfit because its key is wrong, because
  it tests a different skill, or by luck. Check it by hand.
- **A raw-score tie on the same tasks stays a tie.** In this model the number of passes
  determines the ability when everyone ran everything. Richer models add a second number
  per task, how sharply it separates strong from weak, and need far more data.

## In practice

Georg Rasch published the model in 1960 for reading tests, and standardised exams have been
built on it and its successors since: a bank of questions with known difficulties lets two
people who answered different questions be put on one scale, and lets an adaptive test pick
the next question at the test-taker's level. Benchmark builders use the same fit to find
tasks that are too easy to tell systems apart, tasks whose results contradict the rest, and
small subsets that rank systems almost as well as the full set. Two related topics fit other
curves to pass/fail data: **Elo ratings from pairwise comparisons** puts systems on a
scale from head-to-head results, and **Time horizon (50% success length)** uses a logistic
curve against how long a task takes a person.
