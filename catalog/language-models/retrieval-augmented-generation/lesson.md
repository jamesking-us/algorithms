## The idea

A language model answers from what it absorbed in training. It knows nothing about your
documents, and nothing newer than its training data. **Retrieval-augmented generation**, RAG,
works around this without changing the model: at question time, find the passages of your
documents that bear on the question and put them in the prompt, so that the model can read
the answer instead of recalling it. An answer tied to text that was actually supplied is
**grounded**. Its opposite is a **hallucination**: a fluent, confident answer that nothing
supports. And because a prompt has limited room, the retrieved text must fit a **token
budget** together with everything else the prompt carries.

The pipeline has four steps, and each can be watched:

1. **Chunk** the documents. Here every sentence is one chunk, C1 to C6.
2. **Retrieve**: score every chunk against the question and keep the best k.
3. **Assemble** the prompt: the instructions, then the retrieved chunks, best first, as long
   as each still fits the budget, then the question. A chunk goes in whole or not at all.
4. **Generate** the reply from the prompt.

The pipeline, the ranking and the token accounting are the real mechanism. Two parts are
stand-ins, and it matters which.

- **Retrieval** here counts the question's words that occur in the chunk, ignoring common
  words such as "the" and "do". Real systems use BM25, embeddings, or both.
- **The model is not a model.** In its place is `scripted_model`, a few lines of code that
  can do exactly one thing: copy out the sentence of the prompt that shares most words with
  the question, or say "I do not know." if no sentence shares any. It knows nothing of its
  own. A real language model writes new sentences, can combine several chunks, and also
  carries whatever it learned in training.

A token is a whitespace-separated word.

The table "chunks" shows for each chunk its word overlap with the question, its rank if it
was retrieved, its size in tokens, and whether it went "in" to the prompt or was left "out".
The chunk that holds the answer is marked from the start; only the checker knows this, not
the retrieval. The table "prompt" lists the pieces of the prompt in order with a running
total of tokens, and Variables shows the room left for chunks. The table "reply" shows the
reply, the chunk it was copied from, and whether it contains the expected fact.

## Why it works

The reply can only be as good as the prompt, and the prompt only as good as the retrieval.
The four inputs use the same six sentences and follow the needed chunk, C1, through the
pipeline.

**The needed chunk is retrieved and the answer is grounded**. The question "How many days do
refunds take?" shares "days" and "refunds" with C1, which ranks first. With a budget of 24
tokens there is room for 13 tokens of chunks after the instructions and the question, so C1
and C2 both go in. The reply is copied from C1 and is correct, and it can be traced to its
source.

**Different words for the same thing: the needed chunk is not retrieved**. "When do I get my
money back?" means the same and shares no counted word with C1, so C1 scores 0. The only
chunk retrieved is about support calling back, because of the word "back". The reply is
copied from it: fluent, on the wrong subject, and wrong.

**A smaller token budget squeezes the needed chunk out**. The first question again, with a
budget of 16. Only 5 tokens are left for chunks; C1 needs 7 and is left out, while the
smaller C2 fits. The reply is about receipts.

**No chunk fits the budget: nothing to answer from**. With a budget of 14 neither retrieved
chunk fits. The prompt holds the instructions and the question only, and the stand-in says
it does not know.

## Cost

| Step | Cost |
|---|---|
| Chunking and indexing | once per document, in advance |
| Retrieval, as implemented here | every chunk is compared with the question: O(n · q) for n chunks and q question words |
| Retrieval with an index | an inverted index or a vector index avoids the scan |
| Prompt | instructions + included chunks + question, in tokens, paid on every question |
| Generation | one model call; in a real system the largest cost by far |

The token budget is where the costs meet. More chunks make it likelier that the needed one
is present, and every one of them is paid for in tokens, in time, and in the model's
attention.

## Pitfalls

- **The stand-in's replies are scripted, not observed.** Nothing here shows how any real
  model behaves. In particular, a real model given a prompt without the answer does not
  reliably say "I do not know". It may answer from its training, correctly or not, and a
  confident wrong answer of that kind is what a hallucination is. Instructions such as
  "Answer using only the context" make this less likely and do not prevent it.
- **Most failures are retrieval failures.** In three of the four inputs the generation step
  never had a chance. When a RAG system answers badly, look first at what was retrieved.
- **Word overlap misses paraphrases.** The second input fails only because "money back" is
  not "refunds". Embedding search exists for this; it has its own failure modes.
- **Greedy filling by rank.** A chunk too large for the room is skipped and a smaller,
  lower-ranked one takes its place, as in the third input. Whether that is better than
  nothing depends on the chunk.
- **Grounded is not the same as true.** A reply copied faithfully from an outdated or wrong
  document is grounded and wrong.
- **Retrieved text is untrusted input.** A document can contain sentences that read like
  instructions. A model may follow them. The stand-in cannot, which is one more way it
  differs from the real thing.
- **The "correct" column needs a known answer.** It exists because each input states the
  expected fact. Evaluating a real system needs a set of questions with known answers.

## In practice

Real pipelines add steps around these four: chunks with overlap, a hybrid of keyword and
embedding retrieval, a reranker, and a prompt that asks the model to cite the chunks it
used, so that a reader can check the grounding. Budgets are counted in the model's own
tokens and leave room for the reply. The alternative to building an index in advance is to
let an agent search at question time with tools, reading and searching again as it learns;
the two approaches are often combined.
