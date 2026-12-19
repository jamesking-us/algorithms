## The idea

A test runs a function on one input and follows one path. **Symbolic execution** runs it on
an unknown input, a symbol `x` instead of a number, and follows every path. Assignments
build expressions: after `z = x + y` the variable `z` holds the expression `x + y`, shown
beside the picture. At a branch whose condition depends on the unknowns, execution
**forks**. One copy continues with the condition added to its **path condition**, the other
with its negation.

The path condition, the stack `path condition` on screen, is the list of constraints an
input must satisfy to drive the program down the current path. After each fork a **solver**
is asked whether any input satisfies it. If none does, the path is **infeasible** and is
dropped: the node in the tree `paths` is marked "No input takes this path". If a path
reaches `fail()`, solving its path condition gives a concrete input that triggers the
failure, ready to be pasted into a test.

The tree `paths` grows one node per fork, labelled with the condition taken. The table
`code` counts how often each line ran, summed over all paths.

Loops are the hard part. A loop whose bound depends on `x` has one path for zero
iterations, one for one, and so on without end. This page uses **bounded unrolling**: after
`unroll` iterations on a path, the path is cut and marked "Cut off: loop limit reached".

What is real: the forking, the path conditions, the pruning and the tree. What is a
stand-in: the solver. Here every expression is linear in one or two inputs and every input
lies in a small range, so the solver simply tries every combination, smallest first. A real
tool hands the same constraints to an SMT solver, which handles 64-bit arithmetic, arrays
and bit operations without enumerating anything. The functions are a few lines written for
this page, given as a syntax tree with no parser.

## Why it works

Two inputs that satisfy the same path condition take the same branches, so they execute
the same statements. The path conditions of the leaves therefore split the input space
into classes, one per path, and exploring one representative of each class explores
everything the function can do. Pruning is safe because an unsatisfiable condition
describes no input at all.

- **nested-conditions**: `fail()` sits behind `x > 90`, then `y == 7`, then `x + y < 100`.
  The explorer forks three times, and the innermost path condition is solved to
  `x = 91, y = 7`. Only 2 of the 10000 possible inputs take this path, so a random test has
  a chance of 1 in 5000 per try, and with 32-bit inputs the odds would be astronomically
  worse. Four paths and seven solver calls find it for certain.
  [Coverage-guided fuzzing](../../developer-tools/coverage-guided-fuzzing/) attacks the
  same problem from the other side, by mutating inputs that reached new code.
- **infeasible-branch**: with `d = x - y`, the branch `x < y` followed by `d >= 0` asks for
  `x < y` and `x - y >= 0` together. The solver finds nothing, the node is rejected, and
  the `fail()` behind it is correctly never reported. The other `fail()` is real, and is
  found with `x = 97, y = 6`.
- **loop**: `while i < x` with `x` unknown. Each test of the loop condition forks: leave
  now, or go round again. The path that leaves after three iterations has `s = 6` and
  reaches `fail()` with `x = 3`. After four iterations the remaining path is cut, and the
  closing note says so: inputs above 4 were not examined.

## Cost

The number of paths can double at every branch, so it is exponential in the number of
branches executed: this is **path explosion**, and it is what limits the technique. Each
path costs its length in statements plus one solver call per fork. Here a solver call
tries up to 100 or 10000 points; a real solver's cost depends on the constraints and is,
in the worst case, exponential too.

## Pitfalls

- **Cut is not clean.** A path cut at the loop limit was not explored further. "No bug
  found" then means "none within four iterations".
- **The solver sets the limit.** Multiply two unknowns, hash a value or call into the
  operating system, and the constraints leave what a solver can decide. This page rejects
  a product of two unknowns outright. Real tools fall back to running that part concretely
  with one chosen value, which loses completeness.
- **Path conditions grow.** Every fork adds a constraint, and each solver call rereads all
  of them. Real engines cache results and simplify as they go.
- **Infeasible paths are common.** Without pruning, most of the tree in real code is
  unreachable combinations of branches, and every warning from it would be a false alarm.
- **Small domain here.** Trying every input works because there are at most 10000. It is
  the stand-in for the solver, not a method that scales.

## In practice

The idea dates from James King's 1976 paper. It became practical in the 2000s, when SMT
solvers became fast, in two forms: tools such as KLEE that explore a program's paths to
generate high-coverage tests, and "concolic" testers that run the program on a concrete
input while collecting the path condition, then negate one constraint to get the next
input. Security teams use it to find inputs that reach a crash deep in a file parser, and
to check that a patch really closes the path. Hybrid fuzzers switch to symbolic execution
when random mutation is stuck at a comparison like `y == 7`.
[Abstract interpretation](../../developer-tools/abstract-interpretation/) makes the
opposite trade: it covers all paths at once by merging them, and pays with false alarms.
