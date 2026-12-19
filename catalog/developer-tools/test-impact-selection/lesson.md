## The idea

A project has thousands of tests and running them all takes an hour. You changed one file.
Most of the tests cannot possibly notice, because nothing they run touches that file.
**Test impact selection** runs only the tests the change can affect.

The build already knows which file imports which. Turn that around: for each file, which
files use it? Start at the changed file and follow those edges outward, to everything that
imports it, then to everything that imports those, and so on. This is a breadth-first
search over the reversed dependency graph. Every test reached is selected. Every test not
reached is skipped, on the argument that nothing it depends on has changed.

`files` shows thirteen files. An arrow runs from a file to each file that imports it, which
is the direction in which a change travels. The five tests are along the bottom, each with
the seconds it takes to run. `worklist` holds the files reached and not yet looked at.
`tests selected` and `seconds to run` give the result.

The search is the real mechanism, and it is all there is to the basic technique. Two things
are stand-ins. The running times are invented units, there to make the saving visible. And
one import in the graph is marked as made at run time: the search is not allowed to use it.
The input says so, which lets the last step compare what was selected with what the change
can truly reach. A real tool has no such list of what it is missing.

## Why it works

A test's result can depend on a file only through a chain of dependencies from the test to
the file. If no such chain exists and the file changes, the test runs exactly the code it
ran before and gives the same result. The search finds every file with a chain to the
change, so the selected tests are a superset of the ones whose result can differ. That
holds on one condition: the graph has every dependency.

- **leaf-change**: `money` is used by `cart` and by two tests, directly or through `cart`.
  Two of five tests are selected, 11 of 30 seconds.
- **shared-utility**: `util` is imported by nearly everything. Four of five tests are
  selected and 27 of 30 seconds are spent. Selection saves little when the change is to
  code everything rests on.
- **untested-file**: `theme` is used by `page`, and no test reaches either. Nothing is
  selected. The suite will pass, and that says nothing about the change.
- **dynamic-import**: `plugin` is loaded by `report` while the program runs, so the build's
  graph has no edge for it. Only `t_plug` is selected. `t_rep` is skipped, although the
  change can break it.

## Cost

The search visits each file and each edge at most once: O(V + E), which is negligible
beside running even one test. The saving is the running time of the skipped
tests, and it varies from nearly everything to nearly nothing with what was changed.
Keeping the graph is the continuing cost. It comes either from reading the import
statements, which is cheap and coarse, or from recording which files each test touches
while it runs, which is exact for that run and has to be recorded again as the code changes.

## Pitfalls

- **A missing edge skips a test that matters.** **dynamic-import** is the mild case. Tests
  also depend on things no import mentions: configuration and data files, generated code,
  environment variables, a schema, the version of a tool. Each needs an edge, or a rule
  that changing it selects everything.
- **Skipped is not passed.** A report should say how many tests were not run. Most teams
  that select tests still run the whole suite on a schedule, to catch what selection
  missed.
- **No tests selected is not good news.** **untested-file** shows a gap in the tests. A
  tool should report it as one.
- **Whole files are coarse.** Editing a comment in `util` selects four tests. Finer graphs,
  by function or by lines covered, select less, and cost more to keep.
- **The graph must match the change.** If the change adds an import, the old graph does not
  have it. Selection has to use the graph of the new code.
- **Tests that share state break the argument.** If one test leaves something behind that
  another reads, skipping the first changes the second.

## In practice

Build systems that track dependencies precisely, such as Bazel, select tests this way as a
matter of course: a test is a target, and a target whose inputs are unchanged is not run
again. That is the reverse view of the graph in
[incremental build](../incremental-build/), which asks what must be rebuilt, and the
selected tests can be ordered and scheduled like any other targets by a
[topological sort](../../graphs/topological-sort/). Coverage-based tools record a map from
each test to the files it executed, and some large projects go further and predict from
past failures which tests are worth running. For a coding agent, selection is what makes a
tight loop possible: edit, run the dozen affected tests, read the failures, edit again. The
two failure cases above are the ones to keep in mind. An agent that sees "all selected
tests passed" should check how many were selected, and should run the full suite before it
claims the work is done.
