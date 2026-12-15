## The idea

Some tasks are too much for one model call to do well but fall naturally into steps: shorten this
note, then summarise it, then turn the summary into a headline, then tag it. **Prompt chaining**
makes each step its own call and feeds the output of one into the next. The order is fixed by the
program, not chosen by the model. That is what makes a chain a **workflow**: the path through the
calls is written in code in advance. In an **agentic workflow**, by contrast, the program states a
goal and the checks that define done, and the model decides the steps (the agent loop is the
simplest case).

Between the steps sit **gates**: checks written in ordinary code that inspect an intermediate
result and stop the chain if it is not fit to pass on.

On screen the **chain** graph runs from `input` through four steps to `output`, and every edge
leaving a step carries its gate: `no the`, `has fri`, `at most 5 words`. An edge turns **Handed
on** when a result travels along it. The **data** text is that result, the value travelling down
the chain; each step replaces it. The **calls** table gets a row per call
made, with the words read (`in`), the words written (`out`) and the gate's verdict, and
`tokens used` adds them up. A token is one whitespace-separated word.

What is real and what is not: the chain, the gates, the early stop and the token count are the
mechanism as a real pipeline has it. The four steps are stand-ins for model calls. `trim` deletes a
fixed word, `summarise` keeps the first few words, `headline` turns to capitals, `tag` appends a
label. A real step would be a prompt, and its output would vary; these are rules so that the same
thing happens on every run and in every language.

## Why it works

A chain trades one hard call for several easy ones. Each prompt has one job, a small input and a
checkable output, and the point of the structure is the checking: because the intermediate results
exist as values in the program, plain code can test them. A gate cannot tell whether a summary is
good, but it can tell that it is empty, too long, or missing something it must contain.

- **Every gate passes**: four calls turn `the van is due fri at noon` into `VAN IS DUE FRI [OPS]`
  for 40 tokens.
- **The summary loses the day**: here `summarise` keeps three words, not four, and produces `van is
  due`. Its gate requires the day to survive (`has fri`) and fails. The step and its outgoing edge
  turn **Stopped at the gate**, the chain ends after 22 tokens, and `headline` and `tag` are never
  called. A wrong intermediate result has been caught at the point where it is cheapest to catch.
- **A gate that only counts words**: the same faulty summary, but its gate checks only `at most 5
  words`. Three words pass. Every later gate passes too, and the chain delivers `VAN IS DUE [OPS]`,
  a tidy headline that no longer says when. A gate catches only what it tests for, and errors
  that pass a gate are carried forward by every later step, each of which trusts its input.

## Cost

A chain of k steps makes k calls one after another, so its latency is the sum of theirs: the price
of the pattern is time. Tokens are read plus written at each step; when steps shrink the text, as
here, later calls are cheap, and when each step also receives the original input the cost per step
grows. A failed gate saves every call after it. The gates themselves cost nothing by comparison:
they are a few lines of code that run in microseconds, which is the reason to prefer them to asking
another model call whether the result looks right.

## Pitfalls

- **Taking the stand-ins for models.** `summarise` here fails the same way every time. A real call
  fails differently on different runs and inputs, which is exactly why a gate that runs every time
  is worth having, and why a gate tested on a few examples can still be too weak.
- **Gates that test form only.** Length and format are easy to check and say little about meaning.
  Where the content matters, check for it: the fields that must be present, the numbers that must
  be carried over unchanged.
- **Errors compound.** If each of five steps is right 90% of the time and nothing is checked, the
  chain is right about 59% of the time (0.9 to the power 5; an illustration, not a measurement).
- **No recovery.** This chain stops at a failed gate. Real ones often retry the step once or twice,
  or send the case to a person; stopping without telling anyone is rarely what is wanted.
- **Chaining what one call can do.** Every step adds latency. Split a task when one call does it
  badly or when there is something worth checking in between, not by habit.

## In practice

Chains are the most common structure in production uses of language models: extract fields then
validate then format, outline then draft then edit, translate then check terminology. They are
preferred to an agent wherever the steps are known in advance, because a fixed path is easier to
test, to cost and to debug. The gates are usually schema validation, length limits, checks that
required items are present, and comparisons against the source. The token counts here are of a toy
text and are illustrative only.
