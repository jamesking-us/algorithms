## The idea

**Parallel agents** working on one codebase must not edit the same files in the same directory, or
they overwrite each other's half-finished work. The usual arrangement gives each agent its own
branch, checked out in its own directory (with Git, a **git worktree** does this: several working
directories backed by one repository). Each agent starts from a copy of the main branch as it was
at that moment and works alone.

Isolation postpones the meeting; it does not avoid it. Every branch must eventually be combined
with main, and by then main has moved, because other branches landed first. A **merge queue** makes
the combining orderly. Branches wait in line. The queue takes the branch at the head, rebases it on
the current main, runs the tests on the result, and then either merges it or sends it back. One
branch is handled at a time, so each is tested against exactly the main it will join.

Two things can stop a branch. A **merge conflict**: the branch changes a line that main has changed
since the branch was cut, so the two edits cannot be combined mechanically. Or the **quality
gate**: the automatic checks, here the test suite, that a change must pass before it may enter
main.

On screen the **main** table has a row per file and a column per line; a cell holds the number of
the branch that last changed that line. The **branches** table names each branch and the lines it
changes, with the version of main it was cut from (`base`), its turns at the head of the queue
(`tries`) and its state: `wait`, then `main` (**Merged**), `back` (**Sent back**) or `out`
(**Dropped**). The **queue** and the
**merged** list show the order, `main version` counts merges and `test runs` counts runs of the
suite.

What is real and what is not: the queue, the conflict rule and the order of rebase, test and merge
are the real mechanism. The agents and the tests are stand-ins. A branch is only a list of line
ranges, and whether its tests pass is stated in the input. A branch that is sent back is assumed
to be redone correctly on the new main by its agent, which is the part a real agent might get
wrong.

## Why it works

The queue maintains one invariant: main always passes the tests. Every version of main was produced
by taking a passing main, adding one branch, and testing that exact combination before accepting
it. Testing branches separately does not give this, because two changes that each pass alone can
fail together.

- **Four branches that touch different lines**: nothing overlaps, each branch rebases cleanly and
  merges at its first turn. Four merges, four test runs.
- **Two pairs of branches overlap**: B1 merges; B2 changes lines 4 to 7 of `api.py`, and B1 has
  changed lines 4 and 5 since B2 was cut. B2 is sent back, its agent redoes the work on the new
  main (its `base` moves from 0 to 1), and at its second turn it merges. The same happens to B4
  behind B3. All four reach main, in the order B1, B3, B2, B4, after six turns.
- **A branch that passes alone but fails on top of another**: B2 touches different lines from B1,
  so the rebase is clean, and B2's tests passed on its own branch. On top of B1 they fail, say
  because B1 renamed a function that B2 calls. No comparison of lines could find this; only
  running the tests on the combined result does. B3 is simply broken: it fails, is sent back,
  fails again and is dropped. Main never contained either failure.
- **Four agents edit the same file**: B1 merges, and the other three all conflict with it and are
  sent back. Redone, B2 and B3 get in, but B2's merge moves main again under B4, which conflicts a
  second time and is dropped. Seven turns for three merges.

## Cost

Each turn at the head of the queue costs a rebase and, if that is clean, a full run of the tests.
With no conflicts that is one test run per branch, one after another, so the queue's throughput is
bounded by the duration of the test suite: a suite of ten minutes merges at most six branches an
hour, however many agents are producing them. Conflicts add turns, and every branch sent back also
costs its agent the work of redoing the change. The hot-file run shows how that grows: when n
branches touch the same lines, each merge can invalidate all the others, and the number of turns
grows towards n squared.

## Pitfalls

- **Taking "sent back and redone" for granted.** Here a resubmitted branch is correct by
  assumption. A real agent resolving a conflict may drop the other side's change or produce code
  that merges and is wrong. The tests at the gate are the only defence, and only as good as their
  coverage.
- **Testing the branch and not the result.** Checks that ran on the branch before the rebase say
  nothing certain about the branch after it.
- **A gate that can be skipped.** The invariant holds only if nothing reaches main except through
  the queue.
- **Flaky tests.** A test that fails at random sends good branches back and stalls everyone behind
  them. A queue makes the cost of flakiness visible very quickly.
- **Many agents on one file.** The queue keeps main correct but cannot make conflicting work
  cheap. Split tasks so that they touch different files, or do the conflicting ones in sequence.
- **Line overlap is a proxy.** Two edits to the same line conflict even if they agree, and edits
  to different lines can break each other, as the third input shows.

## In practice

Large repositories use merge queues so that main stays releasable while hundreds of changes a day
land on it. Real queues add batching: they test several queued branches together, merge them all
if the batch passes, and split the batch to find the culprit if it fails, which raises throughput
when failures are rare. With coding agents the pattern matters more, because many agents produce
branches faster than a person could review and combine them by hand. The file sizes and counts in
these inputs are illustrative.
