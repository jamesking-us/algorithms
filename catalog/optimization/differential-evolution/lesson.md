## The idea

**Differential evolution** minimises a function of several real numbers using nothing but
its values: no gradient, and no step size to choose. It keeps a **population** of candidate
positions and gets its steps from the population itself: the difference between two members
is a step of about the right length and direction, because it is as long as the population
is wide.

Every generation, each member in turn is the **target**, and gets one chance to be replaced:

1. **Mutation.** Pick three other members at random: a base and two more. The **mutant** is
   `base + weight × (first − second)`.
2. **Crossover.** The **trial** takes each coordinate from the mutant with probability
   `crossover`, and otherwise from the target. One coordinate, chosen at random, always
   comes from the mutant.
3. **Selection.** If the trial is at least as good as the target, the target moves there.
   Otherwise the trial is thrown away.

This is the variant called **DE/rand/1/bin**: a random base, one difference, and a
coin-toss ("binomial") crossover.

On screen each ball is a member and the map is coloured by the value of the function;
**lower is better**. The target turns orange. A blue line joins the two members whose
difference is used, and an orange line runs from the base to the mutant: it is the blue
line, scaled by the weight and moved to the base. The ball labelled trial appears, is
evaluated and removed, and the target jumps if it won. After the first few generations the
trace skips ahead and shows only the jumps. The chart follows the best and the mean value in
the population.

## Why it works

**The steps scale themselves.** At the start the members are spread across the map, so the
differences are long and the trials land far away: the population explores. As selection
draws the members into one basin the differences shorten, and the same rule now makes fine
adjustments. In **One bowl: six members close in** the first orange lines are long.
Sixteen generations later all six members are within a few hundredths of the lowest point,
and the best value has fallen from 1.33 to below 0.0001. Nobody told the algorithm
when to switch from exploring to refining.

**Selection is one against one.** A member can only be replaced by its own trial, and only
by one that is no worse. So no member ever gets worse: on the chart neither line ever rises.
And a good member does not take over the population by being copied, as it does in a genetic
algorithm; the others have to find their own way to good ground.

**Many dips: eight members find the deepest** adds a grid of dips to a shallow bowl. Now a
long difference can carry a trial from one dip into another. The best line falls in stairs:
it is flat while the best member sits in a dip, and drops when some trial lands in a deeper
one. After 30 generations all eight members are at the bottom of the central, deepest dip.

The other two inputs change one setting of that run, and both fail.

- **Four members: the search stagnates.** With four members a target has only three possible
  donors, so six possible mutants and at most 18 possible trials; the whole population has
  72. One trial is accepted in generation 2. After that only six of the 72 would be an
  improvement, and each needs the unlikely crossover that keeps one coordinate of the
  target. None of them comes up in the remaining 28 generations. The members stay far
  apart and the chart is flat: the population has not converged, it has run out of moves.
- **A small weight: the population collapses early.** With a weight of 0.4 a mutant lands
  close to its base, so the members draw together faster than they travel. By the end all
  four are within a thousandth of each other at a value of 0.531, on the slope of a dip
  whose bottom is at 0.269. Differences that small cannot carry a member to the bottom,
  let alone out of the dip.

## Cost

| Measure | Cost |
|---|---|
| Function evaluations | p for the first population, then p per generation: p · (g + 1) |
| Other work per trial | O(d) for d coordinates |
| Memory | O(p · d) |

As with any heuristic of this kind there is no bound on the quality of the answer, and in
real uses the function evaluation dominates the time. The eight-member run makes 248
evaluations and accepts 94 of its 240 trials. The Evaluations counter on screen counts only
the evaluations that are drawn: once the trace skips ahead, trials are made but not shown.

## Pitfalls

- **Too small a population.** It limits the trials that can ever be made, as the four
  members show. A common rule of thumb is ten members per coordinate, and never fewer than
  four: mutation needs three members besides the target.
- **Too small a weight.** The population contracts before it has found anything. Weights
  between 0.5 and 1 are usual.
- **Too large a weight.** Trials overshoot, few are accepted, and progress is slow.
- **The edge of the map.** Here a trial that leaves the map is held at the edge. On a problem
  whose best answer is near a bound that piles members up on the bound; reflecting the trial
  back, or drawing it again, are common alternatives.
- **Accepting ties matters.** Selection uses "at least as good", not "better". On a flat
  stretch that lets members keep moving instead of freezing.
- **Mistaking a flat chart for success.** A chart that has stopped falling means only that
  no trial is winning. Both failures above end with a flat chart.

## In practice

Differential evolution is a standard tool for fitting the parameters of a model to data
when the error surface has several minima or no usable gradient: chemical kinetics, antenna
and filter design, calibration of simulations. SciPy provides it as
`scipy.optimize.differential_evolution`. Its default takes the best member as the base
instead of a random one and varies the weight at random from generation to generation.
Like the code here it moves a member as soon as its trial wins, so that later trials in the
same generation already use the new position; the original description builds the whole
next generation first.

Later variants such as JADE and SHADE adapt the weight and the crossover rate while they
run. When the function is smooth and has one basin, gradient methods and quasi-Newton
methods need far fewer evaluations. **CMA-ES** is the main alternative for hard problems
without gradients.
