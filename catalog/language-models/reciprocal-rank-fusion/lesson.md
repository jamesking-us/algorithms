## The idea

A **hybrid search** asks two different searches the same question and combines the answers:
a keyword search, good at exact words, and a semantic search over embeddings, good at
meaning. The difficulty is the combining. The two report scores on unrelated scales, so
adding them is meaningless.

**Reciprocal rank fusion** throws the scores away and keeps only the positions. Each list
that returned a document gives it

    1 / (k + rank)

where rank is the document's position in that list, starting at 1, and k is a constant. The
contributions are added, and the documents are sorted by the sum.

The fusion is the real mechanism, and it is all this topic runs. The two score columns are
not the output of any search: they are illustrative numbers typed into the input, in the
style of a keyword score and of a cosine similarity. A score of 0 in the input means that
search did not return the document, shown as "-". The topics on BM25 and on embedding search
show where such scores come from. Nothing here is split into tokens.

The table has one row per document. The scores are written first; then each search's ranks
are filled in, best first, and the column "fused x 1000" grows as each contribution is
added. The fused scores are small numbers that differ in the third or fourth decimal place,
so the table shows them multiplied by 1000. The last column is the final rank.

## Why it works

Ranks are comparable where scores are not: "second best" means the same thing in any list.

The shape of 1 / (k + rank) decides how the lists are weighed against each other. It falls
as the rank grows, so high positions count for more, and k sets how steeply. With k = 60,
first place is worth 1/61 and second place 1/62: almost the same. With k = 1 they are worth
1/2 and 1/3.

**k = 60: a document neither search ranks first wins**. The keyword scores run from 1.1 to
41.5 and the semantic scores from 0.55 to 0.88; adding them would let the keyword search
decide alone. By rank, "account recovery steps" is second in both lists and gets
1/62 + 1/62 = 0.03226. "password reset guide" is first by keyword but fourth by meaning:
1/61 + 1/64 = 0.03202. Being good in both lists beats being best in one.

**The same lists with k = 1: one first place is enough**. Now first place is worth much more
than second. "password reset guide" gets 1/2 + 1/5 = 0.70 and overtakes "account recovery
steps" at 1/3 + 1/3 = 0.67. A small k trusts each list's top result; a large k rewards
agreement.

**Documents only one search returns**. A document missing from a list simply gets nothing
from it. "password reset guide", first by keyword and unknown to the semantic search, gets
1/61 and ends third, behind two documents that both searches found. The last document was
returned by neither and gets no fused score and no rank.

## Cost

| Measure | Cost |
|---|---|
| Ranking each list | O(n log n) with a library sort; the insertion sort written out here is O(n²), fine for lists of tens |
| Fusing | one addition for each entry of each list |
| Memory | one sum per document |

The cost of a hybrid search is the two searches. Fusing a hundred results from each takes no
noticeable time.

## Pitfalls

- **The score columns are illustrative.** No search engine or embedding model produced them.
- **Fusion ignores how big a win was.** The keyword search prefers its first document by
  41.5 to 7.8, an enormous margin, and that counts no more than a narrow win would. When one
  search is certain and the other is guessing, ranks hide it.
- **k = 60 is a convention.** It is the value used when the method was first published and
  is rarely tuned, but the two inputs with the same lists show that the winner depends on it.
- **The cut-off matters.** A document at position 11 of a list cut to 10 is treated as not
  found. Lists of different depths are not treated equally.
- **The same document must have the same identity in both lists.** If the keyword index and
  the vector index chunk a document differently, their results cannot be matched up.
- **Ties.** Two documents with ranks 3 and 5, and 5 and 3, have exactly equal sums. They
  keep their original order here; without a rule the order would vary from run to run.

## In practice

The usual arrangement runs a BM25 query and a vector query side by side, takes the top few
dozen results of each, fuses them like this, and passes the best of the fused list on,
often through a reranker, to the prompt. Reciprocal rank fusion is popular because it needs
no training and no knowledge of either search's score scale. It also extends directly to
more than two lists, and a weight per list can make one search count for more.
