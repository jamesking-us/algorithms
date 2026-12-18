## The idea

**Superposition** is a network representing more features than it has dimensions, by
giving the features directions that overlap. It is one explanation of why single neurons
in large networks often respond to several unrelated things. This topic trains the
smallest model that shows it.

The data have five **features**, f1 to f5. In each example a feature is absent (0) with
probability **sparsity**, and otherwise a number between 0 and 1. The model must squeeze
the five numbers through **two** hidden numbers and rebuild all five:

h = W · x, then x′ = ReLU(Wᵀ · h + b)

W has two rows and five columns. Column i is the **direction** on the plane that feature i
is written to, and read back from. The loss is the squared error of the rebuilt features,
each weighted by its **importance**. W and the biases b are trained by gradient descent
with momentum, starting from small random directions.

On screen the **directions** plane draws each column of W as a point with a line from the
origin, redrawn every **every** epochs; the chart shows the loss. At the end the
**overlap** table shows WᵀW: the entry in row i, column j is how strongly feature j shows
up when feature i is read out. A 1 on the diagonal means the feature is rebuilt at full
strength, anything off the diagonal is **interference**, and the last column is the bias.
**features kept** counts the directions at least half a unit long.

Everything here is computed by the code on screen: the examples come from the seeded
generator, and the model really is trained. It is a toy with 15 parameters. What it shows
about large networks is an analogy, argued in the research this follows, not a
measurement.

## Why it works

Two dimensions hold only two directions at right angles. Give five features five
directions and they must overlap, so switching one feature on leaks into the read-out of
the others. Whether that is worth it depends on how often the leak happens.

- If features are **dense**, several are on in every example and the leaks pile up. The
  best the model can do is keep two features cleanly and give up the rest.
- If features are **sparse**, usually one is on at a time. Its leak into the others is
  small or negative, and the ReLU with a slightly negative bias clips it to 0. The model
  can keep all five at a small cost.

**Sparse features, equally important: five directions form a pentagon.** Each feature is
absent 80% of the time. Training reaches a plateau with four long directions and f4 short
(loss 0.068 from epoch 100 to 220), then f4 grows and the five rearrange; by epoch 320 the
loss is 0.051 and the directions are 70° to 75° apart, a pentagon. In the table the
diagonal is 1.07 to 1.15, neighbouring features overlap by about +0.35, features two apart
by about −0.9, and every bias is between −0.15 and −0.21: just enough to cancel a
neighbour's leak when it is alone.

**Dense features: only the two most important keep a direction.** Every feature is always
present, with importances 1, 0.8, 0.6, 0.4 and 0.2. f1 and f2 end with length 1 at right
angles (overlap −0.01). The other three shrink to lengths under 0.1 and get a bias of
about 0.5 instead: the model answers "0.5", the average value, whatever the input. The
loss falls from 0.75 to 0.098.

**Sparse but unequally important: four fit as opposite pairs, the least important is
dropped.** The same importances with 80% sparsity. f1 and f2 end pointing in exactly
opposite directions, as do f3 and f4, the two pairs at right angles. Opposite features
overlap by −1, and a negative read-out is clipped by the ReLU, so a pair interferes only
when both members are on at once, 4% of the time. f5 gets no direction and a bias of 0.1,
its average value. Importance decides who is kept; sparsity decides how many.

## Cost

| Measure | Cost |
|---|---|
| One epoch: n examples, f features, h hidden dimensions | O(n · f · h) |
| Training for e epochs | O(e · n · f · h) |
| Memory | O(n · f) for the examples, O(f · h) for the model |

## Pitfalls

- **The arrangement depends on the start.** With other seeds the sparse model can stay on
  the plateau, four features kept and one dropped, for as long as it is trained. The
  pentagon is a common outcome, not a guaranteed one.
- **Sparsity is the condition.** Superposition pays only when features rarely occur
  together. The dense input uses the same model and gets no superposition at all.
- **The ReLU matters.** Without a nonlinearity to clip negative interference, a linear
  model keeps only as many features as it has dimensions (compare
  `machine-learning/principal-component-analysis`).
- **Interference is not removed.** In the pentagon, two neighbouring features that are on
  together each read about 0.35 of the other. The loss is paid in the rare examples where
  that happens.
- **A direction is not a neuron.** Here the features are known and the directions can be
  read off W. In a real network neither the features nor their number are known; finding
  them is a research problem (dictionary learning with sparse autoencoders is one
  approach).
- **A toy.** Five features, two dimensions, uniform values. The geometry in larger models
  is richer and is not established to the same standard.

## In practice

The idea that networks spread concepts over many units is old (distributed
representations, 1980s). The toy model here follows Elhage and colleagues' "Toy Models of
Superposition" (2022), which mapped how sparsity and importance decide which features are
kept and in what geometry. It matters for interpretability: if a network stores more
features than it has neurons, no single neuron means one thing, and methods that look for
directions rather than neurons are needed. It also connects to compressed sensing, where
sparse signals are recovered from fewer measurements than their dimension.
