## The idea

Unlabelled data is often cheap and labels are expensive: each one needs a person to read a
document, look at a scan or run an experiment. If you can only afford a few labels, which points
should you ask about? **Active learning** lets the model choose. It is trained on the labels it
has, looks at the pool of unlabelled points, and asks for the one whose label it expects to learn
most from. Then it is trained again and asks again.

The simplest rule is **uncertainty sampling**: ask about the point the model is least sure of.
For a logistic regression that is the point closest to its decision boundary, where its
probability is nearest one half. The obvious alternative, and the one to beat, is **random
sampling**: ask about any unlabelled point.

Both start here from the same two labels, the first point of each class. Each round each strategy
fits a logistic regression to its own labels and asks for one more, twelve times.

On screen the **pool** plane shows all the points. A point whose label has been asked for takes
its class colour and is marked by the strategy that asked for it (see the legend; a point both
asked for keeps the uncertainty sampling mark). The two current boundaries are drawn as lines,
one for each strategy. The **accuracy on the pool** chart follows how much of the whole pool
each strategy's model classifies correctly against the number of labels used, with a dashed line
for a model trained on every label.

**What is real and what is a stand-in.** The two strategies and the logistic regressions are
exactly what is described. The person answering is a stand-in: the label is read from the pool's
hidden class, with no cost, delay or mistakes. The pools are clusters of random points in the
plane.

## Why it works

Points far from the boundary are already classified with confidence, and their labels would
barely move it. A point on the boundary could go either way, and its label moves the boundary
the most. So when the model is roughly right, uncertainty sampling spends labels where they
refine the boundary instead of confirming what the model already knows.

**Two clusters: labels near the boundary are worth more.** Two round clusters of 25 points each.
After one question uncertainty sampling is at 94% and after two at 96%, the score of the model
trained on all 50 labels. Random sampling, asking about points deep inside the clusters, wobbles
between 82% and 90% and reaches 96% only after 13 labels.

**A cluster far from the boundary: uncertainty sampling never asks about it.** Class 1 has a
second, small cluster in the lower left, far from the first boundary. Uncertainty sampling asks
only about points near the line between the two upper clusters, which the model already places
correctly, and stays at 80% for all twelve questions: the ten points of the hidden cluster are
never near its boundary, so it never learns they exist. One random question lands in that cluster
and random sampling reaches 98% after three labels. This failure is called **sampling bias**:
the labelled set stops resembling the pool.

**Heavily overlapping classes: the most uncertain points are the noisiest.** The two clusters
overlap so much that even the model given every label scores 82%. The two starting points happen
to mislead the first model, which scores 36%. Uncertainty sampling then asks about points next to
that wrong boundary, where the classes are thoroughly mixed, and stays between 30% and 36% for
its first six questions before recovering to 74%. Random sampling reaches 76% after three
questions and 80% after five. Where the
boundary region is mostly noise, labels there are worth the least.

## Cost

| Measure | Cost |
|---|---|
| One round of uncertainty sampling | one fit on the labels so far, one score for every unlabelled point |
| One round of random sampling | one fit, no scoring |
| Labels | the real cost, and the quantity both strategies are compared on |

Scoring the whole pool each round is cheap next to a label. With large pools and models that are
slow to retrain, labels are asked for in batches, which raises its own problem: the most
uncertain points of a batch tend to sit together and say the same thing.

## Pitfalls

- **The model chooses its own evidence.** If it is wrong in a region it is confident about, it
  will never ask there, as the second input shows. Mixing in some random questions, or asking
  about points that are representative as well as uncertain, guards against it.
- **The labelled set is not a sample of the data.** Points chosen near a boundary are unusual,
  so their labels cannot be used to estimate accuracy, class frequencies or anything else about
  the pool without correction. Evaluate on a separate random sample.
- **Noise attracts uncertainty.** Where classes overlap, the most uncertain points are those
  whose labels say least, as the third input shows.
- **Early models can be badly wrong.** With two labels the boundary is close to arbitrary, and
  uncertainty sampling inherits that. Many systems start with a small random sample.
- **A stand-in oracle.** Real labellers are slow, cost money, disagree and make mistakes, and
  the hardest points to classify are also the hardest to label. Nothing here models that.

## In practice

Uncertainty sampling was proposed by Lewis and Gale (1994) for classifying text; Settles's survey
(2009) collects the main families of query strategies, including asking where an ensemble of
models disagrees most and asking for the label expected to reduce error most. Active learning is
used where labels need experts, such as medical images, legal documents and the choice of the
next experiment in drug and materials discovery. Practical systems combine uncertainty with
diversity and include random questions. The topic on logistic regression shows the model fitted
here; the topics on Thompson sampling and the multi-armed bandit show the same trade-off between
using what is known and exploring what is not, in a different setting.
