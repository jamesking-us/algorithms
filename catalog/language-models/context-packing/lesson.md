## The idea

A system that answers questions from documents, or an assistant that works in a code base,
first retrieves more material than fits into the model's prompt. Each retrieved **chunk**
has a cost, its length in tokens, and a **relevance score** from the retriever. The prompt
has a **token budget**. Which chunks go in?

Put this way it is the 0/1 knapsack problem: choose a set of items of the highest total
value whose total weight fits. This topic compares three ways to choose, on the same
chunks.

1. **Greedy by score.** Take the chunks from the highest score down; skip any that no
   longer fits.
2. **Greedy by density.** The same, ordered by score per token.
3. **Exact.** The knapsack recurrence, which finds the best set every time.

What is real and what is a stand-in: the chunk names, token counts and scores are made up
in the input. No retriever and no model runs. The three selection rules are the real
mechanism. The score of a set of chunks is taken to be the sum of its chunks' scores,
which is an assumption (see Pitfalls). A token here is a unit of length; a real system
would count them with the model's tokenizer.

On screen the *chunks* table has one row per chunk: its tokens, its score and its score
per 100 tokens, then one column per rule saying *in* or *out*. The *results* table adds up
tokens used and score for each rule and marks which rules reached the best score. The bar
chart *best score by budget* belongs to the exact rule: bar c is the best score reachable
with c units of budget, and it is raised as each chunk is considered.

## Why it works

Both greedy rules make one pass and never take a decision back. That is fast, and it is
enough when the good chunks happen to fit together, as in **All three rules pick the same
chunks**: the three best chunks cost exactly 1000 tokens, and every rule scores 220.

**Greedy by score spends the budget on one large chunk.** The design document has the
highest score, 100, and costs 800 of the 1000 tokens. Greedy by score takes it, has room
for one small chunk, and scores 150. The four chunks it left out cost 1000 tokens together
and score 210. Score alone ignores cost.

**Greedy by density leaves a gap that the best chunk would have filled.** Density prefers
the docstring and the unit tests (700 tokens, score 75) and then cannot fit the module
source, so 300 tokens stay empty. Taking the module source and the docstring fills the
budget exactly and scores 103. Density ignores the space left over.

**Two medium chunks beat everything either greedy rule finds.** Both greedy rules start
with the migration guide, which is first on both lists, and after it neither 500-token
chunk fits. They end at 71. The two 500-token chunks together score 100. No ordering of
single chunks finds this, because the right answer is to pass over the best single chunk.

The exact rule does not order the chunks at all. It keeps, for every budget from 0 up to
the full one, the best score reachable with the chunks seen so far. A new chunk of cost w
and score s can only improve budget c by being added to the best set for budget c − w, so
best[c] becomes the larger of best[c] and best[c − w] + s. The bars are updated from
right to left so that a chunk is not added to a set that already contains it. When every
chunk has been considered the last bar is the answer, and a walk back through the
decisions tells which chunks were used. The topic on the 0/1 knapsack shows this
recurrence being filled in cell by cell as a full table; here it is kept as one row to
leave room for the comparison. Budgets are counted in units of the largest number of
tokens that divides every cost and the budget, 100 in these inputs, which keeps the row
at eleven bars.

## Cost

| Rule | Time | Memory | Result |
|---|---|---|---|
| Greedy by score | O(n log n) to sort | O(n) | can be far from the best |
| Greedy by density | O(n log n) | O(n) | within one chunk of the best *fractional* packing; can still miss |
| Exact knapsack | O(n · B) for n chunks and budget B in units | O(B) for the score, O(n · B) to recover the set | the best |

B is the budget divided by the unit. With real token counts the unit is usually 1, so a
budget of 100 000 tokens and 200 chunks means 20 million bar updates: affordable, but not
free, for every prompt that is built.

## Pitfalls

- **Made-up numbers.** The inputs were built so that each rule fails in a recognisable
  way. How often greedy misses on real retrieval results depends on the data; when chunks
  are small compared with the budget, greedy by density is usually close.
- **Scores do not add.** The model sums chunk scores. Two chunks that say the same thing
  are not worth twice one of them, and a chunk can be useless without another. The topic
  on maximal marginal relevance addresses the first problem.
- **A relevance score is an estimate.** An exact optimum of estimated scores is not an
  exact optimum of usefulness. Spending effort on the exact packing makes sense only when
  the scores deserve it.
- **Order and position matter.** The knapsack chooses a set. Where each chunk is placed in
  the prompt also affects how well the model uses it, and that is outside this model.
- **The budget is not the context window.** The instructions, the conversation and room
  for the answer come out of the same window first.
- **Forgetting the right-to-left order** in the exact rule lets one chunk be counted
  twice, which silently solves a different problem.

## In practice

Most retrieval pipelines pack greedily: sort by score, sometimes after a diversity step,
and add chunks until the budget is reached. That is simple, and good enough when chunks
are of similar size. Exact or near-exact packing appears where the items differ widely in
size and the budget is tight, for example an assistant choosing among whole files,
summaries of files and single functions, or a tool that maps a repository into a fixed
number of tokens. Whatever the rule, the token counts must come from the tokenizer of the
model that will read the prompt.
