## The idea

A language model writes text one token at a time. To choose the next token, the last
position *attends* to every position before it: each earlier position offers a **key**
(what it can be found by) and a **value** (what it hands over), the last position's query
is scored against all the keys, and the values are mixed by those scores. The topic on
self-attention shows that step by itself.

The key and value of a position depend only on the tokens up to that position. Writing one
more token at the end changes none of them. So there are two ways to generate:

1. **Without a cache.** At every step run the model over the whole text so far and compute
   every key and value again. Step s computes as many rows as the text is long.
2. **With a key-value cache.** Keep the rows. At every step compute the row of the one
   token that is new and reuse the rest.

Both write exactly the same text. Only the amount of work differs.

What is real and what is a stand-in: the "model" here is a single attention head with
small hand-set weights and a vocabulary of eight words. The input vector of a position is
the sum of the word vectors up to it; that sum stands in for the lower layers of a real
model, where every position has already taken in the tokens before it. The text it writes
("the cat sat on the mat .") means nothing. The cache, what it stores, when a row can be
reused and when it must be thrown away are the real mechanism. A token is a
whitespace-separated word.

On screen each table row is one token with its two key numbers (*k1*, *k2*) and two value
numbers (*v1*, *v2*). The colour of the token cell says what happened to the row in the
current step: computed now, reused from the cache, or thrown away. The chart *work per
step* draws the number of rows each way computes at each step, and the two counters add
them up.

## Why it works

In **The same four tokens written without the cache and with it** the table *recomputed*
is filled first. To write "on" it computes the rows of "the cat sat"; to write the next
"the" it computes those three again and the row of "on"; and so on: 3, 4, 5 and 6 rows,
18 in all. Then the table *cache* does the same job. Its first step also computes three
rows, because nothing is stored yet. Every later step computes one: 3, 1, 1, 1, six in
all. The numbers in the two tables are identical, row for row. That is the whole argument:
attention is **causal**, a position never looks at later tokens, so appending a token
cannot change an earlier row, and a stored row is as good as a fresh one.

The last token written, ".", has no key and value at the end. Its row is only needed when
something is written after it.

The cache outlives one request. In **A follow-up request extends the text: every cached
row is reused** the second prompt is the first conversation plus three more words. The six
stored rows are kept, and the request computes 4 rows where a fresh start would compute
19.

A stored row is valid only while every token up to it is unchanged. In **The second word
of the prompt changes: all rows after it are thrown away** the second request says "dog"
where the first said "cat". Row 1 is kept. Rows 2 to 6 are thrown away, even the ones
whose own token is the same as before, because each was computed from a text that
contained "cat". **A late word changes: only the rows from there on are lost** moves the
change to the sixth word: five rows survive and the request computes 2 rows instead of 13.
The topic on prompt caching shows the same rule at the scale of whole prompts: the reusable
part is the longest common prefix, so stable text belongs at the front.

## Cost

| Measure | Without a cache | With a cache |
|---|---|---|
| Rows computed to write n tokens after a prompt of p | p + (p + 1) + … + (p + n − 1), O(n · (p + n)) | p + n − 1, O(p + n) |
| Attention at one step | O(text length) scores | the same: the new token still reads every stored row |
| Memory | nothing kept between steps | one key and one value per token, per layer and per head |

The cache removes the recomputation, not the attention itself: each new token still
compares its query with every stored key, so a long text is still slower per token than a
short one. The memory is the price. In a real model it is the text length times the number
of layers times the width of a layer, for every request being served.

## Pitfalls

- **This is a toy model.** One head, two-number keys and values, eight words, hand-set
  weights. The row counts are exact for this toy and illustrative for a real model, where
  a "row" is a key and a value in every layer.
- **Only a prefix can be reused.** Changing, inserting or removing one early token
  invalidates every row after it. A timestamp or a user name at the top of a prompt
  defeats the cache for the whole prompt.
- **Same token, different row.** In the early-edit input the word "sat" is the same in
  both requests and its row is still thrown away. A row belongs to a position in a
  particular text, not to a word.
- **The cache is specific to the model.** Rows computed by one set of weights mean nothing
  to another. A cache is also tied to settings that change the computation.
- **Memory grows with the text.** A long conversation holds a long cache for as long as it
  is kept. Servers bound how long and how many they keep, and evict the rest.
- **The first step is not free.** The prompt's rows must be computed once. The cache helps
  from the second token on, and on the next request that shares the prefix.

## In practice

Every serious implementation of text generation keeps a key-value cache; generating
without one is quadratic in the length of the text and is only done in teaching code.
Inference servers keep the cache of a conversation between turns when they can, which is
what makes a follow-up question cheaper and faster to start than the first one, and why
services that offer prompt caching bill the reused prefix at a lower rate. Much of the
engineering in such servers is about this memory: how many caches fit on a device, which
to evict, and how to share the rows of a prefix that many requests have in common.
