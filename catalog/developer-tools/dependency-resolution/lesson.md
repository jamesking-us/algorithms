## The idea

Your program needs two libraries. Each of them needs other libraries, in certain ranges of
versions, and some of those ranges disagree. A **dependency resolver** has to choose one
version of every package that is needed, so that every range written by a chosen version is
met. People want the newest versions that work.

The plain method is backtracking. Take the next package that something already chosen
needs. Try its versions, newest first. A version is rejected at once if it falls outside a
range that a chosen package asks for, or if its own ranges exclude a version already
chosen. Otherwise choose it and go on. When a package has no version left, go back to the
choice before and try its next version.

Backtracking alone can be very slow, because it goes back to the *latest* choice, which is
often not the one at fault. **Conflict learning** repairs that. At a dead end, collect the
earlier choices that caused it: the package that asked for this one, and every choice that
knocked out one of its versions. Those choices can never all appear in a solution. Write
that down as a learned conflict. Then go back, skipping every choice that is not on the
list, and from now on refuse any version that would complete a learned conflict.

`versions` has a row for each package and a column for each version number, newest on the
left. Cells are marked as chosen, as clashing with an earlier choice, as tried and failed,
or as skipped because of something learned. `learned conflicts` gains a row at each dead
end, and counts how often each row has since ruled a version out.

This is the real search, at toy size. The registry is invented: a handful of packages with
generic names, versions that are small whole numbers, and ranges given as a lowest and a
highest version.

## Why it works

Every rejected version has a reason, and the reason names earlier choices. If each version
of a package is ruled out by some choice in a set, then with that set chosen the package
cannot be installed, whatever else is chosen. So the set is a true statement about the
registry, not about the path the search took, and it stays valid for the rest of the
search. A learned conflict that depends on no choice at all says there is no solution.

- **backtrack-once**: `ui 2` needs `cert 2`, but `net` needs `cert 1`. The search learns
  that `ui 2` and `net 1` leave no `cert`, goes back to `ui`, takes `ui 1`, and finishes.
  The answer is not the newest of everything.
- **newest-works**: no range is in the way. Four choices, no going back.
- **diamond-conflict**: `left` and `right` both need `base`, in ranges that never overlap.
  Each learned line follows from the ranges and the lines above it, down to "whatever is
  chosen: no app". Read from the top, the table is the explanation a person needs.
- **thrashing**: learning is switched off. `gfx 2` and `net 1` cannot agree on `zip`, but
  `font` and `log` are chosen in between, so the search tries all their versions under each
  doomed choice: 46 versions tried.
- **thrashing-learned**: the same registry. The first dead end blames `gfx 2` and `net 1`,
  and the search jumps back over `font` and `log` without touching them. Later `gfx 2` is
  refused on sight because of a learned line. 18 versions tried.

## Cost

Deciding whether any valid choice exists is NP-complete, so every resolver is exponential
in the worst case: v versions of each of p packages give up to v^p combinations. Learning
does not change that bound. It changes what happens in practice, where conflicts involve a
few packages each and one learned line removes a whole family of dead ends. Each attempt
here checks the new version against every chosen package and every learned conflict.

## Pitfalls

- **"Newest first" is a preference, not a promise.** The first solution found favours the
  packages chosen first. Another order can give another valid answer, which is one reason
  projects record the result in a lock file.
- **An answer says the ranges agree, not that the code works.** A range is a claim by an
  author about versions they may never have tried.
- **Without learning, the order decides everything.** **thrashing** would be quick if
  `net` were looked at before `font` and `log`. Real registries do not arrange themselves
  that way.
- **A failure needs an explanation.** "No solution" is useless to a person. The chain of
  learned conflicts is what a good resolver prints.
- **The model is small.** Real ranges have their own syntax, and packages may be optional,
  apply to one platform, or offer features that add needs of their own. Some ecosystems
  let two versions of a package live side by side, which makes this problem easier and
  others harder.

## In practice

Several Linux package installers hand the problem to a satisfiability solver,
and the [DPLL SAT solver](../../game-search/dpll-sat-solver/) topic shows the core of one;
conflict learning came from that field. PubGrub, used by several language package
managers, is built around learned conflicts so that it can print the chain of reasons.
Other tools sidestep the search: Go picks the oldest version that satisfies everyone, which
needs no backtracking. The search itself is the backtracking of
[constraint satisfaction](../../game-search/constraint-satisfaction/), with packages as
variables and versions as values. Coding agents run resolvers all the time, often without
noticing. When an agent adds or upgrades a dependency and the install fails, the
explanation chain says which requirement to relax. An agent that instead pins versions by
trial and error is doing this search by hand, without the learning.
