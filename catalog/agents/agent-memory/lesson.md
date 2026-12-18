## The idea

An agent that works across many sessions collects more notes than fit in its context: what
the user said, what it tried, what it learned. They go into a **memory store**, and before
each task the agent pulls a few of them back. Which few is decided by a score. The usual
score has three parts, and this topic shows all three at work:

- **Recency**: how long since the record was last used. It decays exponentially: here it is
  100 for a record used just now and falls by a factor of e every 20 time units.
- **Importance**: how much the record matters whatever the question, from 1 to 10, set when
  the record is written.
- **Relevance**: how well the record matches the present query.

The total is a weighted sum of the three, each brought to a scale of 0 to 100. The k records
with the highest totals are recalled (k is 2 here), and recalling a record counts as using
it, so its `last used` time moves to now. When the store is full, the record with the lowest
total, scored with no query, is evicted to make room.

The `memory` table has a row per record and a column for each part of the score. `weights`,
`time` and `query` are shown as variables. Recalled records are marked in the `total` column
and evicted rows are marked across.

Two things on screen are stand-ins. Relevance is **keyword overlap**: the percentage of the
query's keywords that the record also has. A real store compares embeddings of the query and
the record instead. Importance is a number written in the input; a real agent usually asks a
model to rate each record as it is stored. The scoring, the decay, the top-k selection, the
refresh on recall and the eviction are the real mechanism.

## Why it works

Each part covers a failure of the others. Relevance alone returns a note from last year as
readily as one from this morning. Recency alone returns small talk. Importance alone returns
the same few records to every question. A sum lets a record win by being strong on two parts
and weak on the third, and the weights say which strengths count.

- **recency-dominates**: recency is weighted three times. At time 50 the query is "suggest a
  dinner recipe". The record "allergic to nuts" has importance 90 and relevance 66, but it
  was stored at time 0 and its recency has decayed to 8: total 180. "ordered pizza" (275) and
  "said thanks" (256) are a few time units old and are recalled instead. The agent plans
  dinner without the one fact it needed. The second query repeats the result, because the
  first recall refreshed the two winners.
- **weights-keep-it**: the same records with importance and relevance doubled and recency
  counted once. The allergy now scores 320 and is recalled first. Being recalled refreshes
  it, so at time 60 its recency is 61 instead of 5.
- **store-overflows**: the store holds four records. Each new record first evicts the one
  with the lowest total: "likes jazz" (71), then "asked about weather" (42), then "said
  thanks" (47). The important allergy survives all three evictions. The last query,
  "schedule a team lunch", recalls the two records about meetings; the allergy is third with
  268 and is left out, because only one of the query's three keywords matches it.

## Cost

A query scores every record, O(n) for n records, and each score is O(1) apart from the
relevance comparison. Picking the best k is O(n × k) as written and O(n log k) with a heap.
Eviction is another O(n) scan. Real stores avoid scanning everything for relevance by keeping
the embeddings in a nearest-neighbour index, and apply recency and importance to the
candidates that index returns.

## Pitfalls

- **Keyword overlap is not embedding similarity.** It is exact and has no notion of meaning:
  "lunch" does not match "food" unless someone tagged it so. Embeddings are better at that and
  worse in other ways (they find things that sound alike). Nothing on screen measures a real
  retriever.
- **The weights are a judgement, and there is no right setting.** The first two inputs differ
  only in the weights and recall different records. Tune them on cases where the right answer
  is known.
- **Refreshing on recall feeds itself.** A record that is recalled becomes recent, which
  helps it be recalled again. Useful records stay alive, and so do wrong ones.
- **Importance is set once.** A model rating its own notes will rate some trivia high and
  some facts low, and the rating is never revisited unless the system does it on purpose.
- **Old facts go stale.** A store keeps "the meeting is on Thursday" beside "the meeting moved
  to Friday" unless something reconciles them.
- **Memory is an attack surface.** Whatever is stored is later placed in the prompt. Text
  from a web page or a tool result that gets saved as a memory is a delayed prompt injection.
- **Eviction is permanent, and k is a hard cut.** The last query of the third input shows a
  fact that mattered coming third when two were allowed.

## In practice

The three-part score was popularised by a research simulation of characters that remember
their days, and most agent memory systems since use some form of it. Assistants with a memory
feature store short notes about the user and fetch them by embedding similarity. Coding
agents more often keep memory as plain files of notes that are loaded at the start of a
session, which trades selective recall for something a person can read and correct. Related
topics in the language models module show the pieces a production store is built from:
**Embedding similarity search** and **HNSW vector index** for relevance, and **Context
compaction** for what to do when even the recalled notes are too many.
