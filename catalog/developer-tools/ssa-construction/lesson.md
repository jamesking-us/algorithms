## The idea

In ordinary code a variable is assigned many times, so "the value of `x`" depends on where
you are. A compiler that wants to reason about values first rewrites the function so that
every name is assigned in exactly one place. This is **static single assignment form**, or
SSA. `x = 1; x = x + 2` becomes `x1 = 1; x2 = x1 + 2`, and from then on a name and a value
are the same thing.

Straight-line code only needs new names. The difficulty is a join. If one branch assigns
`x1` and the other `x2`, which name does the code after the join read? SSA adds a
**phi function** at the top of the join block: `x3 = phi(x1, x2)` takes the first argument
if control arrived from the first predecessor and the second if it arrived from the second.
The whole problem is deciding where phis are needed, without putting one for every variable
in every block.

The answer comes from **dominance**. Block `d` dominates block `b` if every path from the
entry to `b` passes through `d`. The run on screen has four steps.

1. **Dominators.** `dom Bk` beside the graph `cfg` holds the blocks that dominate `Bk`. It
   starts as "all blocks" and is cut down to the block itself plus what all its
   predecessors agree on, pass after pass, until nothing changes.
2. **Immediate dominators.** `idom Bk` is the closest dominator of `Bk` other than itself.
   These links form the dominator tree.
3. **Dominance frontiers.** `DF Bk` lists the blocks where the dominance of `Bk` ends: a
   block that has a predecessor dominated by `Bk` but is not itself strictly dominated by
   it. A value assigned in `Bk` is the only one that can be seen everywhere `Bk` dominates;
   at the frontier it meets a value from elsewhere.
4. **Phis and renaming.** For each variable, every block in the frontier of a block that
   assigns it gets a phi, added as a row at the bottom of the table `code`. A phi is an
   assignment too, so its own frontier counts. Then one walk down the dominator tree gives
   each assignment a fresh number, written in the column `defines`, and replaces each read
   by the name current at that point, written in the `arg` columns. The line `in SSA form`
   shows the statement just rewritten.

All four steps are the real algorithm that compilers run. What is small is the input: three
to six blocks written for this page, already cut into blocks, with no parser in front. The
dominator tree is shown as the `idom` lines, not as a second picture.

## Why it works

A name may be read wherever its assignment dominates the read, because then the assignment
has certainly run and nothing else could have set that name. The frontier is exactly where
this stops being true, so a merge is needed there and nowhere else. During renaming, the
walk enters a block only after every block that dominates it, so "the current name of `x`"
is always the right one; on leaving a block it forgets that block's names, because its
siblings in the tree are not dominated by it.

- **branch-and-join**: `B2` and `B3` both assign `x` and both have `DF = B4`, so `B4` gets
  `x3 = phi(x1, x2)`. `a` and `y` are assigned in blocks with empty frontiers and get no
  phi.
- **straight-line**: three blocks in a row. Every frontier is empty. `x` and `y` are each
  assigned twice and simply become `x1`, `x2`, `y1`, `y2`.
- **loop**: the body `B3` jumps back to the header `B2`, so `DF B3 = B2`, and `B2` is in its
  own frontier. The header gets `i2 = phi(i1, i3)` and `s2 = phi(s1, s3)`. Watch the second
  argument of each: it stays empty until the walk has renamed the body, because the name
  that flows around the back edge does not exist before then.
- **branch-in-loop**: `s` is assigned in `B4`, inside an `if` inside the loop. That puts a
  phi for `s` at the join `B5`, and because that phi is an assignment, another at the
  header `B2`. `n` is assigned once in the entry and gets none: the title's point is that
  phis are placed per variable, not per join.

## Cost

With `b` blocks, the dominator sets here are one machine integer each and a pass over the
graph costs O(b + e); the number of passes is small for structured code, two on screen,
and at most `b`. Computing frontiers climbs the dominator tree from each
predecessor of each join, O(b²) in the worst case and close to linear in practice. Placing
phis is one worklist per variable. Renaming visits every statement once. The total number
of phis can reach `b` per variable but is normally a small fraction of that.

## Pitfalls

- **A phi is not an instruction.** No processor has one. Before code is emitted each phi is
  turned into copies at the ends of the predecessor blocks, and doing that naively is wrong
  when phis in one block read each other's results.
- **All phis of a block act at once.** `i2` and `s2` in the loop header both read the names
  that arrive on the edge, not each other.
- **Minimal is not pruned.** This construction places a phi wherever two assignments meet,
  even if nothing reads the variable afterwards. Compilers either check liveness first or
  delete dead phis later.
- **Version 0.** A variable read before any assignment appears as `x0`, the value it had on
  entry. In a real function that is a parameter or a bug.
- **These graphs are toys.** They have no unreachable blocks, no exceptions and no pointers.
  A store through a pointer may or may not assign `x`, and real compilers keep such
  variables in memory instead of in SSA names.

## In practice

Nearly every optimising compiler built since the 1990s uses SSA as its main representation,
following the construction published by Cytron, Ferrante, Rosen, Wegman and Zadeck in 1991.
Constant propagation, dead-code removal and value numbering become simple once each name
has one definition. Production compilers compute immediate dominators directly, with the
Lengauer-Tarjan algorithm or the simple iterative scheme of Cooper, Harvey and Kennedy,
instead of whole dominator sets.
[Dataflow analysis](../../developer-tools/dataflow-analysis/) answers "which assignment
reaches this read?" with sets at every block; SSA writes the answer into the names
themselves. [Register allocation](../../developer-tools/register-allocation/) is what later
maps the many SSA names back onto a few machine registers.
