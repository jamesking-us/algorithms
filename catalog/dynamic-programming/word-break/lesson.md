## The idea

Given a string with the spaces taken out and a dictionary of words, decide whether the
string can be written as dictionary words one after another, and if so find such a split.
`applepenapple` is `apple pen apple`.

Decide it for every prefix, shortest first. The table's columns are the boundaries between
characters: the column under a character stands for the prefix that ends with it, and the
first, unlabelled column for the empty prefix. Its top row, `split`, holds 1 if that prefix
can be split into words and 0 if not. The empty prefix can, trivially.

For each prefix, the algorithm tries every dictionary word as its **last** word. The band
over the tiles shows where that word would have to sit. If the characters there spell the
word, the answer depends on what comes before it, so the algorithm reads the `split` cell
where the word begins and copies it into the word's own row. A 1 in a word's row means "the
prefix up to here can end with this word". If any word's row gets a 1, the prefix's `split`
cell is 1. Cells stay empty where a word does not fit.

When the last column's `split` cell is 1, walk back: find a word with a 1 in that column, take
it, jump back to the column where it begins, and repeat. The cells used turn orange.

## Why it works

A split of the first `e` characters ends with some word `w`. Removing it leaves a split of
the first `e − |w|` characters. So

`split[0] = 1`, and `split[e] = 1` exactly when some word `w` matches the text just before
position `e` and `split[e − |w|] = 1`.

Every `split` cell read lies to the left of the one being filled, so it is already known.
The word rows record which words make each prefix work, which is exactly what the walk back
needs.

Choose **catsanddog splits two ways**: under the final `g`, only `dog` has a 1, but under the
`d` of `and` both `and` and `sand` do: `cats and` and `cat sand` both work. The walk back
takes the first word in the dictionary that has a 1, so it reports one split of the possible
ones. In **catsandog cannot be split** every word matches somewhere, `dog` even at the very
end, but what comes before that `dog` is `catsan`, which no words make: the `dog` cell in the
last column holds 0.

## Cost

With `n` characters and `k` words of length at most `L`, each prefix tries every word and a
match check costs up to `L` comparisons: **O(nkL)** time. The table as drawn is n × k cells;
the `split` row alone, O(n) space, is all that the yes or no answer needs.

A variant tries every start position `i` instead of every word and looks `s[i..e]` up in a
hash set. That is O(n²) lookups, better when the dictionary is large and the text short.

## Pitfalls

- **Plain recursion explodes.** Trying each word at the front and recursing on the rest
  revisits the same suffix again and again. On `aaaa…ab` with words `a`, `aa`, `aaa` it takes
  exponential time before discovering that no split exists. The table, or memoization,
  solves each prefix once.
- **Greedy longest match fails.** Taking the longest dictionary word at the front each time
  can leave a rest that no words make. With the words `cat`, `cats`, `sand` and `dog`, it
  takes `cats` from `catsanddog` and is stuck with `anddog`, although `cat sand dog` works.
- **Listing every split** is a different problem: there can be exponentially many.

## In practice

Word segmentation is a real problem for languages written without spaces, such as Chinese
and Japanese, and for hashtags and domain names. Real segmenters score the candidates with
word frequencies and choose the most probable split, which turns this table into a shortest
path or Viterbi search over the same prefixes. Tokenizers for language models do something
similar with sub-word vocabularies.
