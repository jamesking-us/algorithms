## The idea

Gradient descent takes steps of size **learning rate** × slope, and no single rate is
right for a whole training run. Early on a large rate can throw the parameters far away;
late on, a large rate keeps them rattling around the minimum instead of settling into it.
A **schedule** changes the rate as training goes:

- **constant**: the same rate at every step;
- **warm-up**: the rate climbs in equal steps from near zero to its **peak**, then stays;
- **warm-up + cosine**: after the warm-up the rate follows half a cosine wave down to
  zero at the last step;
- **step decay**: the peak rate for the first third of the run, 30% of it for the second
  third, 9% for the last.

Here each schedule drives the same optimiser, gradient descent with momentum
(`optimization/momentum-and-adam`), for 80 steps down the same valley from the same
start. The valley is long and shallow along x, and its walls get steeper the further up
them you are. Every slope has random noise added, and every schedule gets the same noise.

On screen the **valley** map is shaded by height, darker being lower, and each schedule
leaves a trail in the colour of its line on the charts. The **rate** chart shows what
each schedule does to the learning rate; it is drawn in full before the walk starts,
because a schedule is fixed in advance and does not react to the walk. The **value**
chart shows the height of each walker. At the end two numbers are reported per schedule, in thousandths: the **highest
value** it reached after the start, and its **mean value at the end**, the average over
the last 16 steps.

**What is real and what is a stand-in.** The optimiser and the schedules are exactly
what is used to train networks. The valley is a stand-in for a network's loss: a function
of two numbers, built to have the two properties that make schedules matter. The noise is
a stand-in for the noise of measuring a slope on a small batch of data
(`optimization/stochastic-gradient-descent`).

## Why it works

**The start.** A step is stable only if the rate is small compared with how sharply the
surface curves. On the walls where the walk begins this valley curves about twenty times
more sharply than at the bottom (12.4 against 0.6). With a momentum of 0.8 the largest
stable rate is about 0.29 up there and 6 at the bottom. A peak rate of 0.6 is fine for
most of the valley and too large for the first few steps. Warm-up spends those steps at a
small rate; by the time the rate is large the walker is off the walls.

**The end.** Near the minimum the true slope is nearly zero and the noise is not. Each
step moves the walker by rate × noise, so it hovers at a height roughly proportional to
the rate. Lowering the rate lowers the hover.

**Constant at the peak rate against warm-up: the first steps.** The constant run
overshoots the wall and is thrown out to the edge of the map. From there every step
carries it to the opposite edge, at a value around 9.2, more than twice the 4.08 it
started at (its highest is 10.2). It is still doing that at the end. The warm-up run
takes ten steps to reach the same rate, never rises above 2.4, and ends hovering at
0.054.

**Warm-up alone against warm-up with cosine decay: the last steps.** The two runs are
identical for the first ten steps. Over the last 16 steps the run
that holds the peak rate averages 0.054 and the run that decays to zero averages 0.009.
On the value chart the first keeps twitching and the second goes flat.

**Step decay against warm-up with cosine decay.** Step decay starts at the peak rate, so
it is thrown exactly as the constant run was and spends its first third going from edge
to edge. The first cut, to 0.18, is enough for it to come down the wall, and it ends at
0.004, lower than the cosine run's 0.009. It gets there because the map has an edge.

**A peak rate thirty times lower: nothing is thrown, and decay only slows the walk.**
With a peak of 0.02 every schedule is stable everywhere. The constant and warm-up runs
end below 0.0005. The two schedules that cut the rate end higher, at 0.022 and 0.036:
they had not arrived when their rate ran out. A schedule is a way to use a large rate
safely; with a small one there is nothing for it to do.

## Cost

| Measure | Cost |
|---|---|
| Computing the rate for one step | O(1) |
| Running k schedules for s steps, as here | O(k · s) gradient evaluations |
| Memory | O(1) per walker, O(s) for the shared noise |

A schedule costs nothing at run time. Its cost is the extra settings to choose: the
peak, the length of the warm-up, and, for cosine decay, the total number of steps, which
must be fixed before training starts.

## Pitfalls

- **The valley is built for the purpose.** On a plain bowl, whose curvature is the same
  everywhere, a rate that is stable at the end is stable at the start and warm-up changes
  nothing. Real networks do tend to be most fragile early, but for reasons this toy does
  not model, among them the running averages of an adaptive optimiser being unreliable
  for the first steps.
- **The edge of the map hides a divergence.** A step that would leave the map stops at
  its edge. Without that, the constant run and the step-decay run would both fly off to
  infinity, and step decay would have nothing to recover from. In real training the
  equivalent is a loss of "not a number".
- **Decaying too early wastes the run.** The last input shows it: a rate that falls to
  zero stops the walk wherever it happens to be.
- **The comparison is one draw of noise.** With seeds 1 to 6 the constant run is thrown
  every time and the cosine run always ends below the warm-up-only run; whether step
  decay or cosine ends lowest varies.
- **The numbers do not transfer.** A warm-up of ten steps and a peak of 0.6 mean nothing
  outside this valley. Warm-ups in practice run from hundreds to tens of thousands of
  steps and are found by trial.

## In practice

Step decay is the classical schedule for image classifiers: train at one rate, divide it
by ten when progress stops, repeat. Linear warm-up became standard with large-batch
training (Goyal and colleagues, 2017) and with the transformer (Vaswani and colleagues,
2017), which is hard to train without it. Cosine decay was proposed by Loshchilov and
Hutter (2016), first with restarts. Warm-up followed by a cosine or linear decay to zero
is now the default for training large models, usually with an adaptive optimiser, and
the peak rate remains the single most important number to tune.
