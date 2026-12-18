## The idea

In many languages you can write `fun x. x + 1` without saying what `x` is, and the compiler
still knows the function takes an `int` and returns an `int`. It worked that out by
**type inference**: treating the program as a set of equations between unknown types and
solving them.

The method has two halves, and the screen shows both.

**Collect equations.** Every part of the expression gets a **type variable**, an unknown
named `t0`, `t1` and so on, written beside its node in the tree `expression`. The parameter
of a function gets one too (it has no node of its own, so its name appears only in the
equations). Then each part contributes what its shape demands:

- a number: its type is `int`;
- a use of `x`: its type equals the type of the parameter `x`;
- `fun x. body`: its type is (type of `x`) `->` (type of the body);
- `f a`, drawn as `apply`: the type of `f` is (type of `a`) `->` (type of the whole);
- `a + b`: both sides are `int` and so is the result.

These fill the table `equations`.

**Solve by unification.** Take the equations one at a time. First replace every variable
already solved by what it stands for; the variable `unify` shows the two sides after that.
Then:

- one side is an unsolved variable: record `variable := other side` in the table
  `substitution`, unless the variable appears inside the other side (see below);
- both sides are function types: they are equal exactly when their two parts are, so add
  two new equations, left with left and right with right;
- both are the same base type: nothing to do;
- anything else, such as a function type against `int`: no assignment can make them equal.
  That is a **type error**, and the node the equation came from is marked.

When every equation is solved, applying the substitution to a node's variable gives its
type; the captions at the end read them out one node at a time.

This is the real algorithm at the heart of type checkers for languages with inferred
types. The language here is a toy with numbers, booleans, `+`, `if`, one-argument functions
and application, and the four expressions were written for this page. They arrive already
parsed into a tree; there is no parser on screen.

## Why it works

A substitution **solves** an equation if replacing the variables makes both sides the same
text. Each step of unification keeps exactly the same set of solutions: binding a variable
is forced, because the equation says they are equal; splitting two function types loses
nothing, because two arrows are equal only if their parts are. So if the process ends
without an error, the substitution it built is a solution, and it is the **most general**
one, since it never chose anything the equations did not force.

- **well-typed**: `(fun x. x + 1) 2`. Eight equations come from the tree. Equation 3 says
  `t4 = int` where `t4` is already `t2`, so the parameter becomes `int`. Equation 8,
  `t1 = t6 -> t0`, meets `t1 := t2 -> t3` and splits into two more. The last one, `t3 = t0`,
  gives the whole expression type `int`.
- **mismatch**: `(fun f. f 1) 2`. The body uses `f` as a function, so `t2 := t5 -> t3`. The
  argument `2` is an `int`. Equation 7 asks for the parameter and the argument to agree:
  `t5 -> t3` against `int`. The error is reported at the outer `apply`, which is where the
  two demands met, not at `f 1`, which is where a reader would look.
- **occurs-check**: `fun x. x x`. Applying `x` to itself needs `t1 = t1 -> t2`. Binding it
  would make `t1` a type that contains itself and has no finite text, so the check that a
  variable does not occur in its own solution refuses.
- **chain**: `(fun f. f 3) (fun x. x)`. No single equation mentions `int` and the answer
  together. The 3 makes `t5` an `int`; passing the identity function links `t5` to its
  parameter `t7`, its parameter to its body `t8`, its body to `t3` and `t3` to `t0`. Follow
  the column "from equation" in `substitution` to see the links being made.

## Cost

An expression with `n` parts gives about `n` variables and a small multiple of `n`
equations. Each step follows chains of bindings, which here can be up to `n` long, and the
occurs check walks the other side in full. For ordinary code, where types stay small, that
is quadratic at worst and close to linear in practice. Production implementations keep the
variables in a [union-find](../../hashing/union-find/) structure, which makes following a
chain nearly free. One worst case remains: a type written out in full can be exponentially
larger than the expression that has it, and an implementation as plain as this one walks
all of it. Real compilers share repeated parts of a type instead of copying them.

## Pitfalls

- **Errors appear far from their cause.** The equation that fails is the first one that
  cannot hold in the order the solver takes them, which depends on that order as much as on
  the mistake. **mismatch** shows it. Good error messages are a large part of the work of a
  real type checker.
- **Leaving out the occurs check.** Without it the solver binds `t1 := t1 -> t2`, and the
  first thing that tries to write that type out in full never finishes.
- **One type per parameter.** Inside `fun f. ...`, `f` has a single type. In **chain** the
  identity function is used once, at `int`, and comes out as `int -> int`. Using the same
  parameter at two different types fails here. Languages with inferred types get round this
  for `let`-bound names by generalising their types, which this page does not show.
- **Unsolved variables at the end are not errors.** `fun x. x` alone ends as `t1 -> t1`:
  any type will do. That is where generic functions come from.
- **These expressions are illustrations.** Real languages add records, subtyping,
  overloading and annotations, and most of them break the simple picture of equations
  solved in any order.

## In practice

Unification is the engine of the Hindley-Milner type system used by the ML family of
languages, and restricted forms of it work out the type arguments of generic calls in most
typed languages. Outside compilers the same algorithm drives
logic programming, where it matches goals against rules, and theorem provers. Editors run
it on every keystroke to show types on hover, and tools that write code check their output
with it before running anything. It pairs naturally with
[dataflow analysis](../../developer-tools/dataflow-analysis/): types say what kind of value a name can hold,
dataflow says which assignment it came from.
