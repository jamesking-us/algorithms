## The idea

Searching a large codebase for a string by reading every file takes time proportional to the
size of the codebase, for every search. An index avoids that. Word indexes, as used for
prose, do not fit code well: people search for fragments such as `max_len`, `>read(` or half
an identifier, which are not words. A **trigram index** works for any substring.

A trigram is three consecutive characters. Before any search, every file is cut into its
trigrams, and for each trigram the index stores a **posting list**: the files that contain
it. To search, cut the query into trigrams too. A file that contains the query must contain
every one of them, so the files that could match are those on all of the query's posting
lists: their intersection. Only those **candidates** are read.

The `files` table lists six one-line files. The `posting lists` table gains one row per
trigram of the query, with an x under each file that contains the trigram; files still on
every list so far are marked as candidates, and `candidates` counts them down. Then each
candidate is read in full and marked as a match or as read for nothing. `files read` is the
number that matters: it is the work the index did not save.

Everything shown is the real mechanism, at toy scale. The index is built before the trace
starts, and `trigrams in the index` reports its size.

## Why it works

The intersection can only err on one side. Every file that contains the query is in every
posting list, so no match is ever lost. A file can be in the intersection without containing
the query, because its trigrams may be scattered. That is why candidates are confirmed by
reading them: the index is a filter, and the read is the answer.

- **selective-query**: `max_len`. Its trigrams are rare, the lists intersect to one file,
  and one file is read out of six.
- **common-trigrams**: `def `. Five of the six files define a function, so five are
  candidates and all five are read. The index saved one file.
- **too-short-for-the-index**: `(s` has two characters and no trigram. The index cannot
  exclude anything and all six files are read, to find three matches.
- **false-positive**: `reader`. The file `http.py` contains `read_header`, which has all
  four trigrams of the query, two from `read` and two from `header`, without containing
  the query. It is a candidate, it is read, and it does not match.

## Cost

Building the index reads everything once. A search then costs the lengths of the posting
lists it intersects, plus the sizes of the candidates it reads. For a query with at least
one rare trigram that is a tiny fraction of the corpus. For a query made of common trigrams
it approaches reading everything. The index itself is large, often a sizeable fraction of
the text it indexes, because every position of every file contributes a trigram; the lists
are stored sorted and compressed.

## Pitfalls

- **Short queries get no help.** Fewer than three characters means no trigram at all.
- **Common trigrams are nearly useless.** Three spaces, `the`, `();` are in almost every
  file. Good implementations start the intersection with the shortest list.
- **Candidates are not answers.** Skipping the confirming read turns **false-positive**
  into a wrong result.
- **The index must follow the files.** A stale index misses matches in files edited since
  it was built, which is worse than a slow search because nothing signals it.
- **Case and encoding matter.** A case-insensitive search needs either a lower-cased index
  or a query expanded into every casing of each trigram.

## In practice

Large code search services are built this way, and the same idea speeds up `LIKE '%text%'`
queries in databases. Regular expressions are handled by deriving from the expression a
formula of trigrams that any match must contain, joined by AND and OR, running that against
the index, and then running the real expression on the candidates. Coding agents search
constantly: finding a definition, every caller of a function, every use of a
configuration key. On a small repository a plain `grep` over the files is fast enough. On a
large one each search would otherwise read gigabytes, and an index makes it interactive.
The lesson for whoever writes the query, person or agent, is the one the inputs show: a
longer, rarer literal is cheaper to search for and gives fewer irrelevant hits.
