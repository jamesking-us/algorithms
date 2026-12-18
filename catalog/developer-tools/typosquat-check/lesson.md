## The idea

Installing a package runs someone else's code with your permissions. The name typed into
the install command is the only thing that selects whose code it is. Two kinds of wrong
name are dangerous. A **typo** of a popular name may have been registered by an attacker
who is waiting for exactly that slip; this is **typosquatting**. And a name that was simply
made up may not exist yet, or may exist because someone noticed that the name gets made up
often. Language models do invent package names that sound right, and they tend to invent
the same ones repeatedly, which makes those names worth registering to an attacker.

The check shown compares a proposed name with a **registry** of names known to be good.
There are three outcomes. The name is in the registry: it is known. The name is not in the
registry but is within a couple of single-letter edits of one that is: it is probably a
typo of that name, and installing it is refused. The name is near nothing: it is unknown,
and should not be installed until someone has checked where it came from.

The `registry` table has one row per known name. Computing an edit distance means filling a
table, so two cheap tests come first. `length gap` is the difference in length. `letter gap`
counts the letters one name has too many of and the letters it has too few of, and takes the
larger count. Neither can exceed the true distance, so if either is already above the limit the
name is skipped. For the names that pass both, a table named `distance to` followed by the name
appears and is filled in, and its last cell goes into the `distance` column.

The procedure is real. The registry is a stand-in: eight invented names, none of which is
a real package, where a real list holds thousands. No model is involved; the proposed name
is simply an input.

## Why it works

The edit distance counts the fewest insertions, deletions and substitutions of one letter
that turn one name into the other, which is a fair model of mistyping. The two gaps are
lower bounds. One edit changes the length by at most one, and it can correct at most one
surplus letter and one missing letter. So a gap above the limit proves the distance is above
the limit without computing it.

- **exact-match**: `snarkyaml` is in the registry. The scan stops at it and no distance is
  computed.
- **one-letter-typo**: `quiljson` has one `l` too few. Seven names are skipped on the
  letter count, the distance to `quilljson` is computed as 1, and the name is flagged.
- **invented-name**: `jsonquill` has the same letters as `quilljson` in another order.
  Both gaps are zero, so the full table is filled, and the distance is 8. Nothing is near.
  The verdict is "unknown name".
- **close-but-legitimate**: suppose `bloopport` is a real, harmless package. It is one
  letter from `bloopsort` and is flagged all the same. The check cannot tell a typo from
  a coincidence.

## Cost

The gaps cost time proportional to the lengths of the two names. A distance table for names
of lengths n and m has (n + 1)(m + 1) cells. In all four inputs at most one table is filled
for eight names. That ratio is what makes the check usable against a long list. The edit
distance topic in the dynamic programming module explains the table itself.

## Pitfalls

- **Being published proves nothing.** The check is only as good as the list. If the registry
  were "every name that exists", a squatted name would be in it and would pass as known.
  The list has to be names there is some reason to trust: an organisation's approved
  dependencies, or long-established packages.
- **False alarms are part of the design.** As **close-but-legitimate** shows, near names
  are sometimes real. The flag should lead to a decision by someone, and an allow-list for
  the names that have been decided.
- **Edit distance misses other tricks.** Swapped words, as in **invented-name**; a hyphen
  for an underscore; a look-alike character from another alphabet; the same name under a
  different owner or in a different registry. Each needs its own rule.
- **Unknown is not malicious, and known is not safe.** The verdicts say how much checking
  the name still needs. A known package can still ship a bad release.
- **The limit is a trade.** A limit of 1 misses two-letter slips. A limit of 3 flags a
  large share of short names.

## In practice

Package registries and security scanners run checks of this kind, and some registries refuse
new names that are too close to popular ones. For a coding agent the check belongs in the
tool that installs dependencies, not in the model's judgement: before any install command
runs, the name is compared with the project's existing dependencies and an approved list,
and a "likely typosquat" or "unknown name" verdict stops the step and asks a person. Pinning
exact versions and hashes in a lock file covers the other half, by making sure that a name
that was checked once keeps meaning the same code.
