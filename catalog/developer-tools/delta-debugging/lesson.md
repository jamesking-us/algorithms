## The idea

A program crashes on a long input: a file of 2,000 lines, a command with forty flags, a
recorded session of 300 actions. Almost all of it has nothing to do with the crash, and the
bug is far easier to understand once the irrelevant parts are gone. **Delta debugging**
removes them automatically. It needs only one thing: a way to run the program on a candidate
input and see whether it still fails.

The algorithm shown is **ddmin**. Cut the input into chunks, at first two halves. Try each
chunk alone; if one still fails, keep just that chunk and start again. Otherwise try the
input with each chunk left out; if one of those still fails, keep it. If nothing smaller
fails, cut into twice as many chunks and repeat. Stop when the chunks are single elements
and none can be removed.

Each row of the `tests` table is one run of the program. The columns are the positions of
the original input. A row shows the elements that were kept, with the ones left out of that
test marked, and the last column says whether the program still fails. The row label says
what was tried: "only 2 of 4" is the second of four chunks alone, "drop 2 of 4" is
everything but that chunk. A "yes" means the smaller input is kept and later rows shrink
further from it. A "no" means the pieces are put back.

The algorithm is real. The program is a stand-in: it "fails" when its input contains the
trigger elements in order, with anything in between. Nothing is actually executed.

## Why it works

Every kept step makes the input strictly shorter, so the process ends. It ends only after
every single element has been tried for removal and each removal made the failure go away.
The result is **1-minimal**: no one element can be dropped. Testing coarse chunks first is
what makes it fast. When half the input is irrelevant, one test removes it.

- **one-culprit**: eight flags, and `-f` alone crashes the program. The second half fails
  alone, then its first half, then `-f`. Six tests, the first being the whole input.
- **two-that-must-meet**: the crash needs `-b` and `-g` together. Neither half fails alone,
  and neither does any quarter, so "only" tests stop helping. The "drop" tests take over
  and remove one irrelevant chunk at a time. Seventeen tests reach `-b -g`.
- **order-matters**: the failure is a `read` after a `shut`. The input has a `read` before
  the first `shut`, and words after the pair, none of which matter. Eighteen tests reduce
  eight words to `shut read`: the third word and the fifth.

## Cost

Each row is one run of the program, and that run is the expensive part. In the best case each
round halves the input and the count is about 2·log₂ n. In the worst case, when chunks must be
removed one at a time at the finest granularity, it is on the order of n² tests. The header
gives these bounds for an input of n elements. Remembering the inputs that have already
passed avoids repeating a test when the granularity changes; the implementation shown does
this, and so the table never lists the same passing input twice.

## Pitfalls

- **Minimal is local.** The result cannot lose one element, but a quite different, shorter
  failing input may exist. ddmin does not look for it.
- **The test must check for the same failure.** If the reduced input crashes for another
  reason, the reduction happily follows the new bug. Compare the error message or the stack,
  not only "it failed".
- **Chunks ignore structure.** Dropping half the lines of a source file usually gives
  something that does not parse, which "fails" in an uninteresting way or passes for the
  wrong reason. Structured reducers cut along the grammar: whole statements, whole blocks.
- **Flaky failures break it.** One run that passes by luck makes the algorithm put back
  elements it could have dropped, or keep the wrong ones.
- **It is not the same as shrinking in a property test.** Property-based shrinking, shown in
  the topic of that name, knows what kind of value it is shrinking and has moves for it,
  such as making a number smaller. ddmin knows only that the input is a sequence, and only
  removes. It works on any failing input, including one found in production.

## In practice

Andreas Zeller and Ralf Hildebrandt published ddmin in 2002. The same search is used on more
than inputs: on the set of changes between a working and a broken version, on compiler
options, on the steps of a failing test, on the lines of a configuration file. Reducers for
compiler bug reports are built on it. A coding agent uses it before it starts reasoning:
given a failing test with a large input, or a long sequence of its own actions that ended in
a broken state, it can script the check and reduce the case to a few elements, which is
both cheaper to read and much more likely to point at the cause. `git bisect` is the special
case where the "input" is an ordered history and only a prefix is ever kept.
