## The idea

A logic program is a list of **clauses**. A fact such as `parent(tom, bob).` states something
outright. A rule such as `grand(X, Y) :- parent(X, Z), parent(Z, Y).` says its head holds
whenever everything in its body does; names starting with a capital letter are variables.
A **query** asks whether something follows, and for which values of its variables.

[Forward chaining](../../game-search/forward-chaining/) starts from the facts and derives
everything it can. Prolog goes the other way, from the query back to the facts, with a
procedure called **SLD resolution**:

1. Keep a list of goals still to prove. Take the first.
2. Find the first clause whose head **unifies** with it: the two can be made identical by
   giving values to variables. Replace the goal by that clause's body, and keep the values.
3. When the list is empty, the query is proved and the values of its variables are an answer.
4. When no clause fits a goal, **backtrack**: undo the most recent choice of clause and try
   the next one. Asking for more answers after a success is the same step.

The table `program` lists the clauses with a number each. A clause lights up when its head
is tried against the goal, and its `used` column counts how often it has resolved one. The
stack `goals` is the list of step 1, with the next goal on top. Taking a goal pops it and
shows it as `goal`, with the values known so far filled in; using a clause pushes that
clause's body in its place. The stack `bindings` is the list of values given to variables so
far. Backing up pops both stacks: the body comes off `goals`, the values come off
`bindings`, and a goal that has run out of clauses is put back for the choice before it.
Each time a clause is used its variables are renamed with the depth of the step (`Z` becomes
`Z1`, `Z2`, ...), so that two uses of one rule do not share variables. The table `answers`
collects the results.

This is a real interpreter, running on screen, for the part of Prolog that needs only
constants and variables. It has no compound terms such as lists, no arithmetic, no negation
and no cut, and its unification is the simple case of the one in
[type inference](../../developer-tools/type-inference/), where terms can nest.

## Why it works

Each step is sound: if a clause's head matches the goal under some values, and its body
holds under those values, then so does the goal. So every answer reached follows from the
program. Depth-first search with backtracking visits every way of choosing clauses, so if
that search ends, no answer has been missed.

In **grandchildren** the query `grand(tom, W)` matches rule 7, leaving
`parent(tom, Z1), parent(Z1, W)`. The first goal matches fact 1, so `Z1 = bob`. The second
goal was written on the stack as `parent(Z1, W)`, before `Z1` was known; when it is taken,
`goal` shows it as `parent(bob, W)`, and it matches fact 3: `W = ann`. The `goals` stack is
now empty, which is what an answer is. Going back for more, the
binding of `W` is popped and fact 4 gives `pat`. When bob's children run out, the search
backs up one more level, pops `Z1 = bob`, tries `Z1 = liz`, and finds `joe`. The order of the
answers is the order of the clauses: nothing sorts them.

**ancestor** adds recursion. `anc(X, Y)` holds if X is a parent of Y, or if X is a parent of
some Z that is an ancestor of Y. Each generation walked down from tom adds one more use of
the recursive rule and one more layer of bindings, and the three answers come out nearest
first.

**no-answer** asks for a grandchild of bob who is also a parent of ann. The branch through
ann dies at once, because ann has no children. The branch through pat finds jim, the second
goal becomes `parent(jim, ann)`, no fact matches it, the search backs all the way out, and
the answer is no. In a finite search, "no" means "not derivable from this program", which is
not the same as "false in the world".

## Cost

The search explores a tree whose depth is the length of a proof and whose branching is the
number of clauses that match a goal: `O(b^d)` attempts in the worst case, with memory only
for the current branch and its bindings. Nothing is remembered between branches, so the same
fact is looked up again and again; `used` shows it in **ancestor**, where each parent fact is
used twice, once through the base rule and once through the recursive one.

Worse, the search need not end. **left-recursion** states the same ancestor relation as
**ancestor**, with the body of the recursive rule the other way round, `anc(X, Z)` first,
and that rule placed first. The first goal `anc(tom, W)` is replaced by `anc(tom, Z1)`, which
is replaced by `anc(tom, Z2)`, and so on: the same question with a fresh variable, for ever,
before any fact is consulted. Underneath, the `goals` stack fills with `parent` goals that
are never reached. Real Prolog runs until memory is exhausted. This
implementation stops at a depth limit set in the input (6 here) and says so; the limit is a
device for the picture, not part of the algorithm. The three answers still follow logically
from that program. The procedure just never reaches them.

## Pitfalls

- **Clause order and goal order are part of the program.** They do not change what follows
  logically, but they decide what the search finds first and whether it terminates. Put the
  base case first and make the recursive call last, as **ancestor** does.
- **Rename before unifying.** Without fresh variables, the second use of a rule would find
  its `X` already bound by the first.
- **Undo exactly.** Backtracking must remove every binding made since the choice being
  undone and no others. The trail makes that a matter of popping to a remembered height.
- **Binding a variable to a variable.** `Y1 = W` is a legitimate binding. Looking up a value
  means following such links to the end.
- **Failure is not falsehood.** Treating "cannot be proved" as "false" (negation as failure)
  is a further assumption, safe only when the program is known to state everything relevant.
- **What this version leaves out.** Constants and variables only: no lists or other compound
  terms, no arithmetic, no negation, no cut. The depth limit is this page's own guard so
  that a runaway search ends; a real Prolog has none and simply runs out of memory.

## In practice

Prolog systems compile clauses to an abstract machine with a stack of choice points and a
trail very like the one shown, and index clauses by their first argument so that most
non-matching clauses are never tried. **Tabling** records the answers to each sub-goal as
they are found, which removes repeated work and makes left-recursive rules terminate.
Datalog, the fragment without compound terms that this page implements, is usually evaluated
bottom-up instead, as in forward chaining, and is the basis of several program-analysis and
access-policy engines. The cut, negation as failure and constraint solving are what real
programs add on top.
