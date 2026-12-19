## The idea

When several judges, human or model, rank the same set of candidate answers, something has to
turn their rankings into one decision. That something is a **voting rule**, and different
reasonable rules can pick different winners from the same ballots. This topic runs four of
them side by side:

- **Plurality**: count only first choices.
- **Borda count**: with m candidates, a first place is worth m - 1 points, a second m - 2,
  down to 0 for last.
- **Instant runoff**: if no candidate has a majority of first choices, remove the one with the
  fewest and move its ballots to their next choice still standing; repeat.
- **Condorcet**: compare every pair head to head. A candidate that beats every other one is
  the **Condorcet winner**. There may not be one.

The `ballots` table has one row per group of identical ballots ("4 judges") and one column per
place. As a rule runs, the places it is counting are marked **Counted**, and in the runoff
the candidates already removed are marked **Eliminated**. The `scores` table collects each
rule's tally per candidate and marks the winner of each column **Wins**. The `head to head`
table shows, for each pair, how many judges prefer the row's candidate to the column's.

The four rules are implemented exactly. No language model runs: the judges' rankings are
given in the input. Ties go to the candidate listed first.

## Why it works

Each rule answers a slightly different question: who is most often the favourite
(plurality), who sits highest on average (Borda), who would win a sequence of eliminations
(runoff), who beats everyone one on one (Condorcet). The inputs show them disagreeing.

- **rules-disagree**: 13 judges, four candidates, and four different winners. D has the most
  first choices (6) but is last for 7 judges. C is never first but is second or third on
  every ballot and wins the Borda count with 22 points. The runoff removes C, then B, and
  A wins with 7 of 13. B beats every other candidate 7 to 6 head to head, so B is the
  Condorcet winner.
- **condorcet-cycle**: 7 judges prefer A to B, 6 prefer B to C, and 5 prefer C to A. Every
  candidate loses to someone, so no Condorcet winner exists, even though each judge's own
  ranking is perfectly consistent. Plurality and Borda pick A; the runoff removes B and C
  wins.
- **spoiler**: B leads plurality with 4 first choices to A's 3 and C's 2. Without C, its two
  judges would move to A, and A would win 5 to 4. C cannot win, but by standing it changes
  the winner. The runoff, the Borda count and the head-to-head comparison all pick A.
- **majority-loses-borda**: 3 of 5 judges put A first, a majority, yet B wins the Borda count
  because the other 2 put A last and B is second everywhere else. A beats each rival 3 to 2.

## Cost

With n judges and m candidates, plurality and Borda read every ballot once, O(n·m). The
runoff has up to m - 1 rounds of O(n·m) each, O(n·m²). The head-to-head table compares every
pair on every ballot, O(n·m²). Grouping identical ballots, as the table does, divides n by the
number of duplicates.

## Pitfalls

- **No rule is fair in every sense.** Arrow's theorem says no ranked rule with three or more
  candidates satisfies a short list of natural fairness conditions at once. Pick the property
  that matters for the task.
- **Plurality is open to spoilers**, as **spoiler** shows: similar candidates split their
  support. When candidate answers come in near-duplicates, cluster them before voting.
- **Borda rewards being inoffensive**, and it depends on the number of candidates: adding a
  weak candidate shifts every gap. It also invites strategic ranking.
- **Majorities can cycle.** A pairwise method needs a tie-break for **condorcet-cycle**, and
  the tie-break then decides the outcome.
- **The ballots here are given.** No judge model runs; the rankings are part of the input,
  so the topic shows what the rules do with rankings, not how good the rankings are.
- **Judges are not independent.** Several model judges sharing a bias agree for the wrong
  reason; more ballots do not fix a shared error.

## In practice

Evaluation pipelines aggregate judge rankings when comparing model outputs, and
**Parallelization and voting** takes a plurality over sampled answers. Pairwise preferences
from many comparisons also feed rating systems such as **Elo ratings from pairwise
comparisons**, and **Calibrating an LLM judge** measures how far the judges agree before
anyone trusts the aggregate. Elections use plurality, runoffs and ranked-choice ballots;
committees often use Borda-like scoring.
