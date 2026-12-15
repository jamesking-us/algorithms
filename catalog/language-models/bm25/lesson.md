## The idea

**BM25** is the standard way to rank documents for a keyword query. It looks only at words:
which query words a document contains, how often, how rare those words are in the whole
collection, and how long the document is. It is the keyword half of a **hybrid search**, the
half that finds exact words such as an error code or a function name, alongside a semantic
search that finds similar meaning. Exact-word matching is also what an agent leans on when it
does **agentic search**: instead of consulting a prebuilt index it issues keyword searches
itself, reads what comes back, and searches again with better words.

A document's score is a sum with one part for each query word:

    part = idf × f × (k1 + 1) / (f + k1 × (1 - b + b × length / average length))

- **f** is how often the word occurs in the document.
- **idf**, the inverse document frequency, is ln(1 + (N - n + 0.5) / (n + 0.5)) for a word
  found in n of the N documents. A word in every document is worth almost nothing; a word
  in one document is worth a lot.
- **k1** controls how quickly repeats stop counting. **b**, between 0 and 1, controls how
  much a long document is penalised.

Everything on screen is the real mechanism; there is no model in this topic. A token is a
whitespace-separated word, and the documents are written in lower case without punctuation
so that splitting on spaces is enough.

The table "counts" has a row for each document and a column for each query word, holding f,
plus the document's length in tokens. Its last two rows fill in for each word the number of
documents that contain it and the resulting idf. The table "scores" then shows each word's
part for each document, the total, and the rank. Variables shows the query, k1, b and the
average length.

## Why it works

Each of the three ingredients fixes a way that plain word counting goes wrong.

**Rarity.** In **A rare word outweighs a common one repeated three times** the query is
"timeout error". Every document contains "error", so its idf is 0.11; only one contains
"timeout", idf 1.20. The document that says "error" three times scores 0.16. The one that
says "timeout" once scores 1.45. Counting matches would have ranked them the other way.

**Length.** A long document contains more of every word just by being long. In **A long
document with two matches loses to a short one with one**, the 13-token document mentions
"refund" twice and the 2-token document once; the average length is 5. The length term makes
each occurrence in the long document count for less, and the short one wins, 0.92 to 0.66.
**The same documents with b = 0: length is ignored and the long one wins** turns the
penalty off and the order flips, 0.95 to 0.69.

**Saturation.** The first occurrence of a word says the document is about it; the tenth adds
little. In **Six occurrences score less than twice one**, all documents have the average
length, so one occurrence scores exactly the idf, 0.36. Two score 0.49 and six score 0.65.
However many repeats there are, the part can never pass idf × (k1 + 1), here 0.78.

## Cost

| Measure | Cost |
|---|---|
| As implemented here | every document is read for every query: O(L + q·n) for n documents of L tokens in total and q query words |
| With an inverted index | only the documents that contain a query word are touched |
| Memory, inverted index | one entry per distinct word per document |

Real search engines never scan the collection. They keep an **inverted index**: for each
word, the list of documents containing it with the count f. The lengths, the average and
each word's n are stored as well, so a query walks a few lists and does the arithmetic above.

## Pitfalls

- **Only exact words match.** "money back" does not find a document that says "refund".
  This vocabulary gap is what semantic search is for, and why the two are combined.
- **Tokenisation decides what a word is.** "Error", "error" and "errors" are three different
  tokens unless something makes them one. Real engines lower-case the text, strip
  punctuation and often reduce words to a stem. This code does none of that.
- **Scores are not comparable across queries or collections.** The idf depends on the
  collection and the number of parts on the query. A score of 1.45 means nothing by itself.
- **k1 = 1.2 and b = 0.75 are conventions.** They are common starting values, not constants
  of nature. Short, uniform documents may do better with a smaller b.
- **Word order and meaning are ignored.** "dog bites man" and "man bites dog" score the same.
- **Other idf formulas can go negative.** The older form without the "1 +" is negative for a
  word in more than half the documents. The form used here is always positive.
- **Ties.** Documents with equal scores keep their original order here.

## In practice

BM25 is the default ranking of most full-text search engines, and it remains a strong
baseline: for queries that contain an identifier, a name or a quoted phrase it often beats
embedding search. A hybrid search runs both and merges the two rankings, for instance by
reciprocal rank fusion. Variants adjust the formula for documents with several fields, so
that a match in a title counts for more than a match in the body.
