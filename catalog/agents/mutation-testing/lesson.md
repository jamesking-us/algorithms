## The idea

A **unit test** runs a piece of code on chosen inputs and checks the results. A suite of them
that passes says the code is right on those inputs. How much that is worth depends on the
suite, and the usual measure, line coverage, only records which lines ran, not whether
anything checked what they computed. This matters more when the tests were written by the
same agent that wrote the code, and more still given **test tampering**: an agent told to
make the build green can do it by weakening an assertion or deleting a case, and coverage
will not move.

**Mutation testing** measures the suite directly. Make a small change to the code, a
**mutant**: swap `>=` for `>`, turn `+` into `-`, move a constant by one. Run the tests. If
some test fails the mutant is **killed**; if they all still pass it **survives**, which means
the suite cannot tell the right program from that wrong one. The share killed is the
**mutation score**.

The `program` table holds a small function, one operation per line: a comparison, a choice
(`?` picks `right` if `left` is true, `else` otherwise) or arithmetic. The cell being mutated
is highlighted and then restored. The `mutants` table adds a row per mutant with the outcome
of each test, stopping at the first failure, and the verdict, `dead` or `live`. Everything on screen is the
real mechanism. No model is involved; the programs and tests are written by hand.

## Why it works

A test kills a mutant only if it reaches the changed line, the change alters a value there,
and the altered value reaches something the test checks. A surviving mutant shows that one of
those three is missing, and it names a specific line and a specific change, so it tells
you which test to write.

The first two inputs use a shipping rule: orders of 50 or more ship free, others pay 5.

- **weak-suite**: two tests, f(10) = 15 and f(100) = 100. They run every line. Six of nine
  mutants die. The three survivors are `>=` to `>`, 50 to 51 and 50 to 49: the suite never
  tries an order near 50, so it cannot tell where the boundary is.
- **boundary-tests**: add f(50) = 50 and f(49) = 54. All nine mutants are killed.
- **equivalent-mutant**: a function that returns the gap between two numbers by picking the
  larger and the smaller and subtracting. Changing `>` to `>=` only matters when the two are
  equal, and then either choice gives the same result. This mutant behaves exactly like the
  original. No test can kill it, so 2 of 3 is the best possible score.

## Cost

Every mutant needs a run of the suite: O(m · t) test runs for m mutants and t tests, where m
grows with the size of the program. On real code this is the obstacle. The standard
remedies are to stop at the first failing test (as here), to run only the tests that cover
the mutated line, to mutate only the lines changed in a commit, and to sample.

## Pitfalls

- **Equivalent mutants cap the score.** Deciding whether a mutant is equivalent is undecidable
  in general, so a score under 100% needs a person to look at the survivors.
- **Mutants are small on purpose.** The method assumes tests that catch small errors also
  catch large ones. That is usually true and is not guaranteed.
- **A killed mutant can be killed for a bad reason.** A test that crashes on every change, or
  compares against a stored snapshot of the output, kills mutants without stating what the
  code should do.
- **The score can be gamed too.** Tests can be written to kill the mutants a tool generates.
  The survivors are the useful output; the percentage is not a target.
- **The original must pass first.** If the unchanged program fails a test, every mutant
  "dies" at once and the score means nothing. The algorithm checks this before it starts.

## In practice

The idea dates from the 1970s and stayed in research for decades because of its cost. Mature
tools now exist for most languages, and large engineering organisations run them on changed
lines only, showing surviving mutants to reviewers as comments on the change. For
agent-written code it is one of the few checks on tests that needs no human opinion: a
suite whose assertions were stripped out to get a pass will show every mutant surviving.
