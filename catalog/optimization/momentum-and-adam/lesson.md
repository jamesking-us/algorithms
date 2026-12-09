## The idea

Plain gradient descent forgets everything at each step: it looks at the slope where it
stands and moves against it, `step = −rate × gradient`. In a long, narrow valley that is a
poor plan. The slope points mostly across the valley, so the walk zig-zags from wall to wall
and creeps along the floor. Both methods here fix that by remembering earlier gradients.

**Momentum** keeps a **velocity**. Each step is a fraction of the previous step plus the
usual gradient step: `velocity = keep × velocity − rate × gradient`, then
`position = position + velocity`. With `keep = 0` it is plain gradient descent.

**Adam** keeps two running means for every coordinate: the mean of the slope, and the mean
of the slope squared. Its step along a coordinate is
`−rate × mean slope / √(mean squared slope)`. The top of that fraction is momentum. The
bottom is new: it divides by the typical size of the slope, so a coordinate with small
slopes moves as far as one with large slopes.

On screen three balls start together: **plain**, **momentum** and **Adam**. They take turns,
one step each, and each leaves a trail in the colour of its line on the chart. The map is
coloured by the value of the function, and **lower is better**. The chart follows the value
under each ball. A method that reaches flat ground (a slope below 0.01) stops, and a
variable records after how many steps.

## Why it works

**Momentum.** Unrolled, the velocity is a sum of all earlier gradient steps, each one
weighted by `keep` to the power of its age. Across the valley the slope changes sign at every
step, so those terms cancel. Along the valley it keeps its sign, so they add up: a steady
slope `g` builds a velocity of `rate × g / (1 − keep)`. With `keep = 0.7` that is 3.3 times
the plain step.

In **A long valley: three ways along it** the valley is 50 times steeper across than along.
Plain descent multiplies its distance from the floor by −0.8 at every step, which is the
zig-zag, and its distance along the valley by 0.964, which is the crawl: its 40 steps end
well short of the lowest point. Momentum still swings from side to side, but it shrinks
both distances by about 0.84 a step. It is the only one of the three to settle, after 31
steps.

**Adam.** Follow its first step in the same input. The slope across the valley is ten times
the slope along it, yet Adam moves 0.2 along x and 0.2 along y: exactly its rate, in both
coordinates. Dividing by the size of the slope leaves only its sign, so Adam sets off
diagonally, and its steps stay close to the rate for as long as the slope keeps its sign. Its
steps shrink only when the slope starts to change sign, because then the mean slope falls
while the mean squared slope does not.

Both running means start at zero, which would make the first steps too small. Adam corrects
for that by dividing each mean by `1 − beta^t` after `t` steps. The code keeps `beta^t` as a
running product, `weight1` and `weight2`.

Three more inputs show what follows from this.

- **The valley, three times steeper: only Adam is unmoved.** Every slope is three times
  larger. Plain descent and momentum now overshoot by more than they started with, and are
  thrown from edge to edge of the map. Adam's trail is the same as before: multiplying the
  function by a constant multiplies the top and the bottom of its fraction alike.
- **A saddle: plain descent stalls on the ridge.** All three start almost exactly on a
  ridge, with a trough on either side. The slope off the ridge is tiny, so plain descent
  rolls to the saddle point and is still within 0.2 of the ridge after 40 steps. Momentum
  builds up speed sideways and settles in a trough after 36. Adam's first step sideways is
  as long as its first step forwards, and it is at the bottom of the trough by step 10.
- **An easy bowl: memory overshoots.** On a nearly round bowl with a good rate there is
  nothing to fix. Plain descent settles in 20 steps. Momentum arrives sooner, cannot stop,
  and spirals. Adam overshoots too, and after 40 steps both are still circling the bottom.

## Cost

| Measure | Plain | Momentum | Adam |
|---|---|---|---|
| Work per step | one gradient | one gradient | one gradient, and a square root per coordinate |
| Memory besides the position | none | one number per coordinate | two numbers per coordinate |
| Settings | rate | rate, keep | rate, beta1, beta2, epsilon |

The gradient dominates, so a step costs the same for all three, O(d) for d coordinates here.
What differs is the number of steps. On a bowl whose steepest direction is κ times steeper
than its shallowest, plain descent needs a number of steps proportional to κ, and momentum
with well-chosen settings needs a number proportional to √κ. Adam has no such guarantee, but
its step length does not depend on the scale of the function.

None of the three is certain to stop. With a rate that is too large the walk diverges, as
the steeper valley shows.

## Pitfalls

- **Momentum raises the speed limit only a little.** On a bowl plain descent diverges once
  `rate × curvature` passes 2, and momentum once it passes `2 × (1 + keep)`. In the valley
  that product is 1.8 across; three times steeper it is 5.4, beyond both limits.
- **Overshoot.** Memory that helps on a slope is a liability at the bottom. The value on the
  chart rises and falls: with momentum or Adam, a rising value is not by itself a sign of a
  bad rate.
- **Adam does not settle at a fixed rate.** Near the bottom the slopes become small, and
  Adam divides by their size, so its steps do not shrink to nothing. In practice the rate is
  lowered over time.
- **Forgetting the correction.** Without the division by `1 − beta^t`, the two means are
  low by different amounts, and with the usual settings Adam's first steps come out about
  three times too long.
- **Epsilon is not only a guard against dividing by zero.** It sets the slope below which
  Adam stops rescaling. With a large epsilon Adam behaves like momentum.
- **Comparing methods at one rate.** The rates here were chosen to show each effect. A fair
  comparison tunes the rate separately for each method.

## In practice

Momentum and Adam train almost every neural network. There the gradient comes from a small
random batch of the data and is noisy, and the running means also smooth that noise.
Typical settings are `keep = 0.9` for momentum and `beta1 = 0.9`, `beta2 = 0.999` for Adam,
the values used here for Adam.

Adam combines momentum with the per-coordinate scaling of **RMSProp** and **AdaGrad**.
**AdamW** changes how weight decay is applied and is the usual choice for large language
models. **Nesterov momentum** measures the gradient at the position the velocity is about to
carry it to, which damps the overshoot. Stochastic gradient descent with momentum takes
more care to tune than Adam and is still common in computer vision.
