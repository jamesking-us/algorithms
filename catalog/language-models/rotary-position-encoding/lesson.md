## The idea

Attention compares a **query** with a **key** by their dot product, and the dot product
knows nothing about where the two tokens stand in the text. "dog bites man" and "man bites
dog" would look the same. The position has to be put in somehow.

Rotary position encoding puts it in as a rotation. Take two coordinates of the query and
read them as a point in the plane. Before the dot product, turn the query of the token at
position m by the angle m · θ and the key of the token at position n by n · θ, for a fixed
angle θ per position. Nothing else changes.

The dot product of two vectors depends on their lengths and on the angle between them.
Turning one by m · θ and the other by n · θ changes the angle between them by (n − m) · θ.
So the score depends on the positions only through their **distance** n − m. A pair of
tokens three apart scores the same at the start of a text as a thousand tokens in.

What is real and what is a stand-in: the rotation and the dot product are the real
mechanism, computed exactly as a model would. The query and key vectors are given in the
input; no model computes them, and a real model has many coordinate pairs, each with its
own θ, not one or two. The comparison input uses a simplified version of the older
scheme, adding a position vector, on the same two vectors. Positions count tokens.

On screen the plane shows the query (diamond, "q") and the key (dot, "k") where the
encoding puts them, with a line from the origin to each. Every case is one row of the
*scores* table: the two positions, their distance and the resulting score. The chart
*score of each case* plots the scores in order. A score is marked when an earlier case had
the same distance: one mark for "the same score", another for "a different score".

## Why it works

Write the query as length |q| at angle a, and the key as length |k| at angle b. After the
rotations the angles are a + m · θ and b + n · θ, and the dot product is

score = |q| · |k| · cos((b − a) + (n − m) · θ).

Lengths are unchanged by a rotation, and m and n appear only as n − m.

**Both positions move together: the score stays the same** shows this with θ = 0.4. The
query and key are placed at positions (0, 3), (2, 5), (5, 8), (9, 12) and (12, 15). On the
plane both vectors swing round to new places each time, but the angle between them is the
same in every case, and the score is −0.777 five times.

**The distance changes: the score follows a cosine** keeps the query at position 4 and
moves the key from 2 to 10. The scores trace a piece of a cosine: 3.52, 3.54, 3, 1.98,
0.655, −0.777 and on down to −3.56. The peak is where the rotation cancels the angle
between the two vectors, here between distances −2 and −1. What the model learns is the
vectors; they decide which distance a query likes best. The last case, positions (9, 11),
has distance 2 like the fifth, and scores the same 0.655.

**Position vectors added instead: moving both changes the score** uses the older idea on
the same vectors: add the vector (cos(p · θ), sin(p · θ)) of position p to the query and
to the key. The five cases with distance 3 now score 5.59, 4.29, 1.65, 1.75 and 4.42. The
sum (q + p_m) · (k + p_n) contains the terms q · p_n and p_m · k, which depend on where the
tokens are and not only on how far apart. A model using added positions has to learn to
work around that; with rotations there is nothing to work around.

**A fast pair cannot tell distance 4 from 0; a slow pair can** shows why a model uses
many pairs with different angles. Pair 1 turns a quarter circle per position, so after 4
positions it is back where it started: its score is 3 at distances 0, 4 and 8. Pair 2
turns 0.2 radians per position and gives 2.5, 2.82 and 1.43. The total score is their sum,
and it separates all three distances. Fast pairs resolve neighbouring positions sharply
and repeat soon; slow pairs change little between neighbours and stay distinct over long
ranges. Together they work like the hands of a clock.

## Cost

| Measure | Cost |
|---|---|
| Rotating one vector of width d | O(d): d / 2 pairs, one 2 × 2 rotation each |
| Per attention layer | applied to every query and key: O(n · d) for n tokens |
| Sines and cosines | one per position and pair, usually computed once and stored |
| Extra parameters | none: the angles are fixed, not learned |
| Extra memory | none in the vectors; they keep their width |

Next to the n² dot products of attention the rotations are a small cost.

## Pitfalls

- **Two coordinates are not a model.** One or two pairs with hand-picked vectors show the
  arithmetic. Real queries and keys have hundreds of pairs, and the numbers here are
  illustrative.
- **Rotate queries and keys, not values.** The rotation belongs to the comparison. Values
  are mixed unrotated. Rotating the embeddings once at the input is a different scheme and
  loses the property.
- **One angle repeats.** A single pair cannot tell distances that differ by a full turn,
  as the last input shows. The usual choice gives pair i the angle 10000^(−2i/d), from one
  radian per position down to very slow.
- **Relative does not mean unlimited.** The score formula holds at any position, but a
  model trained on texts up to some length has never seen the slow pairs turn further, and
  quality past that length is not guaranteed.
- **The added scheme shown is simplified.** Real additive encodings are added to the
  embeddings before the query and key projections, in many dimensions, and models do learn
  to use them. The input shows why the score is not a function of distance alone, not that
  such models fail.
- **Sign conventions differ.** Whether the distance is n − m or m − n, and which way the
  rotation turns, varies between descriptions. The property is the same.

## In practice

Rotary position encoding is the usual choice in current open language models. It needs no
extra parameters, is applied inside every attention layer, and works with the key-value
cache, because the rotation of a token's key depends only on that token's own position.
Changing the angles at inference time is a common way to stretch a trained model to longer
texts than it was trained on, with mixed results. The topic on causal multi-head attention
shows the attention step the rotated vectors go into; there the position is part of a
hand-made embedding instead.
