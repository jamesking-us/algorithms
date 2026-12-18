## The idea

Training a model means choosing settings first: learning rate, batch size, depth and so on.
One choice of all of them is a **configuration**, and the only way to know how good one is
is to train with it. Trying 16 configurations to the end costs 16 full trainings. **Successive
halving** spends far less by betting that a bad configuration looks bad early.

It works in **rungs**. Give every configuration a small budget, here 1 epoch. Score them.
Keep the best half and drop the rest. Double the budget, train the survivors on, score them
again, and repeat until one is left and has had the full budget, here 16 epochs. Training
resumes where it stopped, so a survivor only costs the epochs it has not had yet.

The bars `score` show each configuration's latest score; a bar turns grey when its
configuration is eliminated and keeps the score it had at that moment. The variables give
the `rung`, the `epochs each` survivor has had, and the `epochs spent` in total. The chart
`budget` sets that total against the flat line of training all 16 fully. At the end a second
row of bars, `score at the full budget`, shows what every configuration would have reached,
which no real search gets to see, with the true best marked.

No model is trained on this page. Each configuration is two numbers from the input, a final
score and a speed, and its score after `e` epochs is `final × (1 − exp(−speed × e))` plus a
little random noise. The allocation of budget is the real algorithm; the learning curves are
a formula chosen to show when it works and when it does not.

## Why it works

Each rung costs about the same. In **early-predicts-final** the first rung trains 16
configurations for 1 epoch, 16 epochs. The second trains 8 for one more epoch, 8 epochs.
The third, fourth and fifth are also 8 each. The total is 48 epochs against 256, and half of
those 48 were spent in the last three rungs, on the four configurations still in.

It finds the best one only if the order at a small budget resembles the order at the end.
In **early-predicts-final** every configuration learns at the same speed, so the curves never
cross: configuration 8 leads after one epoch with 37 and wins with 92.

In **slow-starter** configuration 4 has the highest final score, 95, but a third of the
speed of the others. After one epoch it scores 18, eleventh of sixteen, and is
eliminated at the first rung. Configuration 8 wins with 85. The final bars show that 4 would
have reached 91.

**gentler** keeps three quarters at each rung in place of half: 16, 12, 9, 6, 4, and then
the best of the four that reach the full budget. Configuration 4 scrapes through the first
rung, still with 18, climbs to 31, 52 and 75, and wins with 91. The price is 102 epochs
against 48.

## Cost

With `n` configurations, a keep rate of one half and budgets that double, there are about
log₂ n rungs and each costs at most `n` times the smallest budget. Training everything fully
costs `n` times the largest. Here that is 48 against 256. Keeping a larger share at each
rung costs more and forgives slow starters more, as **gentler** shows; the two knobs trade
directly against each other.

## Pitfalls

- **Slow starters lose.** A configuration with a low learning rate, heavy regularisation or
  a long warm-up often looks worst early and best late. **slow-starter** is that case.
- **Noise near the cut.** In **gentler** configuration 4 survives the first rung with the
  same 18 that eliminated it in **slow-starter**; with scores this close, a different seed
  could cut it. Early scores are measured on little training and are noisy.
- **The smallest budget is a guess.** Too small and the first rung is a lottery; too large
  and little is saved. Hyperband, below, exists because nobody knows the right value.
- **Scores must be comparable.** Every configuration at a rung needs the same budget and the
  same validation data. Comparing a model after 2 epochs with one after 4 says nothing.
- **These curves are a formula.** Real learning curves cross more often and less neatly, and
  the numbers on this page are not measurements of any model.

## In practice

Successive halving is the core of most modern hyperparameter tuners. **Hyperband** runs it
several times with different trade-offs between the number of configurations and the
smallest budget, so that one of the runs suits the problem. **ASHA** is the asynchronous
version for clusters: a configuration is promoted as soon as it is in the top share of those
that have finished its rung, without waiting for the rung to fill. Both are often combined
with a model that proposes the configurations to try, as in
[Bayesian optimization](../../optimization/bayesian-optimization/). The same idea, under
the name of a tournament or a racing algorithm, is used to choose among prompts and among
candidate models on an evaluation suite.
