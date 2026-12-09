## The idea

Cut a string into pieces so that every piece is a palindrome, using as few cuts as possible.
`BANANA` needs one cut, `B | ANANA`. A string of different characters needs a cut between
every pair, and a palindrome needs none.

Two tables share the stage.

- `palindrome` answers, for every substring, whether it reads the same both ways: 1 or 0 in
  the row of its first character and the column of its last. It is filled one diagonal at a
  time, shortest substrings first. A substring is a palindrome when its two ends match (the
  end tiles of the string flash as they are compared) and what lies between them is a
  palindrome: the cell diagonally down and to the left. Substrings of length 1 and 2 need only
  the comparison.
- `cuts` holds, under each character, the fewest cuts that split the string up to and
  including that character.

To fill `cuts[j]`, first ask whether the whole prefix is a palindrome; if so, no cut is
needed. Otherwise try every possible last piece `s[i..j]`, shown as the band over the tiles.
If `palindrome[i][j]` is 1, the split can end with that piece, and costs one cut more than
the best split of everything before it, `cuts[i−1]`. The smallest of these is the answer for
`j`.

## Why it works

Any split of `s[0..j]` into palindromes ends with some piece `s[i..j]`, which must be a
palindrome. If `i = 0` there is no cut at all. Otherwise the pieces before it split
`s[0..i−1]`, and they use the fewest cuts only if that split is itself a best one. So

`cuts[j] = 0` if `s[0..j]` is a palindrome, otherwise `min(cuts[i−1] + 1)` over every
`i ≤ j` with `s[i..j]` a palindrome.

There is always at least one choice, `i = j`, since one character is a palindrome.

The palindrome table makes each test a single lookup. It is correct for the same reason as
in the longest palindromic subsequence: `s[i..j]` is a palindrome exactly when `s[i] = s[j]`
and `s[i+1..j−1]` is one, and that shorter substring sits on an earlier diagonal.

To read off the pieces, the algorithm remembers for each `j` where its best last piece
starts. The walk back marks those pieces in orange in `palindrome`, and the prefixes they
end in `cuts`.

Choose **Longest pieces first is not best**. Taking the longest palindrome at the front each
time gives `AA | BB | A | B`, three cuts. The table finds `AA | B | BAB`, two: the second piece
should be the short `B`, so that the last three characters stay together. (`A | ABBA | B` is
another split with two cuts. When several last pieces are equally good, the table keeps the
longest, because it tries them longest first.)

## Cost

Filling `palindrome` takes O(n²) time and space. Filling `cuts` tries up to `j` last pieces
for each `j`: another O(n²). In all **O(n²)** time and space.

## Pitfalls

- **Testing palindromes from scratch.** Checking each candidate piece character by character
  inside the `cuts` loop costs O(n) per test and O(n³) in all. The table is what keeps it
  quadratic.
- **Greedy splitting fails.** Taking the longest palindrome at the front, or the longest one
  anywhere, does not give the fewest cuts.
- **Cuts and pieces.** The answer counts cuts, one fewer than the pieces. An empty string or
  a single palindrome needs zero.

## In practice

Minimum-cut palindrome partitioning is mostly a teaching problem and an interview staple,
but its structure is common: a test on every substring, precomputed in a table, followed by a
one-dimensional pass that chooses the last piece. Word break and text segmentation have the
same shape with a dictionary in place of the palindrome test, and the same O(n²) palindrome
table is used to list every palindromic substring of a string.
