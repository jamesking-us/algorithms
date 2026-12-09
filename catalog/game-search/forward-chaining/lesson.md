## The idea

A knowledge base of Horn clauses holds two kinds of statements: facts, such as "A is true",
and rules of the form "if P1 and P2 and … then Q". The question is whether a goal follows.
There are two natural ways to find out.

**Forward chaining** starts from the facts. It keeps an agenda of symbols known to be true
and not yet used. Taking one off the agenda, it tells every rule with that symbol among its
premises that one more premise is known. A rule whose premises are all known fires: its
conclusion becomes known and joins the agenda. This continues until the goal comes off the
agenda or the agenda is empty.

**Backward chaining** starts from the goal. A symbol holds if it is a fact, or if some rule
concludes it and every premise of that rule holds, which is the same question asked again
for each premise. It is a depth-first search over rules, and it looks only at rules that
could matter for the goal.

On screen the knowledge base is an AND-OR graph. Each symbol is a node, and each rule is a
node `r1`, `r2`, … with an arrow from every premise into it and an arrow from it to its
conclusion. The goal is marked as the target. In forward chaining, each rule node shows how
many of its premises are still unknown; the queue `agenda` holds the symbols waiting to be
used, which are marked as the frontier, and a symbol is marked done once used. A rule that
fires is marked done together with its arrow to the conclusion. In backward chaining, the
stack `goals` and the call stack hold the symbols being proved, innermost on top. The symbol
being worked on is highlighted, a rule being tried is marked as the frontier, and rules and
symbols that fail are marked as rejected. When the goal is reached, the rules that derived it
are marked all the way back to the facts.

## Why it works

Forward chaining is sound because a rule only fires when all its premises have been derived,
and complete for Horn clauses because every symbol that follows is reached by some chain of
firing rules, each of which eventually fires once its premises are on the agenda. The counts
are what make it efficient: each premise is counted down once, instead of every rule being
rechecked whenever something new is learned.

**Forward from facts A and B** uses five rules. A and B are taken off the agenda first; B
completes `A ∧ B ⇒ L`, so L is derived. L completes `B ∧ L ⇒ M`, then L and M complete
`L ∧ M ⇒ P`, and P completes `P ⇒ Q`. P also completes `A ∧ P ⇒ L`, which derives L a second
time: forward chaining derives everything that follows, relevant or not. L is already known,
so the second copy changes nothing. Q comes off the agenda and the proof is marked.

**Backward from Q** works on the same rules. To prove Q it needs P; for P it needs L and M;
the first rule for L is `A ∧ P ⇒ L`, and P is already being proved further up. Using it would
mean proving P from L and L from P, so that branch fails and the rule is rejected. The second
rule for L, `A ∧ B ⇒ L`, holds from the facts. M then follows from B and L, P from L and M,
and Q from P.

## Cost

Forward chaining with premise counts runs in time linear in the size of the knowledge base:
every symbol enters the agenda at most once per rule that concludes it, and every premise is
counted down once. It may, however, derive many symbols that have nothing to do with the goal.
Backward chaining touches only rules connected to the goal, which can be far fewer, but
without remembering results it may prove the same subgoal many times over, once for each
rule that needs it; its worst case is exponential. Remembering which symbols have been proved
or have failed (memoisation) brings it back to linear time.

## Pitfalls

- **Loops in backward chaining.** In **Backward from Q** the rule `A ∧ P ⇒ L` would send the
  search from P to L and back to P forever. Keeping the symbols currently being proved and
  failing on a repeat is what stops it. The failure is only for this branch: P may still be
  proved by another rule.
- **Failure is not falsehood.** **Forward chaining runs out of rules before the goal**: from
  fever and cough it derives flu and then rest, and the agenda empties without `isolate`.
  **Backward chaining finds no rule that holds**: isolate needs measles, measles needs fever
  and rash, and rash is neither a fact nor the conclusion of any rule. Both report only that
  the goal does not follow from what is known. Treating that as "false" is the closed-world
  assumption, which is right for a complete database and wrong for an incomplete one.
- **Only Horn clauses.** A rule with an OR in its conclusion ("then flu or measles") cannot
  be fired, because it does not say which conclusion to add. Such knowledge bases need full
  resolution or a SAT solver.
- **Derived twice.** A symbol can be pushed onto the agenda by several rules, as L is in
  **Forward from facts A and B**. The second copy must be skipped when it comes off the
  agenda, or the counts of its rules are decremented twice and rules fire too early.

## In practice

Forward chaining drives production-rule systems and business rule engines (the Rete
algorithm, used in Drools and CLIPS, is an indexed version of it), and it is how Datalog
engines compute everything that follows from a database. Backward chaining is the execution
model of Prolog, and it is used in expert systems that ask the user only for the facts a
particular question needs. Build systems such as Make work backwards from the target to the
files it depends on.
