## The idea

Gradient descent knows which way is downhill, but not how far to go. Too short a step wastes
time; too long a step overshoots and can end higher than it started. A **line search** picks
the length for each step. **Backtracking** is the simplest good one: try a generous step, and
halve it until it is acceptable.

"Acceptable" is the **Armijo condition**, also called sufficient decrease. With the slope `g`
at the current point `x`, a step `α` along `−g` is accepted if

`f(x − α·g) ≤ f(x) − c·α·|g|²`

The right-hand side is a straight line falling from `f(x)` with a gentler slope than the
tangent, by a factor `c` between 0 and 1. The step must land on or below that line.

On screen the top plane is the landscape, with the walker **x**, its trail, and a **trial**
diamond for the step being tried. The lower plane is a **slice** through the landscape along
the downhill direction, rescaled so that the first trial step is 1 wide and the drop the
tangent predicts for it is 1 deep. In those units the tangent always runs from (0, 0) to
(1, −1), and the yellow Armijo line from (0, 0) to (1, −c), whatever the step. The curve is
the function along the slice. Each trial appears on it as a diamond: grey if it is above the
Armijo line and rejected, green if it is accepted. The variables count the halvings and the
evaluations, and the chart plots the value after each step.

## Why it works

Near `α = 0` the function follows its tangent, which falls faster than the Armijo line, so
small enough steps always pass. Halving therefore always ends, after about
log₂(first step / acceptable step) tries. The condition also rules out steps that achieve
almost nothing compared with what the slope promised, which is what makes the overall descent
converge: every accepted step lowers `f` by an amount proportional to `|g|²`, so the slope must
go to zero.

**A large first step: halve twice, then accept** starts with a step of 1 on a tilted bowl.
That overshoots far up the opposite side: the first trial is off the top of the slice. Half of
it is still above the line, and a quarter is below it and accepted. The same happens at every
step, two halvings each, and the descent reaches the tolerance in 9 steps.

**A small first step: always accepted, slow progress** starts with a step of 0.1 on the same
bowl. Every first trial passes, so there are no halvings and only one evaluation per step,
but each step is short and after 12 steps the value is still 0.047, where the large-step run
had reached 0.0009 after 8.

**A strict condition: more halving, shorter steps** uses `c = 0.9`. The Armijo line is now
nearly as steep as the tangent, and only very short steps get below it: four or five halvings
every step, five or six evaluations each. After 10 steps the value is still 1.11.

**A curved valley: the halvings change from step to step** runs on a banana-shaped valley.
Across the valley the function rises steeply; along it, slowly. The right step length depends
on where the walker is, and backtracking adapts: six halvings on the first two steps, none on
the third, then between two and five. After 12 steps it is creeping along the valley floor.

## Cost

| Measure | Cost |
|---|---|
| Evaluations per step | 1 + the number of halvings |
| Halvings | about log₂(first step / acceptable step) |
| Gradients per step | 1 |
| Memory | O(d) |

The function is evaluated many times but the gradient only once per step, which matters when
the gradient is the expensive part.

## Pitfalls

- **Forgetting the condition.** Accepting any decrease, however small, can make the descent
  stall far from a minimum.
- **`c` too large.** As in the strict-condition input, steps become needlessly short. Typical
  values are 10⁻⁴ to 0.3.
- **A first step that is always too small.** Backtracking only shortens steps; it never
  lengthens one. Starting from a step that is too short gives slow progress with no warning,
  as in the small-first-step input.
- **No limit on halvings.** If the direction is not actually downhill (a bug in the gradient,
  say), halving never succeeds. This version gives up after 30 halvings.
- **Shrinking by too little.** A factor close to 1 wastes evaluations; ½ is the usual choice.

## In practice

Backtracking with the Armijo condition is the standard line search in Newton's method and in
textbook gradient methods, where the first trial step of 1 is natural. Quasi-Newton methods
such as L-BFGS usually use a line search that also enforces a **curvature condition** (the
Wolfe conditions), which rules out steps that are too short as well as too long, and they may
lengthen a step as well as shorten it. Deep-learning optimisers mostly skip line searches,
because evaluating the loss on a whole data set is too expensive.
