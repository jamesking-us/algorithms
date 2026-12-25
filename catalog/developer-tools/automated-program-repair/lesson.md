## The idea

A test fails. **Automated program repair** tries to produce the fix with no person in the
loop. The classic recipe is **generate and validate**, and it has three parts:

1. **Localise the fault.** Run every test and record which lines it executes. A line that
   failing tests run and passing tests do not is a good suspect; a line every test runs says
   little. **Spectrum-based fault localisation** turns that into a score per line. The one
   used here (Tarantula) is the share of failing tests that run the line, divided by that
   share plus the share of passing tests that run it, as a percentage.
2. **Generate patches.** Starting at the most suspicious line, make one small change:
   replace the operator by a near relative (`>=` by `>` or `<`, `+` by `-`) or move a
   constant by one. These are the same edits that
   [mutation testing](../../agents/mutation-testing/) uses to *break* programs, applied in
   the hope of mending one.
3. **Validate.** Run the tests on the changed program. If all pass, keep the change as the
   patch. Otherwise put the line back and try the next change.

The table `program` holds a small function with one operation per line: `result` is set to
`left op right`, and a line with a name under `when` runs only if that variable is not zero.
The value of the last line that ran is the function's result. The table `spectrum` has a
column per test: the first row is the verdict, each later row says whether that line `ran`,
and the last column is the suspicion score. The cell being changed in `program` is
highlighted, and the table `patches` adds a row per candidate with each test's outcome up to
the first failure and the decision to `keep` or `drop` it.

Nothing here is simulated: the tests really run on an interpreter for this little language,
and the scores and verdicts come from those runs. What is scaled down is everything else.
Real repair tools work on full programs and search far larger spaces of edits.

## Why it works

It works when two things hold: the fault is in a line the failing tests single out, and the
right fix is one of the edits the generator can make.

**off-by-one** is the easy case. Orders of 10 or more get a discount of 4 that should be 5.
The two tests with small orders pass and never reach line 3; the two with large orders fail
and do. Line 3 scores 100 and the others 50, so the search starts in the right place. The
first candidate, `-` to `+`, fails at once; the second, 4 to 5, passes all four tests. Two
candidates, and the held-back test f(20) = 55 passes as well.

**wrong-operator** shows localisation helping less. A function meant to return the gap
between two numbers computes `a + b` on line 2 where it needs `a - b`. Line 2 runs in every
test, so it ties with line 1 at 50, and the search wastes two candidates on line 1 before
`+` to `-` on line 2 passes. Line 3 scores 0, because only the passing test runs it, and is
never touched.

## Cost

Localisation needs one instrumented run of the suite: `O(t · n)` for `t` tests on `n` lines.
The search then costs one run of the suite per candidate, and the number of candidates is
the number of suspicious lines times the edits per line; with edits that combine two changes
it is that number squared. Stopping each validation at the first failing test, as `patches`
shows, and running the tests that failed before first, are the standard savings. In practice
the test runs dominate everything.

## Pitfalls

- **Passing the tests is not being correct.** In **overfitting** free shipping should start
  at 50 and the code says 60. The suite checks 10, 100 and 59. Changing 60 to 59 makes all
  three pass, and the search stops and reports success. The held-back test f(50) = 50 gets
  55 from the patched program. The patch fits the tests; the bug is still there. This is the
  central weakness of the method, and it gets worse as the space of edits grows, because
  there are more wrong programs that happen to pass.
- **A better suite can leave nothing to find.** **no-fix** adds f(50) = 50 to the tests.
  Now 59 is rejected, and so are the other six candidates: the right constant is ten away
  and the generator moves constants by one. The honest output is "no patch", not the
  nearest miss.
- **Localisation is only a ranking.** Coverage says where failing runs went, not where the
  mistake is. A fault in code that every test runs, as in **wrong-operator**, is not
  singled out at all.
- **Guards hide faults.** The wrong condition on line 1 of **overfitting** runs in every
  test, passing or failing. The line whose *execution* differs is line 3, and line 3 is
  correct. The score for line 3 is 0 only because the failing test does not run it.
- **Put the code back.** A rejected candidate must be undone exactly before the next is
  tried, or the patches compound.
- **What this page is and is not.** The interpreter, the coverage, the scores and every test
  verdict are computed by the code on screen. The programs are three lines long and the
  generator knows two kinds of edit, which is why a search of a handful of candidates is
  enough. Nothing here says how often the method succeeds on real software.

## In practice

Generate-and-validate repair was demonstrated on real C programs around 2009 using genetic
search over statement-level edits, and the overfitting problem was documented around 2015:
many "repairs" simply deleted the functionality the failing test exercised. Later systems
restrict edits to templates mined from human fixes, or synthesise a condition from the
values seen at the fault. Repair with language models changes the generator, proposing whole
replacement snippets from the code and the failure message, and keeps the rest of the loop:
candidates are still validated by running tests, and a patch that passes is still only as
trustworthy as those tests. Held-out tests, a second independent suite, or review by a
person are the checks that catch an overfitted patch.
