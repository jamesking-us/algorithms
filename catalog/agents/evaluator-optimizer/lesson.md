## The idea

A model's first attempt is often close and rarely right. The **evaluator-optimizer** pattern makes
improvement a loop between two roles: a generator proposes a draft, an evaluator checks it and says
what is wrong, the generator repairs the draft using that feedback, and the two go round until the
evaluator finds nothing to fault or a round limit is reached.

The loop is only as good as its checks. The conditions a finished result must meet are its
**acceptance criteria**; here they are concrete rules such as `no spaces`, `has a digit` and
`length <= 12`. The component that applies them and returns a verdict is a **grader**. When the
checks are automatic and the agent keeps working until they pass, the arrangement is a
**verification loop**, and the pressure those checks put on bad output, pushing it back to be
fixed before it can leave the loop, is **backpressure**. When the generator is asked to criticise
its own draft, with no outside check, the same loop is called **reflection**.

On screen the **draft** text is the thing being improved. The **checks** table has a column for
each rule and gains a row each round, labelled with the draft as it stood, with **Passes** or
**Fails** in each cell the evaluator looked at. The evaluator reports at most two failures a round,
so cells to the right of the second failure stay empty. The final `audit` row checks the finished
draft against every rule.

What is real and what is not: the evaluator is real. It is ordinary code, and its verdicts are
exact. The generator is a stand-in for a model: for each kind of rule it has one fixed repair
(pad with `x`, cut to length, append a digit, capitalise, replace spaces with hyphens), applied
with no regard for any other rule. A real generator would rewrite with all the feedback in view.

## Why it works

Finding a fault is usually easier than avoiding it, and a check that is code is easier still: it
is cheap, exact and the same every time. The loop converts that cheap, reliable signal into
progress, as long as two things hold. The feedback must be specific enough to act on (which rule
failed, not just "wrong"), and repairing one fault must not, on balance, create another.

- **Six rules, two failures reported a round**: `blue sky` fails on spaces and the capital; the
  repairs give `Blue-sky`. Round 2 finds it has no digit and is too short, round 3 that it lacks
  the final `!`, and round 4 passes everything. Each round fixes what was reported and exposes the
  next failures, which the evaluator could not report earlier because of its limit of two.
- **At least 10 characters and at most 8**: no draft can satisfy both. The repair for one pads the
  draft to `Report1xxx`, the repair for the other cuts it to `Report1x`, and the two alternate
  until round 6, the last allowed. Without the round limit this loop would never end.
- **An evaluator that checks two of five criteria**: it looks only at spaces and the capital,
  accepts `Blue-sky` in round 2, and the audit row shows that draft failing the three rules the
  evaluator never looked at. The loop reached "accepted" quickly and the result is wrong.

## Cost

Each round is one evaluation and one repair. With a model as generator, a round costs a full call
that reads the draft and the feedback and writes a new draft, so r rounds cost about r times a
single attempt, one after another. With a model as evaluator too, it is twice that. Reporting
more failures per round reduces the number of rounds but makes each repair harder to get right.
The round limit bounds the worst case; the conflicting input spends all six rounds and produces
nothing usable.

## Pitfalls

- **Taking the stand-in's stubbornness for a model's.** The scripted repair oscillates because it
  sees one rule at a time. A real model sees all the feedback and might notice the contradiction,
  or might not: models do oscillate between fixes, undoing in one round what they did in the last,
  and the remedy is the same, a round limit and a look at why it was hit.
- **An evaluator weaker than the criteria.** The loop optimises for whatever the evaluator checks.
  Anything it does not check is not improved and may get worse. Passing the evaluator means
  passing the evaluator.
- **A model grading its own work.** A model used as evaluator shares the generator's blind spots
  and tends to approve. Prefer checks that are code (tests, type checks, schema validation) and
  use a model as grader for what code cannot judge, with a rubric that is as concrete as possible.
- **Contradictory or impossible criteria.** They cost the full round limit every time. If the
  limit is hit, look at the criteria before raising the limit.
- **Vague feedback.** "Make it better" gives the generator nothing to act on. Report which
  criterion failed and where.

## In practice

The commonest form is a coding agent that runs the tests after each change and reads the failures:
the test suite is the evaluator, and the agent loops until it passes. Compilers, linters and type
checkers serve the same way. Translation and writing pipelines use a second model call with a
rubric as the evaluator. In every case the craft lies in the criteria: explicit, checkable, and
covering what actually matters.
