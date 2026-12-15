## The idea

A coding agent changes files, and a model can only produce text, so the two have to agree on
an **edit format**: how a change is written down. The model could write the whole file out
again, which is slow, costs tokens in proportion to the file, and risks changing lines it was
only meant to copy. It could write a diff with line numbers, but models count lines poorly.
The search-and-replace format avoids both. An edit is two pieces of text: a passage that is
in the file now, and what to put in its place. The passage itself says where the change goes.

The rule that makes this safe is that the search text must occur in the file exactly once.
If it is not there, the file is not what the model believes it is. If it is there twice,
nothing says which occurrence was meant. In both cases the edit is refused and the file is
left alone. A different design hands a loosely written sketch of the change to an **apply
model**, a second, small model that merges it into the file. That trades this strict check
for flexibility and is not shown here.

The `file` row is the file's text. The `search` row slides along underneath it, and
characters are compared left to right at each position until one differs. On a single full
match the replacement, shown in the `replace` row, is spliced in and the new characters turn
green. When there are two matches both are bracketed in the file. Each edit's outcome is
recorded under `edit 1`, `edit 2` and so on.

The matcher, the uniqueness rule and the splice are the real mechanism. No language model
runs: the edits are scripted, where a real agent's model would write them after reading the
file.

## Why it works

An edit is a claim about the file ("this text is here") joined to an instruction. Checking
the claim before acting turns a wrong belief into an error message, where a line-number
format would quietly change the wrong lines. The refusal goes back to the model as the tool's
result, and the model can read the file again or quote more of it.

- **applies**: `save(a + b)` occurs once, at position 26. It is replaced by
  `save(merge(a, b))`.
- **missing**: the edit searches for `save(a+b)` but the file has `save(a + b)`. The
  alignment at position 26 gets as far as `save(a` and fails on the space, every other one
  fails sooner, and the edit is refused. A person would call the two the same. An exact
  matcher does not.
- **ambiguous**: `load(` occurs at positions 4 and 17. The search stops at the second match
  because two is already too many, and the edit is refused. The second edit quotes more
  context, `b = load(`, which occurs once, and is applied.
- **sequence**: four edits are applied one after another, each to the file the earlier ones
  left. The third searches for `x = get(k);`, text that the first edit already changed to
  `x = get(k, 0);`, so it is refused. The fourth was written against the current text and
  applies. The file ends as `x = int(get(k, 0)); put(k, x + 1)` with 3 of 4 edits applied.

## Cost

The search here tries every position and compares until a mismatch: O(n · m) in the worst
case for a file of n characters and a search text of m, and close to O(n) on ordinary text,
where most alignments fail on the first character. A linear-time matcher such as
Knuth-Morris-Pratt gives O(n + m) always. The splice is O(n) on a flat string. For the
model, an edit costs tokens in proportion to the passage quoted and its replacement, not to
the size of the file, which is the reason for the format.

## Pitfalls

- **Whitespace is part of the text.** Models often reproduce a line with different
  indentation or spacing, as in **missing**. Some tools retry with whitespace ignored, which
  applies more edits but can match a place that was not meant.
- **Short search texts are ambiguous, long ones are fragile.** Too little context matches
  twice. Too much gives more characters the model can get wrong.
- **Edits go stale.** An edit is only valid against the text it was written for. After any
  change to the file, by an earlier edit or by a person or a formatter, later edits written
  before that change may no longer match. **sequence** shows it.
- **A batch can stop halfway.** Three of four edits applied leaves a file nobody planned.
  Tools either apply a batch all or nothing, or report each result so the model can repair.
- **Replacing every occurrence must be asked for.** Doing it by default when the text occurs
  twice hides the ambiguity this rule exists to catch.
- **An empty search text matches everywhere.** It needs its own meaning, usually "create the
  file", or must be rejected.

## In practice

Most coding agents offer an edit tool of this shape: a file path, the old text, the new
text, an error if the old text is absent or not unique, and often a flag to replace all
occurrences. Many also refuse to edit a file the agent has not read in the current session,
which catches stale edits earlier. The other formats are in use too: whole-file rewrites for
small files, unified diffs matched by their context lines with the line numbers ignored, and
patch formats that name a function or class as an anchor. Which format a model handles most
reliably differs from model to model, so agent builders measure it.
