## The idea

A first search returns many candidates quickly. **Reranking** is a second pass that reorders
those candidates before the best few are placed in a prompt, where every position costs
tokens. Often the second pass is a slower, more careful model that scores how relevant each
candidate is to the query. **Maximal marginal relevance**, MMR, is a different kind of
reranker and needs no model: it reorders for **diversity**, so that the few picks are not
several copies of the same thing.

It picks one candidate at a time. In each round every candidate not yet picked gets the score

    lambda × relevance - (1 - lambda) × (similarity to the most similar pick so far)

and the highest score is picked. **Relevance** is the candidate's similarity to the query.
The second term is the penalty for repeating something already chosen. **lambda**, between 0
and 1, sets the trade: 1 ranks by relevance alone, smaller values pay more for novelty.

The picking loop and the score are the real mechanism. The similarities are a stand-in. In
a real system each candidate and the query has an embedding from an embedding model, and
similarity is usually the cosine between two embeddings. Here every candidate is a point
placed by hand on the plane, and similarity is 1 / (1 + distance²): 1 for two points in the
same place, falling towards 0 as they move apart. Near means similar. Nothing here is split
into tokens.

On screen the query is the diamond q and the candidates are lettered points. First a line
joins q to each candidate while its relevance is written in the table. Then, round by round,
a line joins each remaining candidate to the pick it most resembles, the columns "repeats a
pick" and "score" are rewritten, and the winner is marked "Picked" and numbered in the last
column. All four inputs use the same nine candidates and pick three.

## Why it works

Relevance alone has a blind spot: if the best candidate has near-copies, they are all almost
as relevant, and they fill the top of the list. Three chunks that say the same thing give a
reader one chunk's worth of information for three chunks' worth of prompt.

**lambda = 1: the three most relevant are near-copies**. A, B and C sit together beside the
query. With no penalty the picks are C, A, B: the cluster and nothing else.

**lambda = 0.6: one copy gives way**. C is still first, because nothing has been picked and
the penalty is zero. A is so relevant that it survives its 0.87 similarity to C. But B is
now close to two picks, and D, less relevant but off to one side, takes third place.

**lambda = 0.5: three picks in three directions**. With equal weights A's penalty cancels
its relevance, and the picks are C, D, E: one from the cluster and two from different
sides of it.

**lambda = 0.2: far-off candidates beat relevant ones**. Now novelty dominates. After C the
picks are F and H, in the far corners, with relevance near 0.16, while D and E at 0.44 are
passed over for being too close to C. The result is diverse and mostly useless.

The four runs are one dial turned from one failure to the other. The useful settings lie in
between, and where exactly depends on the data.

## Cost

| Measure | Cost |
|---|---|
| Relevance | n similarities for n candidates |
| Picking k, as implemented here | each round compares every remaining candidate with every pick: about n·k²/2 similarities |
| Picking k, keeping each candidate's largest similarity so far | n·k similarities |
| Memory | O(n) |

Each similarity between embeddings costs d multiplications for d dimensions. Because n is
the handful of candidates a first search returned, not the size of the collection, this is
cheap next to the search itself.

## Pitfalls

- **The geometry here is a stand-in.** Points on a plane and 1 / (1 + distance²) make the
  trade visible. With real embeddings the similarities are cosines, they crowd into a narrow
  range, and a lambda that works here would not transfer.
- **Greedy is not optimal.** Each pick is the best given the earlier ones and is never taken
  back. The first pick is always the most relevant candidate, even when a different first
  pick would allow a better set.
- **lambda = 0 ignores the query entirely.** Every candidate then scores 0 in the first
  round, and the first one in the list is picked whatever it is.
- **Diversity can push out the one chunk you needed.** If the answer needs two passages that
  resemble each other, the penalty works against the second.
- **Similar is not duplicate.** Two chunks can be close in embedding space and still
  contribute different facts.
- **Ties.** Of two candidates with equal scores the earlier is picked here.

## In practice

MMR is a common final step before a prompt is assembled, particularly when chunks overlap or
the collection holds many versions of the same text. It is usually applied to a few dozen
candidates to choose five or ten. It combines well with a relevance reranker: the model
supplies better relevance scores, and MMR then spreads the picks. Its lambda is tuned by
looking at what reaches the prompt for real queries.
