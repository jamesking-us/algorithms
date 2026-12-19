## The idea

"Which functions can end up calling the one that deletes files?" is a question about a
program, but it is easier to ask it of a database. Write down what is known as **facts**:
`calls(main, load)`, `calls(load, parse)`, `deletes(wipe)`. Then say what follows from what
as **rules**:

    reaches(X, Y) :- calls(X, Y)
    reaches(X, Z) :- calls(X, Y), reaches(Y, Z)

Read `:-` as "if" and the comma as "and". Capital letters are variables. The first rule
says a function reaches whatever it calls. The second says: if `X` calls `Y` and `Y`
reaches `Z`, then `X` reaches `Z`. That rule mentions `reaches` on both sides, and this
recursion is what plain database queries lack. Facts plus rules of this shape are a
**Datalog** program, and its meaning is the set of all facts that follow.

**Bottom-up evaluation** computes that set by starting from the given facts and applying
rules until nothing new appears. On screen, the given `calls` facts are the edges of the
graph `functions`, and the derived relation is the table `reaches`: the cell in row `X`,
column `Y` receives the number of the round in which `reaches(X, Y)` was first derived. A
**rule firing** is one way of satisfying a rule's whole body. The table `rule firings`
counts them per round.

Two ways of running the rounds are shown.

- **Naive**: in every round, apply every rule to all facts known so far.
- **Semi-naive**: in every round, only look for firings that use at least one fact derived
  in the round before. Anything else was already found.

When the query is `reaches(X, wipe)`, the answer is read from the finished table and the
matching functions are marked "Answers the query".

The engine is real: it joins relations on shared variables and evaluates both ways. The
call graphs are five to seven invented functions, and the rules arrive already parsed.
Nothing is extracted from actual source code here; in a real tool that extraction is most
of the work.

## Why it works

Rules only add facts. With `n` functions there are at most n² possible `reaches` facts, so
the rounds must stop, and they stop exactly when the set is closed under the rules. That
set is the smallest one containing the given facts and closed under the rules, the **least
model**. A cycle in the data does no harm, because deriving a fact that is already present
changes nothing.

Semi-naive is correct because a firing that uses only old facts was available in an
earlier round and was taken then. So each round may insist that some body atom matches a
*new* fact. To count each combination once, the atoms before the chosen one may use any
fact and the atoms after it only older ones.

- **call-chain**: `main → load → parse → clean → wipe`, naive. Round 1 copies the four
  calls. Each later round extends reachability by one step and also re-derives everything
  before it; a firing whose fact is already in the table just reads the cell. Forty firings
  for ten facts.
- **call-cycle**: `poll` and `handle` call each other. `reaches(poll, poll)` appears, and
  the evaluation still ends after four rounds. `report` is called by `main` but reaches
  nothing, and is not in the answer.
- **naive-against-semi-naive**: the same six functions twice. Naive fires 6, 11, 15, 17
  and 17 times: 66. Semi-naive fires 6, 5, 4, 2 and 0 times: 17, one firing for each way a
  rule's body can be satisfied, and never twice. The second pass marks the same cells in
  the same rounds.
- **two-relations**: a third rule, `risky(X) :- reaches(X, Y), deletes(Y)`, joins a derived
  relation with a given one. Two functions delete. `risky` has one column, so it is shown
  as marks on the nodes: `load` and `tidy` in round 2, `main` in round 3.

## Cost

A rule with `k` variables can fire at most n^k times over `n` constants, so the whole
evaluation is polynomial in the size of the data, with the exponent set by the rules.
Naive evaluation repeats the firings of every earlier round, which multiplies the work by
the number of rounds, as long as the longest chain. Semi-naive does each firing once.
The joins here scan whole relations; real engines index each relation on the columns the
rules join on, and pick a good order for the atoms of each body.

## Pitfalls

- **Every head variable must appear in the body.** Otherwise the rule would derive
  infinitely many facts. The engine rejects such a rule.
- **Negation needs care.** "`X` is safe if it does *not* reach `wipe`" cannot be evaluated
  until `reaches` is complete. Engines sort rules into layers (stratification) and refuse
  programs where a relation depends on its own negation.
- **How the rule is written changes the work.** `reaches(X, Z) :- reaches(X, Y),
  reaches(Y, Z)` has the same meaning as rule 2 but fires far more often.
- **Bottom-up derives everything.** To answer one question about `wipe`, the table was
  filled for all pairs. Real engines rewrite the rules to push the query's constants into
  them (the magic-sets transformation), or evaluate top-down with memoisation.
- **The facts are the weak point.** On this page they are typed in by hand for invented
  functions. In a real tool an extractor produces them from source code, and a call through
  a function pointer or a dynamic import that it missed is simply absent, with everything
  that follows from it.

## In practice

Datalog is the language of several static analysis frameworks: points-to analysis for whole
programs is written as a few dozen rules and handed to a Datalog engine, and code
query tools let a security team write "a path from user input to a database call" as a
recursive query over facts extracted from a repository. Outside analysis, the same
evaluation drives access-control policy engines, network reachability checkers, and the
recursive queries (`WITH RECURSIVE`) of SQL, which databases evaluate round by round on
the new rows only, the semi-naive way.
[Forward and backward chaining](../../game-search/forward-chaining/) is the same bottom-up
idea for rules without variables: each rule there is one fixed implication between named
facts. What Datalog adds is relations with variables, so that one rule stands for many
implications and applying it is a join, and the delta trick of semi-naive evaluation,
which matters once joins are the cost.
[Taint tracking](../../developer-tools/taint-tracking/) and
[Dataflow analysis](../../developer-tools/dataflow-analysis/) are analyses that are often
written as Datalog rules.
