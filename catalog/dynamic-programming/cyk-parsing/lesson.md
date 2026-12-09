## The idea

A context-free grammar describes a language with rules such as `S -> A B`: the symbol `S` may
be replaced by `A` followed by `B`. Parsing asks whether a sentence can be derived from the start
symbol, and how. The **CYK algorithm** (Cocke, Younger, Kasami) answers for any grammar in
**Chomsky normal form**, where every rule is either `A -> B C`, two nonterminals, or `A -> a`,
one character. The grammar is in the caption at the start of each input.

The idea is to decide, for every piece of the sentence, which nonterminals derive it, starting
with the shortest pieces. A nonterminal derives a single character if it has a rule for that
character. It derives a longer piece if some rule `A -> B C` and some split of the piece into a
left part and a right part have `B` deriving the left part and `C` the right part. Both parts
are shorter, so their answers are already known.

The table `derives` has a row for each nonterminal and a column for each piece of the sentence:
first the single characters, then the pieces of two, and so on up to the whole sentence. A 1 in
row `B`, column `aab` means that `B` derives `aab`. The column for a piece is the set of
nonterminals that derive it; a blank cell means "does not". The sentence below shows the
current split, with `left` and `right` marking the two parts. The sentence is accepted if the
start symbol, the first row, derives the last column.

When it is accepted, the parse tree is built from the table, top down: for each node, the first
rule and split that work. The cells it uses turn orange. When it is not, the last cell of the
first row turns grey.

## Why it works

By induction on length. Single characters are right by the `A -> a` rules. A piece of length
`L` is derived by `A` exactly when the first rule used is some `A -> B C`, and `B` and `C`
derive the two parts of some split. Both parts are shorter than `L`, so their cells are filled
and correct before any piece of length `L` is considered. Chomsky normal form is what makes this
possible: every rule either produces one character or splits into exactly two parts.

**baaba is in the language** uses the grammar `S -> A B | B C; A -> B A | a; B -> C C | b;
C -> A B | a`. The tree at the end is one derivation: `S` splits `baaba` into `b` and `aaba`.

**abbab is not** uses the same grammar. Many shorter pieces are derived, but no rule for `S`
fits any split of the whole, and the last cell of row `S` stays blank.

**a^n b^n: aaabbb is in** uses a grammar for the language of `a`s followed by the same number
of `b`s: `S -> A T | A B; T -> S B`. The parse tree nests: each `S` wraps one `a` and one `b`
around a smaller `S`. In **a^n b^n: abab is not**, `ab` is derived twice, but nothing derives
`aba`, `bab` or `abab`.

## Cost

There are about `n²/2` pieces. Each has fewer than `n` splits, and each split tries every
binary rule: **O(n³ · r)** time for `r` binary rules, and **O(n² · k)** space for `k`
nonterminals. Here a rule is skipped once its left side is known to derive the piece.

## Pitfalls

- **The grammar must be in Chomsky normal form.** Rules with three symbols on the right, empty
  rules or rules such as `A -> B` have to be converted first. Every context-free grammar can be
  converted, but the grammar may grow, and the parse tree is then a tree of the converted
  grammar.
- **The empty sentence.** A grammar in this form derives no empty string. A language that
  contains it needs a special rule `S -> ε` and a special case.
- **Pieces in the wrong order.** Filling by start position rather than by length reads cells
  that are not filled yet.
- **A yes is not a parse.** The table says which nonterminals derive each piece. To get a tree,
  either keep back-pointers or search the table again, as here. Ambiguous grammars have more
  than one tree; counting them is a small change, adding counts instead of setting 1s.

## In practice

CYK is the standard example of dynamic programming over spans, and its cubic time is the
benchmark for general context-free parsing. Compilers do not use it: programming languages are
designed for grammars that linear-time parsers (LL, LR) handle. It is used where grammars are
ambiguous and general: natural-language processing, where the probabilistic version finds the
most likely parse tree, and RNA secondary-structure prediction, where the same span-by-span
tables appear.
