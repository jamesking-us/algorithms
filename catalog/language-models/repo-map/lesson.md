## The idea

A model asked to change one file of a repository needs to know what the rest of the code
offers: which functions exist and where. The whole repository does not fit in its context,
and most of it is irrelevant to the task. A **repo map** is a compact outline, one line per
file listing the names it defines, that is put in the prompt as orientation. The outline has
a **token budget**, so only some files get a line, and the question is which.

The choice is made on a **code graph**: every file is a node, and an edge runs from a file to
each file it refers to. Building that graph ahead of time by parsing the source is a form of
**codebase indexing**. The files are then ranked by personalised PageRank. Picture a reader
who follows a reference from the current file to another, again and again, and now and then
jumps back to a starting file. With no conversation every file is equally likely as a
starting point. With one, the files being edited are about 50 times as likely as the rest,
so the walk spends its time in the code those files depend on. Outlines are added in rank order until the next
one does not fit.

The `repo` graph shows each file with its current rank. `rank in thousandths` keeps the
final ranks, one column per conversation, and `repo map` grows by one outline per chosen
file with a running `total`. Files in the conversation are purple, files in the map are
green, and the first file that does not fit is grey.

Everything here is the real mechanism except the parsing: the graph and the outlines are
given by the input, where a real tool extracts them from source files. No language model
runs, since building a repo map does not need one. A token is a whitespace-separated word, so
`db.py: connect query commit` costs 4.

## Why it works

Each round, a file keeps none of its rank: 85% is split evenly among the files it refers to
and 15% goes back to the starting points in proportion to their restart weight. A file that
refers to nothing sends all of its rank back the same way. Rank is only moved, never created,
so the ranks always add up to 1, and each round changes them by at most 85% of the change in
the round before, so they settle. The trace records two rounds and skips to the settled
ranks. A file ranks high when files that rank high refer to it, which is what "the code this
task leans on" means.

All three inputs use one repository of nine files: `api` calls `auth` and `cart`, each of
those has two helpers, and nearly everything ends up in `db` and `util`.

- **no-conversation**: with even restarts, `util` (350) and `db` (179) lead because the whole
  repository funnels into them. The map is `util`, `db`, `auth`: 12 of 14 tokens.
- **conversation-moves**: the same repository and budget, ranked twice. While `auth` is being
  edited the map is `util`, `db`, `token`, `hash`; while `cart` is being edited it is `util`,
  `db`, `price`, `stock`. The shared base stays and the helpers swap. A file in the
  conversation is skipped, because the model already has it in full.
- **tight-budget**: the budget is 6. `util` takes 4, `db` does not fit, and both conversations
  get the same one-line map. The ranks differ exactly as before, but the budget ends the map
  before the files that differ are reached.

## Cost

One round touches every node and edge once, O(V + E). The number of rounds depends on the
damping factor and the tolerance, not on the size of the graph: at 0.85 the change is sure
to be below 0.0001 within 57 rounds, and the inputs here settle in 10 to 33. Sorting the files is O(V log V) in general (the insertion sort
here is O(V²), fine for nine files), and filling the map is O(V). Space is O(V + E). The
expensive step in a real tool is the one this topic skips, parsing every file, and its result
is cached per file so only changed files are parsed again.

## Pitfalls

- **Global rank is not relevance.** Without personalisation the map is the same for every
  task: the most referenced utility files. **no-conversation** shows this.
- **A budget that is too small erases the personalisation.** In **tight-budget** the highly
  ranked common files use it up.
- **Files that refer to nothing must give their rank back.** Otherwise the total leaks away
  every round and the ranks no longer add up to 1.
- **Stopping at the first outline that does not fit can leave room.** In
  **no-conversation** 2 tokens stay unused although `hash` would fit. Skipping ahead fills the
  budget but puts a lower-ranked file in before a higher-ranked one.
- **The map is orientation, not content.** It tells the model a function exists. To use the
  function correctly the model, or the agent around it, still has to read the file.
- **Counting words understates real tokens.** Code is full of punctuation and long
  identifiers, which a real tokenizer splits into several tokens each.

## In practice

Several coding assistants build a map like this: they parse each file with a syntax-tree
parser, collect definitions and references, weight an edge by how often and how specifically
a name is used, rank with personalised PageRank, and search for the largest map that fits the
token budget. Other tools index a codebase differently, with embeddings of code chunks for
similarity search or with a language server's symbol index, and some skip the index and let
the agent search the files itself with text search tools. The approaches combine: a small map
for orientation and search for the details.
