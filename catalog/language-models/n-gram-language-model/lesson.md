## The idea

A language model is a table, or a function, that answers one question: given the text so
far, how likely is each token to come next? Text is produced by asking that question again
and again. This lesson builds the smallest model of that kind, a **bigram model**, which
looks only at the last token.

Training is counting. Every sentence of the corpus ends with a special END token, and for
every token a the *counts* table records how often each token b came directly after it.
Dividing each row by its total gives the *probabilities* table: row a is the model's
answer to "what follows a?".

Running the model is called **inference**. Starting from a prompt, the loop looks up the
row of the last token, chooses a token from it, appends it, and repeats. It stops when END
is chosen or when the number of tokens written reaches a fixed limit, the **max output
tokens**. The choice is either *greedy* (the largest probability in the row) or *sampled*
(a random draw in proportion to the probabilities; Variables shows each draw).

Everything on screen is real: this is a complete language model and a complete generation
loop, not an imitation of one. What it is not is a **large language model**. A large model
replaces the table lookup with a neural network that computes the row from everything in
its **context window**, thousands of tokens of prompt and earlier output, where the bigram
model's context is one token (marked on the *output* row at each step). The loop around
it, the end token, the output limit and the choice between greedy and sampled are the
same. Here a token is a word: a stretch of letters between spaces.

## Why it works

The count-and-divide estimate is the one that makes the corpus most probable among all
bigram tables (the maximum-likelihood estimate): if "the" was followed by "cat" in 3 of
its 6 occurrences, the best guess for the chance of "cat" after "the" is 3/6.

The probability of a whole sentence is the product of the entries the loop visits. Sampling
from the rows therefore produces each sentence with exactly the probability the model
assigns to it, including sentences that are not in the corpus. In **Sampled: a new
sentence that ends with the end token** the output is "the dog sat on the mat": every
neighbouring pair of words occurred somewhere in the corpus, the sentence as a whole never
did. **The same prompt, another seed: a different sentence** changes nothing but the
random draws and gets "the dog sat on the cat".

Greedy choice is deterministic, and with a one-token context that has a consequence. In
**Greedy: the likeliest token every time goes round in a circle until the limit** the
model writes the, cat, sat, on, the, cat, sat, on, ... because the same last token always
leads to the same choice. END is never the likeliest continuation on that cycle, so only
the limit of 10 tokens stops the loop, and the text is cut off mid-sentence.

## Cost

| Measure | Cost |
|---|---|
| Counting | O(n) for a corpus of n tokens |
| One generated token | O(V): one row of the table, V = vocabulary size |
| Memory, as a full table | O(V²) |
| Memory, storing only the pairs that occur | O(min(n, V²)) |
| A model that looks at the last k tokens | up to V^k rows |

The last row is why counting does not scale to long contexts: the number of possible
contexts grows exponentially, and almost none of them occur in any corpus.

## Pitfalls

- **Zero counts.** A pair that never occurred gets probability 0 and can never be
  generated, however sensible. Real n-gram models reserve some probability for unseen
  pairs (smoothing).
- **Unknown tokens.** In **A prompt that ends in a word the corpus never used** the last
  token has no row at all, and this model stops. Subword tokenizers exist so that a model
  never meets a token it has no row for.
- **A short context forgets.** After "on" the model does not know whether the sentence
  began with a cat or a dog. Nothing outside the context can influence the next token;
  that holds for a context of one token and for a context of a hundred thousand.
- **The output limit truncates.** Reaching max output tokens is not an ending. Code that
  uses generated text should check why generation stopped before trusting the last
  sentence.
- **Fluent is not true.** The model reproduces which tokens tend to follow which. "the
  dog sat on the mat" is likely under the table, and the table knows nothing else.
- **Do not judge large models by this one.** The loop is the same; the quality of the row
  it reads is not.

## In practice

N-gram models with a few tokens of context and careful smoothing ran speech recognition,
spelling correction and phone keyboards for decades, and they remain a baseline because
they train in one pass. Neural language models replaced the table with a learned function
of the whole context, which solved the sparsity problem. The service around a large model
still exposes this loop's controls: a stop token or stop sequences, a maximum number of
output tokens, and the sampling settings covered in the lesson on temperature, top-k and
top-p sampling.
