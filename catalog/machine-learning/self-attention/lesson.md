## The idea

**Self-attention** lets every token of a sequence gather information from every other token,
in amounts it decides for itself. Each token comes with three vectors of d numbers:

- a **query**: what this token is looking for,
- a **key**: what this token offers to others who are looking,
- a **value**: what this token hands over when it is chosen.

For token i:

1. **Score** every token j by how well i's query matches j's key: the dot product
   q_i·k_j, divided by √d. Here d = 4, so the factor is 1/2.
2. **Softmax** the row of scores into weights: w_ij = exp(s_ij) / Σ_j exp(s_ij). The weights
   are positive and add up to 1.
3. **Mix** the value vectors with those weights: output_i = Σ_j w_ij · v_j.

In a Transformer the queries, keys and values are learnt linear maps of each token's
embedding; here they are given directly, so that the patterns are easy to read.

On screen the **queries**, **keys** and **values** tables hold one row per token. Each query
row lights up in turn. Its row of the **scores** table fills in, `largest score` shows the
row's maximum, and the **weights** row fills first with exp(score − largest) and then, once
`row sum` is known, with each entry divided by the sum. Finally the row of the **output**
table is written as the weighted mix of the value rows.

## Why it works

The dot product is large when two vectors point the same way, so a query picks out the keys
that resemble it. The softmax turns the scores into a probability distribution that
exaggerates the differences: a score 2 higher than another gets e² ≈ 7.4 times the weight.
The output is then an average of values, concentrated on the best matches but differentiable
everywhere, which is what lets a network learn the queries and keys by gradient descent.

In **Large scores: each token looks at one other** the keys and queries are built so that
"the" looks for "cat", "cat" and "on" for "sat", and "sat" and "it" for "cat". The matching
scores are 3 or 4.5 and the others at most 1.5, so each token puts 78% to 92% of its weight on its partner;
the value vectors are one-hot, so each output row is close to its partner's value.
**The same pattern, small scores: attention spreads out** scales the queries by 1/4 and the
keys by 1/2. Every score is 8 times smaller, the same token still wins every row, but now
with only 26% to 29% of the weight: the outputs are blurred averages. The scale of the
scores is the softmax's **temperature**, and it decides whether attention picks or averages.

**Causal mask: no looking ahead** uses the first input's vectors but lets each token look
only at itself and the tokens before it; the later cells are marked as rejected and never
filled. "the" can only attend to itself and gets weight 1. "cat" may look at "the" and
itself, scores 0 for both, so the weight splits 50/50. "it", the last token, sees everything
and gets exactly the row it had without the mask. This is how a language model is trained to
predict each next word without seeing it.

**A repeated word gets the same answer twice** is "the dog saw the cat". The two "the" rows
have the same query, key and value, and their output rows come out identical: attention
compares contents and nothing else, so it cannot tell the first "the" from the second. Their
query matches "dog" and "cat" equally, and the weight splits between them.

## Cost

| Measure | Cost |
|---|---|
| Scores | O(n² · d): one dot product of length d for every pair of tokens |
| Softmax | O(n²) |
| Mixing the values | O(n² · d) |
| Memory | O(n²) for the scores and weights |

n is the number of tokens and d the length of each vector. The quadratic cost in n is the
main limit on how long a Transformer's context can be.

## Pitfalls

- **Subtract the largest score before exp.** exp(s) overflows for s above about 709 in
  double precision. Subtracting the row's largest score changes nothing, since the common
  factor cancels in the division, and keeps every exponent at or below 0.
- **Divide by √d.** Without it, dot products of long random vectors grow like √d, the
  softmax saturates on one token, and its gradients vanish. Here √4 = 2 is exact; in general
  the factor is computed once.
- **No sense of order.** As the repeated word shows, attention is blind to position.
  Transformers add **positional encodings** to the token vectors, or rotate queries and keys
  by position (RoPE).
- **A mask is not a zero weight.** Masked scores must be removed before the softmax (set to
  −∞, or skipped as here); setting the weight to 0 afterwards leaves the row summing to less
  than 1.
- **Ties are fine.** Equal scores get equal weight; nothing needs breaking.

## In practice

Self-attention is the core of the **Transformer** (Vaswani et al., 2017) and of every large
language model built on it. Real models run many **heads** in parallel, each with its own
learnt query, key and value maps of size 64 or 128, and concatenate their outputs. On GPUs the
whole computation is a pair of matrix products, and **FlashAttention** computes it in tiles
with a running maximum and sum, the same subtract-the-largest trick, so that the n × n weights
never have to be stored. Long contexts use sparse, sliding-window or linear approximations of
attention, and inference caches the keys and values of earlier tokens.
