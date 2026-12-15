## The idea

An **embedding** is a list of numbers, a vector, that stands for a piece of text. The vectors
are produced so that texts with similar meaning get vectors that point in similar directions,
whether or not the texts share any words. **Semantic search** uses this: embed every text once
and store the vectors, embed the query the same way, and return the stored texts whose
vectors are most similar to the query's. A **vector database** is a store built for exactly
that question, "which stored vectors are most similar to this one?".

What runs here is the search itself, and it is the real mechanism:

1. for each stored vector, compute its **cosine similarity** to the query vector: the dot
   product divided by the two lengths, which is the cosine of the angle between them;
2. keep the k vectors with the largest cosine, best first.

What is not real is where the vectors come from. A real system gets them from an **embedding
model**, a neural network that maps text to a vector of hundreds or thousands of numbers.
No model runs here. The vectors are two numbers each, placed by hand so that texts about
related things point roughly the same way, and two dimensions are used only because they can
be drawn.

On screen each text is a lettered point with a line from the origin: its vector. The query
is the diamond q. A line joins q to each text in turn while the table fills in that text's
dot product with the query, its squared length, and the cosine. Points marked "Among the k
best so far" are the current leaders; a better one pushes the worst of them out. At the end
the top k are marked and numbered in the rank column.

No text is split into tokens in this topic: the texts are only labels for their vectors.

## Why it works

The cosine measures direction and ignores length. Two vectors pointing the same way have
cosine 1, at right angles 0, and in opposite directions -1, however long they are. Embedding
models are trained so that direction carries the meaning, so the angle is the thing to compare.

**Six help texts, the top three for a login question** is the normal case. The query "I
forgot my login" shares no word with any stored text, yet "recover a locked account",
"reset your password" and "change your email address" come out on top, because their
vectors point nearly the same way as the query's. A keyword search would have found nothing.

**A long vector with the largest dot product loses to short ones that point the right way**
shows why the dot product alone is the wrong score. "hotels in rome" has the largest dot
product in the table, 13.5, only because its vector is long. Dividing by the lengths gives it
a cosine of 0.95, and the two texts that lie exactly along the query's direction, one short
and one long, both score 1.

**The nearest point is not the most similar** makes the same point about distance. "bread
recipe" is the closest point to q on the plane, but "how to bake sourdough at home", far
out along the query's own line, has cosine 1 and wins.

**Cosine runs from 1 through 0 to -1** shows the whole range: one text nearly aligned with
the query (0.997), one at a moderate angle (0.89), two at right angles (0), and one pointing
exactly the opposite way (-1).

## Cost

| Measure | Cost |
|---|---|
| Embedding the texts | one model call per text, done once, in advance |
| One query, as implemented here | n dot products of d numbers, plus up to k moves to keep the best list in order: O(n·d + n·k) |
| One query with a heap of size k | O(n·d + n log k) |
| Memory | O(n·d): every vector is kept |

Here n is the number of texts and d the number of dimensions (2 on screen). The comparison
"is a more similar than b" needs no square root and no division: the code compares
dot·|dot| / length² for the two vectors by cross-multiplying. The square root is taken only
to show the cosine in the table. Systems that store vectors already scaled to length 1 skip
the division too: for unit vectors the cosine is the dot product.

## Pitfalls

- **Hand-placed vectors are not an embedding model.** The positions here were chosen to make
  the arithmetic visible. They say nothing about how well any real model separates meanings.
- **Top k always returns k.** In **Cosine runs from 1 through 0 to -1** the third result has
  cosine 0: it is unrelated to the query and is returned anyway, because k is 3. Real systems
  add a minimum similarity, or let a later step discard weak results.
- **Similar is not the same as relevant or true.** A text can point the same way as the
  query and still not answer it.
- **One model for everything.** Vectors from two different embedding models cannot be
  compared. Changing the model means embedding every stored text again.
- **Exact strings.** An error code, a function name or a part number may have no meaningful
  direction at all. Keyword search finds those; this is why the two are often combined.
- **Ties and zero vectors.** Of two equally similar texts the earlier is ranked first here.
  A vector of length zero has no direction; it is given cosine 0.
- **Two dimensions mislead.** With hundreds of dimensions almost all pairs of random vectors
  are close to right angles, so cosines that look small on this picture can be significant.

## In practice

Scanning every vector, as here, is fine for thousands of texts. Beyond that a vector database
puts an approximate index in front of the scan, most often a graph of near neighbours such
as HNSW, and accepts that it will occasionally miss the true nearest. The texts are usually
chunks of longer documents, the result is often merged with a keyword ranking and reranked,
and the top few chunks are placed in a model's prompt: that last step is retrieval-augmented
generation. Each of those steps has its own topic in this module.
