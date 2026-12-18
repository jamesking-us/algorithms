## The idea

The topic on self-attention shows one attention head: every token asks a question (its
**query**), every token offers a label (its **key**) and some content (its **value**), and
each token's output is a mix of the values, weighted by how well its query matches each
key. This topic adds the two things a text-writing model needs on top of that.

1. **Several heads.** One head gives each token one set of weights, so it can look for one
   kind of thing at a time. A layer therefore runs several heads side by side on the same
   input. Each head has its own query, key and value projections, so each can look for
   something different. Their outputs are put next to each other.
2. **The causal mask.** A model that writes text left to right must not use tokens that
   come later: when it is used, they do not exist yet. So every head is only allowed to
   look at the token itself and the ones before it. The scores of later tokens are removed
   before the softmax.

What is real and what is a stand-in: the arithmetic is the real mechanism (projections,
dot-product scores, mask, softmax, mix of values). The embeddings and the projection
matrices are written by hand in the input so that each head has a pattern with a name. No
model learned them, and the heads of a trained model are rarely this tidy. Two parts of a
real layer are left out: the scores are not divided by the square root of the head width,
and there is no final projection that mixes the heads' outputs together. A token is a
whitespace-separated word.

The sentence is "the dog saw the cat". Each token's embedding (given in the input, not
drawn) holds its position as a point on a circle, a flag for nouns, a constant 1, and two
numbers that identify the word. On screen there is one table per head. Row i shows, in
percent, how much token i takes from each token; a weight of 25% or more is highlighted,
and a masked cell is marked and stays empty. The *output* table has one group of columns
per head: column 2.1 is the first output number of head 2.

## Why it works

In **Three heads, three patterns, no looking ahead** each head finds something else in the
same five tokens.

- *previous token*: the query is the token's own position turned back by one step, so it
  matches the key of the token before it. Every row puts 97 or 98% one cell to the left of
  the diagonal. The value is the word's identity, so the output says "the word before me".
- *nouns so far*: the query is a constant and the key is the noun flag. "saw" puts 100% on
  "dog"; the last token, "cat", splits 50/50 between "dog" and itself.
- *same word*: query and key are both the word's identity. Every token finds itself; the
  second "the" also finds the first and splits 50/50.

The upper right half of every table is marked as masked. The first row of each table is
100% on the token itself: the first token can see nothing else, whatever the head is
looking for.

**Without the mask every head looks at later tokens** runs the same heads with the mask
off. Now "the" in the first row of *nouns so far* takes half its weight from "dog" and
half from "cat", two words that come after it, and the first "the" finds the second.
The marked cells are the ones that use the future. A model trained like this would learn
to copy the answer instead of predicting it, and would have nothing to copy from when it
writes.

**One head with all the weights: one pattern per token, the others are lost** gives a
single head all three patterns at once: its query and key are the three heads' queries and
keys put together, so its score is the sum of the three scores. A softmax over a sum picks
one winner. "saw" puts 98% on "dog" (previous token and noun at the same time) and the
second "the" splits between "dog" and itself. It takes nothing from the first "the",
though they are the same word: that pattern lost. One head produces one mix per token;
three heads produce three, and the next layer can use them separately.

The mask also has a practical consequence: a row never depends on later tokens, so the
rows of a text that grows by one token do not change. That is what the topic on the
key-value cache relies on.

## Cost

| Measure | Cost |
|---|---|
| Scores of one head | O(n² · d_head) for n tokens and head width d_head |
| All h heads | O(h · n² · d_head) |
| Weights held | O(h · n²) |
| Projections | O(n · d · d_head) per head for embedding width d |

Models usually set d_head = d / h, so h heads cost about the same as one head of full
width. More heads is a different way to spend the same budget, not extra work. The n² is
the expensive part: doubling the text length makes attention four times as costly.

## Pitfalls

- **Hand-set weights.** These heads were designed to be readable. In a trained model many
  heads have no pattern a person can name, some are redundant, and a named pattern is a
  description of weights, not an explanation of behaviour.
- **Weights are not importance.** A high attention weight says where a value came from. It
  does not say that the token mattered for the final output.
- **The mask is applied to scores, not to weights.** Later tokens must be removed before
  the softmax so that the remaining weights add up to 100%. Zeroing weights afterwards
  leaves rows that do not add up.
- **An off-by-one in the mask leaks the answer.** If token i may see token i + 1 during
  training, the loss falls quickly and the model is useless for writing. The *no mask*
  input shows what such a leak looks like.
- **Rounding.** The tables show whole percent, so a row can add up to 99 or 101, and a
  weight shown as 0 is small, not absent.
- **Position must be in the input.** Attention by itself does not know the order of the
  tokens. Here the position is part of the hand-made embedding; the topic on rotary
  position encoding shows a common way to supply it.

## In practice

Causal multi-head attention is the central step of the transformer decoders behind
current language models, repeated in every layer with a feed-forward step after it.
Typical models have dozens of layers with a dozen or more heads each. The mask is what
lets such a model be trained on every position of a text at once and still be used to
write one token at a time. Models that only read text, for search or classification, use
the same heads without the mask.
