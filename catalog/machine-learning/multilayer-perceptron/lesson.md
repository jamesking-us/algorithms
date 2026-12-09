## The idea

A single neuron draws one straight line: everything on one side is class 1, everything on
the other is class 0. Many problems cannot be split by one line. The classic example is
**XOR**: the corners (0, 1) and (1, 0) are class 1, the corners (0, 0) and (1, 1) are class 0,
and no straight line separates them.

A **multilayer perceptron** puts a layer of neurons in between. Each **hidden** neuron draws
its own line, and the output neuron combines them into a bent boundary.

On screen the network is on the left. A line between two neurons is a **weight**: blue for
positive, orange for negative, thicker for stronger. A neuron shows its output, and its
**bias** underneath. On the right, the square shows what the network would answer for
*every* possible input, with the training examples as dots, and the chart follows the
**loss**: a single number that says how wrong the network currently is.

Training repeats four steps for each example:

1. **Forward pass.** Feed the inputs in. Each hidden neuron adds up its inputs times their
   weights, plus its bias, and squashes the sum with tanh into the range −1 to 1. The output
   neuron does the same with a sigmoid, which gives a number between 0 and 1.
2. **Error.** Compare the output with the target: error = output − target.
3. **Backward pass.** Send the error back along the weights. A hidden neuron's share of the
   blame is the output's error times the weight that connects them, times the slope of its
   own tanh.
4. **Update.** Change every weight a little, in the direction that would have made the
   error smaller.

Watch the pulses: white ones run forward with the signal, pink ones run backward with the
error.

## Why it works

The loss is a function of all the weights, and the four steps are **gradient descent** on
it. For one weight, the slope of the loss is (error at the neuron it feeds) × (output of the
neuron it comes from). That is why each update line in the code multiplies exactly those
two numbers by the learning rate.

The backward pass is the chain rule, applied one layer at a time. The output's error is
computed once and reused by every hidden neuron, so the whole gradient costs about as much
as one forward pass. This reuse is all that **backpropagation** means.

Three details in the code matter:

- **Random starting weights.** If two hidden neurons start equal they receive equal
  updates and stay equal for ever, so they act as one neuron.
- **A squashing function.** Without tanh the hidden layer would only add and scale, and two
  layers of that collapse into one straight line again.
- **Sigmoid output with cross-entropy loss.** Together they make the output's error exactly
  output − target, with no extra slope term.

Only the first pass over the examples, the first **epoch**, is shown step by step. After it
the trace skips ahead and shows the weights, the square and the loss every few epochs. In
**XOR with four hidden neurons** the square starts as a vague gradient and ends with two
light corners and two dark ones.

## Cost

| Measure | Cost |
|---|---|
| One example, forward and backward | O(w), where w is the number of weights |
| Training | O(epochs × examples × w) |
| Memory | O(w) |

Nothing bounds the number of epochs needed, and nothing guarantees the answer. **One hidden
neuron: not enough** can never get more than three of the four XOR corners right, because
one hidden neuron still means one line. **Two hidden neurons, unlucky start** has enough
neurons in principle but settles in a place where every small change makes the loss worse:
a **local minimum**. A different seed for the same network succeeds.

## Pitfalls

- **Learning rate.** Too small and training crawls. Too large and the loss jumps about or
  climbs. **A ring around a cluster** needs a smaller rate than XOR to settle.
- **Saturation.** When a tanh neuron's output is close to ±1 its slope is close to 0, so
  almost no error passes back through it and its weights stop changing.
- **Too few examples to trust.** Four points can be memorised. A real network is judged on
  examples it was not trained on.
- **Forgetting the order of the backward pass.** The hidden errors must be computed with
  the output weights as they were during the forward pass, before they are updated.
- **Reading too much into one run.** Results depend on the random start.

## In practice

Real networks have millions to billions of weights, many layers, and are trained on
batches of examples at a time on GPUs, with the gradients worked out automatically by
libraries such as PyTorch and JAX. Refinements such as momentum and Adam adjust the step
for each weight, and activation functions such as ReLU avoid saturation. The four steps on
screen are still the whole algorithm.
