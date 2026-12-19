## The idea

Many questions put to a model are questions it has already answered, in other words. "How
do I reset my password" and "how can I reset my password" deserve the same answer, and a
model call costs money and seconds. An ordinary cache cannot help, because the two strings
differ. A **semantic cache** matches on meaning: it stores each answer under the
**embedding** of its question, and serves a new question from the cache when its embedding
is close enough to a stored one.

Close enough means that the **cosine similarity** of the two vectors reaches a
**threshold**. On a hit the stored answer is returned and the model is not called. On a
miss the model is called and the new question and answer are stored. An entry can also be
given a **time to live**, after which it is ignored.

The table `similarity` has a row for each request in order. Column j holds the row's
similarity, in percent, to the question stored by request j, and is empty if request j was
itself served from the cache and stored nothing. The last column says where the answer
came from: `call` for the model, or `#j` for the entry of request j. A hit is coloured by
whether the served answer is the one a fresh call would have given. `model calls`,
`calls saved` and `wrong answers served` keep count.

The cache logic is the real mechanism: the comparison with every live entry, the choice of
the most similar, the threshold and the expiry. Two things are stand-ins. The embedding is
a count of the question's words, one dimension per word, so two questions are similar
exactly when they share words. And there is no model: each request in the input carries
the answer a call would return at that moment, which is how the trace knows when a served
answer is wrong.

## Why it works

An embedding turns "means nearly the same" into "points nearly the same way", and the
cosine measures the angle. Reworded questions keep most of their words here, and most of
their meaning with a real embedding, so they land at a small angle from the original.

What the cache cannot know is whether the part that changed is the part that matters. To
the cosine, swapping one word of seven is a small change whichever word it is.

- **paraphrase-hit**: threshold 75%. Three of six requests are rewordings of earlier ones,
  at 83%, 91% and 92%, and are served from the cache. "How do I change my email address"
  is 61% similar to the password question and correctly goes to the model. Three calls
  saved, none wrong.
- **threshold-too-low**: threshold 70%. "Delete the files in the reports folder" is 88%
  similar to "list the files in the reports folder" and is served its answer. "Revenue in
  2024" gets the figure for 2023 at 83%. Two of four hits are wrong. Raising the threshold
  to 85% would not fix it: the wrong "delete" hit at 88% scores higher than the correct
  password paraphrase at 83%. No threshold separates them.
- **threshold-too-high**: the same requests at 95%. Nothing is served wrongly, because
  nothing is served: seven requests, seven calls.
- **stale-answers**: the price of a plan changes at minute 30. The questions asked at
  minutes 40 and 45 match entries stored before the change, and the old price is served
  twice. Similarity is perfect; the answer is out of date.
- **expiry-time**: the same requests with a 30-minute time to live. At minute 40 the old
  entries show as `old` and are skipped, the model is called, and the new price is stored.
  No wrong answers, and two more calls, one of them for an answer that had not changed.

## Cost

A lookup here compares the question with every stored entry: O(n × d) for n entries of d
dimensions, and the store takes the same space. That is fine for hundreds of entries. Real
caches keep the vectors in an approximate nearest-neighbour index, so a lookup costs far
less than a scan. The embedding itself is a model call, small and fast next to the one it
may save. The saving is the hit rate times the cost of a call, less the cost of the wrong
answers.

## Pitfalls

- **The embedding here only counts words.** It gives synonyms no credit and treats every
  word as equally important. A real embedding model is much better at paraphrase. It still
  puts "list the files" close to "delete the files" and 2023 close to 2024, because those
  sentences are nearly the same in every respect but the one that matters.
- **Wrong hits are silent.** A miss costs a call. A wrong hit returns a fluent, confident,
  wrong answer with no error anywhere. Measure the wrong-hit rate on labelled pairs before
  choosing a threshold, and prefer the miss.
- **Do not cache actions.** A request that does something, like the "delete" above, must
  run. Cache answers to questions only.
- **Context is part of the question.** The same words from a different user, in a different
  conversation or with different permissions may need a different answer. An entry must be
  keyed by everything the answer depends on, or one user is shown another's answer.
- **Answers go stale.** A time to live bounds how wrong an entry can get and costs calls
  for answers that had not changed. Where the source of truth can signal a change,
  invalidate on the change instead.
- **A cached answer is one sample.** A model asked twice may answer differently; the cache
  freezes the first answer, good or bad, for everyone who asks something similar.

## In practice

Semantic caches sit in gateways in front of model APIs and in support and search
assistants, where a small set of questions is asked over and over in different words. They
are usually the second layer: an exact-match cache on the normalised text answers the
literal repeats for free and without risk, and the semantic layer, with a strict
threshold, handles rewordings. This is a different thing from **Prompt caching**, which
reuses the computation for an identical prefix of a prompt and always produces the answer
the model would have given. The **Embedding similarity search** topic shows the cosine
ranking that a lookup performs.
