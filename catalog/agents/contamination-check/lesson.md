## The idea

A benchmark measures what a model can do with tasks it has not seen. If a task and its
answer were in the training data, a pass may be recall, and the score says less than it
seems to. **Contamination checking** looks for benchmark items in a corpus of training
text.

The check here is the simplest one that works at scale: **n-gram overlap**. Cut every
corpus document into runs of n consecutive words, hash each run, and keep the hashes in a
set. Then slide the same window along each benchmark item and look every run up. The share
of an item's runs found in the corpus is its overlap score, and items at or above a
threshold, here 50%, are **flagged**. Last, compare how the model did on the flagged items
with how it did on the rest. A large gap is the warning; the pass rate on the unflagged
items is the figure to report.

The variable `reading` names the text being read, first each corpus document and then each
benchmark item, and `n-gram` holds the run of words under the window. `corpus n-grams` is
the hash set: a run of words goes in as a 32-bit FNV-1a hash, shown by its last four hex
digits, and a lookup probes one bucket. The table `benchmark` has a row per item, labelled with where the item really
came from (`copied`, `reworded` or `new`), and columns for its number of n-grams, how many
were found, the share, the flag and whether it was passed.

The hashing, the set, the window and the scores are the real mechanism. The rest is small
and made up: the corpus is four invented sentences, the items are six invented questions,
and "passed" is read from a lookup table that stands in for a model. No model is run, and
the label saying where an item came from exists only because the data are invented.

## Why it works

Long runs of words are close to unique. Two texts written independently share plenty of
three-word runs ("what is the") and almost no eight-word runs, so a shared long run is
strong evidence of copying. Hashing makes the lookup cost the same whatever the size of the
corpus, and keeping only hashes makes the set far smaller than the text.

The length n is the whole trade. Long runs give few false flags and are broken by any edit.
Short runs survive edits and also match stock phrases.

- **verbatim-copies**: two of six items appear word for word inside corpus documents. Every
  one of their 8-word runs is found, both are flagged at 100%, and nothing else scores above
  zero. The stand-in passes 2 of 2 flagged items and 1 of the other 4.
- **reworded-copy-missed**: the corpus copy of the first item has one extra word, "and then
  sells" for "and sells". An item of 13 words has six 8-word runs, and every one of them
  spans the edit: none is found, and the leaked item is marked as missed. One inserted word
  defeated the check.
- **shorter-n-grams**: the same data with n = 4. The reworded item now shares 7 of its 10
  runs and is flagged. So is a new item, "what is the sum of the first ten odd numbers",
  because the corpus has the same sentence about even numbers: 5 of its 7 short runs match.
  The second flag is wrong.
- **canary-string**: both leaked items were rewritten throughout and share no 8-word run
  with the corpus. The check finds nothing. But the first document contains the
  benchmark's **canary string**, a random marker published with the benchmark so that its
  presence in a corpus can be searched for. Finding it shows that the benchmark file was
  collected, which the overlap scores could not.
- **clean-corpus**: none of the benchmark is in the corpus. Nothing is flagged and no score
  is above zero.

## Cost

Indexing hashes every window of every document: O(W × n) character work for W corpus words
as written here, where each window is hashed from scratch. A rolling hash, as in the
**Rabin-Karp** topic, updates the hash from one window to the next in constant time and
makes it O(W). Checking an item of w words costs w lookups. Memory is one hash per distinct
run, which for a real corpus is the binding limit: billions of runs. Large checks use a
Bloom filter, which keeps a few bits per run and accepts a small rate of false matches, or
sample the runs.

## Pitfalls

- **The model is a lookup table.** The pass and fail marks are typed into the input. The
  gap between flagged and other items is there to show what to compute; its size says
  nothing about real models.
- **Rewording defeats it.** Paraphrase, translation, renamed variables and reordered
  sentences all leave the content available to a model and remove the shared runs. A clean
  overlap report is weak evidence of a clean benchmark.
- **You can only search the corpus you have.** Training corpora are rarely available in
  full. No match in a sample is not no match.
- **Answers leak without questions.** A solution posted on its own shares few runs with the
  task text. Check the reference answers as well as the prompts.
- **Normalise the text first.** Here everything is lower-case words separated by single
  spaces. Real text needs the same treatment for case, punctuation and line breaks, or
  exact copies are missed for trivial reasons.
- **Hashes collide.** Two different runs with the same hash count as found. With 32 bits
  and a few dozen entries this does not happen; with billions it does, and wider hashes are
  used.
- **Flagged items may differ in other ways.** Widely copied problems are often the famous,
  easier ones, so a higher pass rate on them is not all recall. Compare like with like
  where possible.
- **A canary proves presence only.** Its absence shows nothing, since a copy can be
  stripped of it, and it works only if those assembling training data look for it.

## In practice

Published contamination studies compare benchmarks against training corpora with word or
token windows, typically between 8 and 50 tokens long, and report scores on the overlapping
and the clean items separately. Benchmark authors embed a canary string in their files and
ask that documents containing it be kept out of training sets. Other defences attack the
problem from the other side: test sets that are kept private, tasks written after a
model's training data was collected, and tasks generated fresh for each evaluation. For
finding near-copies between whole documents, as opposed to shared runs inside them, the
**MinHash** topic shows how a short signature estimates the overlap of two sets of runs
without comparing them all.
