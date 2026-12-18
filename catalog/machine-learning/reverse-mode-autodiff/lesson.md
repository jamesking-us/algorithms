## The idea

**Reverse-mode automatic differentiation** computes the derivative of one output with
respect to every input of an expression, exactly, in two sweeps. It is the mechanism behind
backpropagation, and it works on any expression, not only on a layered network.

The expression is written as a **graph**. Each node is either an input or one operation
(here a sum, a product, tanh or exp) applied to earlier nodes; an edge runs from each
operand to the node that uses it. The nodes are listed so that operands come first.

1. **Forward pass.** Visit the nodes in order and compute each value from its operands.
   Every value is kept: the backward pass needs them.
2. **Backward pass.** Give the output the gradient 1 (it changes one for one with itself).
   Visit the nodes in reverse. Each node hands its gradient to each operand, multiplied by
   the **local slope**: how fast this one operation's result changes with that operand.
   For a sum the slope is 1, for a product it is the product of the other operands, for
   tanh it is 1 − tanh², for exp it is the result itself. An operand that is used by
   several nodes receives several contributions, and they **add**.

On screen the graph is drawn twice. In **values**, the badge beside a node is its value,
and a note gives the node as a formula. In **gradients**, the badge is the derivative of
the output with respect to that node, and each edge is labelled with its local slope
(rounded to three decimals) as the gradient passes along it. A node shown as "Gradient
still collecting" has received something but may receive more; when it turns "Final", every
node that uses it has been handled. At the end the derivative for each input is listed
under Variables, such as df/dx.

Nothing here is a stand-in: every number on screen is computed by the code beside it.
`machine-learning/multilayer-perceptron` runs backpropagation through one fixed, layered
network; this topic is the general rule that backpropagation is an instance of.

## Why it works

The **chain rule** says that if f depends on u only through v, then df/du = df/dv · dv/du.
When f depends on u through several nodes, the contributions add. Followed through the
whole graph, df/du is the sum, over every path from u to the output, of the product of the
local slopes along the path. The backward pass computes exactly that sum without listing
the paths: a node's gradient is complete once every node that uses it has passed its share
back, and the reverse order guarantees that this has happened before the node is visited.

**A sum, then a product: f = (x + y) * z** with x = −2, y = 5, z = −4. Forward: q = 3,
f = −12. Backward: the product hands q the slope z = −4 and z the slope q = 3; the sum
passes q's −4 on unchanged to x and y. So df/dx = df/dy = −4 and df/dz = 3.

**x and y each feed two paths: the gradients add** has p = x + y, q = x · y and
f = p · q at x = 2, y = 3, so f = 30. Going back, p receives 6 and q receives 5. Then q
gives x the amount 5 · 3 = 15, and x waits, marked as still collecting. Then p gives x a
further 6 · 1, and the badge changes from 15 to 21. By hand, f = x²y + xy², so
df/dx = 2xy + y² = 21 and df/dy = x² + 2xy = 16: the same numbers.

**One neuron: h = tanh(w1 * x1 + w2 * x2 + b)** is the unit that
`machine-learning/multilayer-perceptron` is built from. The sum is 1.2 and h = 0.8337. The
tanh edge has slope 1 − h² = 0.305, and that one number reaches every input, multiplied by
what it was multiplied by on the way forward: dh/dw1 = 0.305 · x1 = 0.305,
dh/dw2 = 0.305 · x2 = −0.61, dh/db = 0.305. The gradient of a weight is the gradient of
the neuron's sum times the input on that weight.

**exp on one of two paths: f = exp(x * y) + x** with x = 0.5, y = 2. x reaches f directly
(slope 1) and through the exponential (slope e · y = 5.437), so df/dx = 6.437, while y
has one path and df/dy = e · x = 1.359. The slope of exp is its own value, which is why
the forward values must be kept.

## Cost

| Measure | Cost |
|---|---|
| Forward pass | O(n + e) for n nodes and e edges |
| Backward pass | O(n + e): each edge is used once |
| Memory | O(n): every forward value is kept for the backward pass |

The backward pass costs a small constant times the forward pass, whatever the number of
inputs. The alternatives cost more when there are many inputs and one output: nudging each
input in turn (finite differences) takes one forward pass per input and is only
approximate, and forward-mode differentiation, which carries derivatives along with the
values, also takes one pass per input. Forward mode wins in the opposite case, few inputs
and many outputs.

## Pitfalls

- **Add, do not overwrite.** A node used twice must accumulate. Writing `=` where `+=`
  belongs gives the right answer on every expression without sharing, and the wrong one
  as soon as a value is reused.
- **Order matters.** A node may pass its gradient back only when it is complete. Reverse
  topological order guarantees it; visiting nodes in the wrong order silently loses
  contributions.
- **Memory.** Every intermediate value is kept until the backward pass has used it. For a
  long computation this, not time, is the limit.
- **The gradient is local.** It is the slope at this one point. In the second input,
  df/dx = 21 at x = 2 says nothing about x = 10.
- **Kinks.** An operation such as max or ReLU has no slope at its corner; implementations
  choose a value there by convention. The four operations here are smooth.
- **A zero gradient can mean "not used".** A node that the output does not depend on keeps
  the gradient 0.
- **Checking.** The standard test compares against finite differences, as the tests of
  this topic do. The step must be small enough for the curve to look straight and large
  enough not to drown in rounding.

## In practice

Seppo Linnainmaa described the reverse mode in 1970; Rumelhart, Hinton and Williams made
it the standard way to train neural networks in 1986 under the name backpropagation. Every
deep learning framework is built around it. Some record the operations on a "tape" as the
program runs and replay the tape backwards; others compile the whole graph ahead of time.
Operations work on arrays rather than single numbers, each with a hand-written rule for
its local slope, but the two sweeps are the ones shown here. The same method computes
sensitivities in weather models, optimal control, finance and physical simulation.
