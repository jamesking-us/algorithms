## The idea

A trained network usually has many weights it could do without. **Magnitude pruning** is the
simplest way to find them: remove the weights that are smallest in size, on the theory that a
weight near zero contributes little to any output. Removing means fixing the weight at zero for
good. Done in rounds, with some retraining after each, it can take away most of a network's
weights before its accuracy drops.

Pruning raises a question. If a small set of connections can do the job, could that small
network have been trained on its own, from the start? The **lottery ticket** experiment tests
this. Take the connections that survived pruning (the **mask**), set them back to the values
they had before any training (**rewound**), and train only those. Then do the same with the
mask but fresh random starting values (**fresh start**). If the rewound network trains well and
the fresh one does not, the original starting values were part of what made those connections
work: the network was a lucky draw, a ticket.

On screen the **network** shows every weight; a removed weight is drawn as a faint zero. The
**output** plane shows the probability the network gives to class 1 at every point of the square,
with the training points coloured by class. Each round removes enough weights to reach 30%, 60%
and then 90% of all 36, and then shows four networks in turn: pruned and not retrained, pruned
and retrained, the rewound ticket, and the fresh start. The **rounds** table and the
**test accuracy** chart collect their accuracy on 200 test points, against the dashed lines for
the dense network and for always answering the commoner class.

**What is real and what is a stand-in.** Training, pruning, rewinding and every accuracy are
computed as shown. The network is a toy: two inputs, twelve hidden neurons, one output, 30
training points, and tasks that are simple shapes in the square. Biases are never pruned, as is
usual. Whether a ticket appears depends on the random starting values, and the inputs were
chosen to show each outcome (see Pitfalls).

## Why it works

Training spreads the work unevenly. A few weights end up large and carry the decision; many end
up small because they never mattered or because others took over their role. Removing a small
weight changes each neuron's input by little, so the output moves little, and a few epochs of
retraining let the remaining weights absorb the change. Removing in rounds, instead of all at
once, gives the network that chance to adjust between cuts.

**A band: at 90% removed the rewound ticket trains, a fresh start does not.** Class 1 is the band
of points with x between −0.4 and 0.4. At 30% and 60% removed every version scores between 93%
and 99%: there are still plenty of connections. At 90% four weights are left, two hidden neurons
with one input weight and one output weight each, which is exactly what a band needs: one neuron
for each edge. Pruned and not retrained the network scores 76%; retrained, 98%. Trained from the
start with the same four connections, the rewound values reach 98% and fresh ones 43%. With so
few connections the starting values decide whether the two neurons find the two edges, and the
original ones were known to work.

**A corner: fresh starting values do as well, the mask is enough.** Class 1 is the corner where
both x and y exceed −0.2. The rewound and fresh networks score the same at every round, 97%,
95% and 98%. Here the mask alone carries what was learnt: the surviving connections define a
small network that any reasonable starting point can train.

**A circle: the ticket helps at 60%, and at 90% nothing is left to learn with.** At 60% removed
the rewound ticket reaches 92% and the fresh start 67%. At 90% only four weights remain, and
they leave a single hidden neuron connected to the output: one straight edge, where a circle needs
several. Every version, retrained or not, scores 67%, which is
what always answering the commoner class scores. The table marks it. Pruning has a floor set by
the task, not by the method.

## Cost

| Measure | Cost |
|---|---|
| One epoch of full-batch training | O(n · w) for n points and w weights |
| One pruning step | O(w log w), a sort of the surviving weights by size |
| One round here | three trainings of e epochs each: O(e · n · w) |
| Memory | the weights, the mask and one copy of the starting values: O(w) |

Pruning itself is cheap; the retraining dominates. The lottery ticket check is expensive: it
trains the network again from the start for every round, which is why it is an experiment about
networks and not a way to make them smaller.

## Pitfalls

- **The outcome depends on the seed.** Over 15 random starts on the band task, the rewound ticket
  beat the fresh start by five points or more at 90% removed in 7, and never lost by that much;
  on the circle at 60% it won 9 and lost 1. The first input shows one of the wins. A single run
  of this experiment proves little either way.
- **Fewer weights is not a faster network.** Zeros scattered through a weight matrix still take
  their place in a dense multiplication. The saving appears only with sparse storage and kernels
  that skip zeros, or when whole neurons, channels or blocks are removed (structured pruning).
- **Size is a crude measure of importance.** A small weight on an input with large values can
  matter more than a large weight on one that is nearly constant. Methods that use the gradient
  or the curvature of the loss choose better, at more cost.
- **Pruning without retraining overstates the damage.** In the first input the network with four
  weights scores 76% before retraining and 98% after.
- **A stand-in network.** Thirty-six weights and a shape in a square. The original lottery ticket
  result was found on small networks; larger ones needed rewinding to values from early in
  training instead of the very start, and nothing here says how the effect scales.

## In practice

Removing weights from trained networks goes back to LeCun, Denker and Solla's "optimal brain
damage" (1990), which ranked weights by the curvature of the loss. Han and colleagues (2015)
showed that the plain magnitude rule with retraining in rounds removes most of the weights of
large image classifiers without loss of accuracy. Frankle and Carbin (2019) proposed the lottery
ticket hypothesis tested here; follow-up work by Frankle and others found that large networks
need rewinding to an early point in training rather than to initialisation. Today pruning is one
of several ways to make models cheaper, alongside the topics on quantization, knowledge
distillation and low-rank adaptation; hardware support for fixed sparsity patterns, such as two
nonzero weights in every four, is what turns unstructured zeros into real speed. The topic on
the multilayer perceptron shows the network and its training without pruning.
