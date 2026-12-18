## The idea

**Contrastive learning** learns embeddings from pairs that belong together, with no
labels. Each item is seen in two **views** (two crops of a photo, a picture and its
caption, a sentence and its translation). Training pulls the two views of an item together
and pushes the views of all other items away, so that afterwards "similar embedding" means
"same item".

Every view has an embedding of length 1, here a point on the **unit circle**, and the
similarity of two views is the dot product of their embeddings, the cosine of the angle
between them. For each view the loss is a softmax question: among all the other views,
which one is my partner?

loss(i) = −log( exp(s(i, partner) / T) / Σ over every other view k of exp(s(i, k) / T) )

This is the **InfoNCE** loss, and T is the **temperature**. Its slope has a simple form:
the similarity to the partner is pulled up at the rate (1 − p) / T, and the similarity to
every other view k is pushed down at the rate p(k) / T, where p is the softmax. Gradient
descent applies those pulls and pushes and each embedding is then scaled back to length 1.

On screen the **embeddings** plane shows the ten views of five items, a1 and a2 to e1 and
e2, one colour per item. They start bunched together, as the outputs of an untrained
network would be. The **similarity** chart tracks two averages: each view's similarity to
its own partner (**own pair**) and to the closest view of a different item (**nearest
other item**). The **loss** chart shows the loss.

**What is real and what is a stand-in.** The loss, its slope and the updates are the real
algorithm, computed in full. But each embedding here is its own free parameter, moved
directly. A real system has one encoder network that maps every input to its embedding,
and trains the network's weights; the views would be produced by augmenting real data.

## Why it works

The pull alone is not enough: "make the two views agree" is satisfied perfectly by giving
everything the same embedding. The denominator of the softmax is what forbids that. It
makes every other view compete with the partner, so the loss falls only if the partner is
*more* similar than the rest. The result is a trade between two aims: partners identical,
and everything else spread as evenly as the space allows.

**Temperature 0.2: five pairs meet and spread around the circle.** At the start the own
pair similarity is 0.979 and the nearest other item is at 0.998: an outsider is closer
than the partner, and the loss is 2.22, about log 9, a blind guess among nine others. By
epoch 10 every pair has met. The items then push each other round the circle; the nearest
other item falls to 0.32 by epoch 50 and settles at 0.309, the cosine of 72°. Five items
end evenly spaced, and the loss stops at 0.119: on a circle five items cannot get further
apart than that.

**Temperature 2: the pairs meet but the items stay crowded.** Dividing by a larger T
flattens the softmax and shrinks every slope by the same factor. The pairs still meet, by
about epoch 60, but after the same 80 epochs the nearest other item is still at 0.63 and
the loss has only fallen from 2.20 to 1.84. There are two reasons. Every step is ten times
smaller than at T = 0.2. And with a flat softmax a view pushes all the others about
equally, however near they are; at a low temperature most of the push goes to the nearest
ones, which is where it is needed.

**No push-apart term: the pairs meet and nothing opens the bunch.** Here the loss is only
−s(i, partner) / T. Every pair meets by epoch 10 and the loss reaches its minimum, −5. But
the nearest other item stays at 0.998, where it started: all ten views sit within 11
degrees of each other, and the embedding cannot tell one item from another.

## Cost

| Measure | Cost |
|---|---|
| One step, n views | O(n²): every view is compared with every other |
| Memory | O(n) embeddings, O(n²) similarities if stored |

In a real system n is the batch size, and the n² similarities are cheap next to running
the encoder on the batch. More views per batch mean more "others" to push away, which is
why contrastive methods like large batches.

## Pitfalls

- **Collapse.** Without the push, or with too weak a one, identical embeddings for
  everything are a perfect solution. In the third input the free points merely stay
  bunched where they began; with a shared encoder the same loss drives all outputs to a
  single point. A falling loss does not show the embedding is useful: the third input
  reaches its minimum.
- **What the temperature does here is partly an artefact.** With free points on a circle,
  T = 2 reaches the same even spacing if trained five to ten times longer. In a real
  model the temperature also changes what is learned: a low one concentrates on the
  hardest negatives, a high one treats all negatives alike. Too low, and a few near
  neighbours dominate and training becomes unstable.
- **False negatives.** Every other item in the batch is pushed away, including ones that
  really are similar (two photos of the same kind of bird).
- **The views define what is learned.** The embedding becomes blind to whatever differs
  between the two views of an item, and only to that.
- **Even spacing is the ideal only for unrelated items.** On a circle five items end 72°
  apart. Real embeddings have hundreds of dimensions, where related items can stay near
  each other while unrelated ones are far apart.

## In practice

The loss was named InfoNCE by van den Oord and colleagues in 2018, building on noise-
contrastive estimation. It became the standard way to pretrain image encoders without
labels around 2020, with large batches or a memory of past embeddings to supply negatives.
Training an image encoder and a text encoder on captioned pictures with the same loss
gives embeddings in which a picture and its description are close, the basis of text-to-
image search. Sentence and code embedding models used for retrieval
(`language-models/retrieval-augmented-generation`) are trained the same way on pairs of
queries and matching passages. Typical temperatures are 0.05 to 0.2, often learned.
