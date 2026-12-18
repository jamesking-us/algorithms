## The idea

A compiler, a linter or a coding agent reading a function often needs to answer a question
without running the code: when execution reaches this line, which assignment could `x` have
come from? If the answer includes "none", `x` may be used uninitialised. If it is exactly
one constant assignment, the use can be replaced by the constant. **Dataflow analysis** is
the family of algorithms that answer such questions, and **reaching definitions** is the
standard first example.

The program is cut into **basic blocks**: runs of statements with no jump in or out except
at the ends. The blocks and the jumps between them form the **control-flow graph**, the
graph `cfg` on screen. Every assignment is a **definition** and gets a name: `d1`, `d2` and
so on. A definition **reaches** a point if some path from the definition to that point does
not assign the same variable again.

Each block is summarised by two sets. **gen** holds the definitions the block makes that
survive to its end. **kill** holds every other definition of the variables it assigns:
whatever arrives, those do not get through. Then, for a block `B`:

- `IN[B]` is the union of `OUT[P]` over every block `P` that jumps to `B`.
- `OUT[B] = gen[B] ∪ (IN[B] − kill[B])`.

The table `sets` has an IN row and an OUT row for every block and a column for every
definition. The words `gen` and `kill` in a block's OUT row show its two sets; a cell is
marked "In the set" when its definition joins the set. The algorithm keeps a **worklist** of blocks to
process, shown as a queue. It takes a block, recomputes IN and OUT, and if OUT changed it
puts the block's successors back on the worklist. When the worklist is empty, the sets are
the answer.

The analysis is the real one. The three programs are a few lines each, written for this
page, and given to the algorithm already cut into blocks and definitions; there is no parser.

## Why it works

Every set starts empty and the two equations can only add definitions to a set, never
remove one. A set can grow at most as many times as there are definitions, so the worklist
must run dry. What is left satisfies both equations at every block, and it is the smallest
such answer: a definition is in `IN[B]` only if some chain of jumps really carries it there.

- **straight-line**: three blocks in a row. Each is processed once. `B2` assigns `x`, so it
  kills `d1`, and at the start of `B3` the only definition of `x` is `d3`.
- **branch-and-join**: `B1` branches to `B2` and `B3`, which both jump to `B4`. `B2` and
  `B3` each assign `x`, so `d1` reaches neither exit. At the join the union keeps both:
  `x` from `d3` or `d5`. Only `B2` assigns `y`, so `y` is from `d2` or `d4`.
- **loop**: `B2` is a loop header with `B3` as its body, which jumps back. The first time
  `B2` is processed, `B3` has not run and its OUT is empty, so `IN[B2]` holds only `d1` and
  `d2`. Processing `B3` adds `d3` and `d4` to its OUT, which puts `B2` back on the worklist.
  The second pass adds them to `IN[B2]`, and `B3` and `B4` follow. Seven blocks are
  processed for four. At the exit, `i` is from `d1` or `d4` and `s` from `d2` or `d3`: the
  loop may have run zero times or more.

## Cost

With `n` blocks, `e` jumps and `d` definitions, each set is a row of `d` bits, here one
machine integer, so a union is one `or` operation. A block's OUT can grow at most `d` times, and each
growth re-queues its successors, which bounds the work at O(e · d) set operations. In
practice it is far less: processing blocks in an order that follows the jumps settles
straight-line code in one pass and each loop in about two, as on screen.

## Pitfalls

- **"May", not "will".** The answer is every definition that reaches along *some* path. The
  analysis does not know which branch is taken, or that a loop always runs at least once.
- **Paths that cannot happen still count.** If two branches test the same condition, the
  graph has paths that no execution follows, and their definitions are reported anyway. The
  result is safe for optimisation but produces false alarms in a linter.
- **Kill needs to know what an assignment touches.** With pointers, references or calls, an
  assignment may or may not overwrite `x`. Real analyses must assume it might not, which
  keeps more definitions alive.
- **Starting sets matter.** Starting empty and growing gives the smallest answer. Other
  analyses, such as "is this expression available on every path", must start full and
  shrink, and take the intersection at joins.
- **These programs are toys.** A real function has hundreds of definitions and the sets are
  bit vectors many words long.

## In practice

Reaching definitions is behind the warning that a variable may be used before it is
assigned, behind constant propagation, and behind the "go to the assignment this value came
from" of an editor. The same worklist with different sets gives live variables (which
values are still needed, used to assign registers and to find dead stores), available
expressions, and taint tracking (which values came from untrusted input), the basis of many
security checkers. Tools that review or rewrite code automatically lean on these analyses
to know what a change can affect.
[Topological sort](../../graphs/topological-sort/) gives the processing order that makes
the worklist converge fastest on code without loops.
[Type inference](../../developer-tools/type-inference/) is the other analysis every
compiler front end runs: it says what kind of value a name holds, where this one says which
assignment the value came from.
