## The idea

Does `a[i]` ever read outside the array? Testing can only say "not on the inputs I tried".
**Abstract interpretation** answers for all runs at once by executing the program on
descriptions of values instead of values. Here the description is an **interval**: `i` is
"somewhere in [0, 9]". If every index stays inside `[0, length - 1]` under that
description, the access is proved safe for every possible run.

The program is a control-flow graph, the graph `cfg`, with a condition on some edges: the
edge into the loop body is taken only when `i < 10`. The table `ranges` has a row for the
entry of each block and for each statement, and a `min` and `max` column per variable. The
analysis keeps a `worklist` of blocks and repeats four operations.

- **Transfer.** Run a block's statements on intervals: if `i` is in [0, 9] then `i + 1` is
  in [1, 10].
- **Refine.** Crossing an edge with a condition cuts the interval down: [0, 10] under
  `i < 10` becomes [0, 9]. If nothing is left, the edge cannot be taken.
- **Join.** Where edges meet, take the smallest interval that covers both arrivals.
- **Widen.** At a loop header, if a bound moved since the last visit, do not follow it step
  by step: send it straight to infinity. The note on screen says when this happens.

Widening guarantees the analysis ends but overshoots, so when the worklist is empty there
is one **narrowing** pass: each block's entry is recomputed once from its predecessors, and
an infinite bound is replaced by the recomputed one. Finally every access is checked and
its two cells are marked "Index proved in bounds" or "Index may be out of bounds".

This is the real method on a real, if small, abstract domain. The programs are four blocks
written for this page and handed over as a graph, with no parser; the only statements are
assignments of `x`, `x + y` or `x - y` and array accesses.

## Why it works

Every operation only ever makes an interval larger than the set of values it stands for:
join covers both sides, widening jumps outward, and refine removes only values that the
condition rules out. So at every moment the table over-approximates what real runs can do,
and when nothing changes any more it over-approximates all of them. "Safe" is therefore a
proof. "May be out of bounds" is only a warning: the interval may contain values no run
produces.

- **bounded-loop**: `i` starts at 0 and the body runs while `i < 10`. The header first sees
  [0, 0], then [0, 1] comes round the back edge and widening makes it [0, ∞]. The edge
  condition cuts that to [0, 9] inside the body, which is all the check needs: the array
  has ten elements. Six block visits, however many times the loop runs.
- **no-widening**: the same program with widening off. The header grows to [0, 1], [0, 2],
  ... one round at a time: 23 block visits for a loop of ten, and a loop to a million would
  need millions. With a bound that depends on an unknown it would in effect never end;
  the cap `max_visits` is there to stop it.
- **narrowing-recovers**: an access `a[i]` after the loop, with eleven elements. After
  widening, the exit edge `i >= 10` leaves [10, ∞] and the access is reported. The
  narrowing pass recomputes the header as [0, 0] joined with [1, 10], so the exit has
  exactly [10, 10] and the alarm is withdrawn.
- **off-by-one**: the condition is `i <= 10` with ten elements. The body sees [0, 10],
  narrowing changes nothing, and the alarm stands. It is a true one: the last iteration
  reads `a[10]`.

## Cost

With widening, each bound of each variable at a loop header can change only a couple of
times before it is infinite, so the number of block visits is proportional to the size of
the program times the number of variables, and independent of how long the program would
run. Without widening the number of rounds follows the loop count. Each visit costs time
proportional to the block's statements.

## Pitfalls

- **Intervals forget relations.** After `j = i + 1` the domain knows a range for each but
  not that `j - i = 1`. Proving `a[j - 1]` safe may then fail. Relational domains (octagons,
  polyhedra) keep such facts at a much higher cost.
- **Widening can lose what narrowing cannot recover.** One narrowing pass helps when a loop
  condition bounds the variable. A bound that comes from elsewhere, or a second nested
  loop, may stay infinite. Real analysers widen to nearby program constants first.
- **An alarm is not a bug report.** The analysis is sound, not complete: it never misses an
  out-of-bounds access in the model, but it reports some that cannot happen.
- **Sound for the model only.** Integer overflow, aliasing through pointers and calls to
  unknown code all need modelling, or the proof says nothing about the real program.
- **The stand-in here.** "Infinity" is a large number, there is one array and no functions,
  and the programs are toys.

## In practice

The framework is due to Patrick and Radhia Cousot, 1977. It is how static analysers prove
the absence of run-time errors in avionics and automotive control software, where every
array access and division must be shown safe before the code flies. Compilers use small
versions of it everywhere: range analysis to remove bounds checks, and constant
propagation, which is abstract interpretation with the domain "one known value or
anything". Linters and automated code reviewers use the same machinery to flag a possible
null or an index that may be negative.
[Dataflow analysis](../../developer-tools/dataflow-analysis/) is the special case where the
description is a finite set of facts, so the sets can only grow a bounded number of times
and no widening is needed. Intervals have infinitely many values, which is why this page
needs it. [Symbolic execution](../../developer-tools/symbolic-execution/) takes the
opposite trade: exact about each path, but unable to cover them all.
