## The idea

A language model on its own turns text into text. An **AI agent** is a model placed inside a loop
that lets it act: the surrounding program, the **agent harness**, calls the model, and if the reply
asks for a tool (**tool use**), the harness runs the tool, appends the **tool result** to the
conversation, and calls the model again. One pass (a model call and the tool calls it asked for) is
a **turn**. This cycle is the **agent loop**, and it ends at a **stopping condition**: the model
replies with no tool call, which makes that reply the answer, or the harness gives up. The inputs
show both kinds of ending, including a **doom loop**, in which the model repeats one failing step
until it is stopped, and a turn with **parallel tool calls**, where the model asks for several
tools at once.

What is real on screen and what is not: the loop, the tools, the transcript, the token counts and
the two guards are the real mechanism, written as a harness would write them. The model is a
stand-in. The **rules** table is the whole of it: each rule says "after this kind of message,
optionally if the last results contain this word, ask for these calls, or give this answer", and
`$2` means the second word of the last results. `fired` counts the uses of each rule. A real model
chooses its next step by reading everything; this one looks only at the latest results.

The **files** table is the world the tools work on: `search` returns the names of the files that
contain a word (`hits`), `read` returns a file's content (`reads`), `add` sums two numbers. The
**transcript** grows by a row per message, coloured by who wrote it (**User**, **Model**, **Tool
result**), with the message's size in `tokens` and the running total in `context`. A token here is
one whitespace-separated word. The finished transcript, model outputs and tool results in order, is
the run's **trajectory**.

In **A task solved in four turns** the model searches for `apples`, reads the first file found,
adds the two prices from it, and answers. Each step uses the result of the one before: act,
observe, decide again. That alternation is the pattern known as **ReAct**, although the reasoning
half of it is exactly what the stand-in lacks.

## Why it works

The model has no memory between calls. Everything it knows about the task is the transcript it is
handed, so appending each tool result and calling again is what lets step three build on step two.
The loop adds no intelligence. It gives the model a way to find out what it did not know when it
started and a place where what it found is kept.

Termination is the harness's job, not the model's. The natural stop, a reply with no tool call,
depends on the model deciding it is done, and nothing guarantees that it will. So the harness adds
guards that do not depend on the model:

- **A trail longer than the turn limit**: every file points to the next, and the limit of 4 turns
  runs out with the answer two turns away. The loop ends with **Loop stopped** and no answer.
  A turn limit bounds cost with certainty, and sometimes cuts off a run that was making progress.
- **The same failing search again and again**: the search finds nothing, and the rule for "nothing
  found" is to search again. The same call returning the same result cannot lead anywhere new. This
  is the doom loop; the repeat detector compares each turn's calls and results with the turn
  before and stops at the third identical turn, five turns before the turn limit would have.

In **One turn asks for two independent tool calls at once**, the model asks for both files in a
single turn. Neither call needs the other's result, so the harness may run them side by side, and
both results reach the model together: three turns in place of four.

## Cost

Watch `tokens read`. Every model call reads the whole transcript again, so a run of k turns whose
messages are about the same size reads on the order of k^2 tokens, although the transcript itself
grows only linearly: in the four-turn run the calls read 7, 11, 17 and 21 tokens, 56 in all, for a
transcript that ends at 25. That quadratic growth is why long runs are expensive and why turn
limits exist. Parallel calls help twice: fewer round trips, and fewer re-readings of the transcript
(48 tokens read in three turns). The context also has a hard ceiling, the model's context window;
a harness for long tasks must shorten or summarise old messages before reaching it, which this
topic does not show.

## Pitfalls

- **Taking the stand-in for a model.** The rule table never surprises: it asks for well-formed
  calls and answers when its rule says so. A real model may ask for a tool that does not exist,
  pass bad arguments, or stop early with a confident wrong answer. A harness must return errors
  as tool results the model can read (as `no match` is here) and must not trust the final answer
  just because the loop ended normally.
- **No guard but the model.** Without a turn limit or a budget, a model that never stops costs
  money until someone notices.
- **Repeat detection is narrow.** It catches the identical turn. A loop that alternates between two
  failing calls, or varies an argument slightly each time, passes it; only the turn limit stops
  those.
- **Running dependent calls in parallel.** Two calls in one turn are safe to run together only if
  neither changes what the other reads. Reads are; writes to the same file are not.
- **Counting turns, not tokens.** Ten turns over large tool results can cost more than fifty over
  small ones. Budgets are better set in tokens.

## In practice

Every tool-using assistant and coding agent is built around this loop. The harness around it does
far more than is shown here: it assembles the prompt, describes the tools to the model, asks for
permission before risky actions, retries failed model calls, and compacts the transcript when it
nears the window. The lengths, prices and limits in these inputs are illustrative; real transcripts
run to hundreds of thousands of tokens, and real stopping conditions usually combine a turn limit,
a token or money budget, and a check that the stated goal has been met.
