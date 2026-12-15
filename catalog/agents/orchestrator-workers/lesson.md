## The idea

Everything an agent reads stays in its context: every file, every search result, every dead end.
On a large task the context fills with material that was needed for a minute and is carried for
the rest of the run, and a context has a fixed size, the context window.

The **orchestrator-workers** pattern is one answer. A lead agent, the **orchestrator**, does not do
the reading itself. It splits the task and hands each piece to a **worker agent** (**delegation**).
A worker is a **subagent**: a separate agent started by the lead, with a context of its own that
begins empty apart from its instructions and the lead's brief. The worker reads whatever its
subtask needs and sends back a short summary. The reading stays in the worker's context and is
thrown away with it; only the summary enters the lead's. That separation is **context isolation**,
and several agents arranged this way are a small **multi-agent system**.

On screen the **team** graph shows the `lead` above its workers. An edge is labelled with what last
crossed it and its size: `brief 8` on the way down, `summary 12` on the way back. The **context**
table holds the number of tokens in each agent's context, and its last row is a `solo agent` given
the same task with no workers, which must read every document itself. A cell turns **Over the
window** when its context outgrows `context window`.

What is real and what is not: nothing on screen is a model. The plan, the size of every brief,
document and summary, and the window of 200 tokens come from the input, and the arithmetic of
whose context grows by how much is the real mechanism. A token is one whitespace-separated word.
Whether a real worker would write a summary that short and that good is not something this topic
can show.

## Why it works

The lead's context grows by what it writes and what it is told: the task, a brief per worker, a
summary per worker, the final answer. The size of the documents does not appear in that sum at
all. The solo agent's context grows by the task, every document and the answer.

- **Three workers read 400 tokens between them**: the lead ends at 105 tokens, about half its
  window. Each worker ends between 155 and 170, inside its own window. The solo agent would need
  445 and is over the window long before it finishes. The team can do a task that one agent of the
  same size cannot.
- **Workers that hand back most of what they read**: each worker reads 85 tokens and returns a
  summary of 60. The lead ends at 249 and overflows anyway. Isolation only helps to the degree
  that summaries are much smaller than the reading behind them.
- **One subtask is too big for a single worker's window**: the billing worker is given 210 tokens
  of documents and ends at 240. The lead is fine; the worker is not. A subtask has to fit one
  window, and one that does not must be split further.

## Cost

Compare the last note of each run: the tokens held by the lead and workers together against the
solo agent's. In the three-worker run it is 595 against 445. Delegation costs more in total,
because every worker pays for its instructions and brief, and every summary is written once and
read once more. In **A task with little to read** the team holds 162 tokens where a solo agent
needs 70, and the lead's context (71) is no smaller than the solo agent's: delegation more than
doubled the tokens and bought nothing. What delegation buys is that no single context holds
everything, plus elapsed time when workers run side by side. It is worth its overhead when the
reading is large compared with the conclusions drawn from it.

## Pitfalls

- **Treating the summary as free of loss.** Here a summary is only a number of tokens. A real
  worker decides what to leave out, and the lead cannot know what it was not told. Ask workers for
  the specific facts the lead needs and for where they found them.
- **A thin brief.** The worker starts with nothing but the brief. If the brief omits what the lead
  already knows (the goal, what has been ruled out, the form of answer wanted), the worker will
  redo work or answer a different question. Briefs here cost 8 tokens; good ones cost more and are
  worth it.
- **Delegating small tasks.** The overhead is fixed per worker, so small subtasks cost more to
  hand over than to do.
- **Workers that depend on each other.** Workers do not see each other's contexts. Subtasks that
  need to share findings have to go through the lead, which costs lead context, or be merged.
- **Forgetting the workers have windows too.** Isolation moves the reading; it does not shrink it.

## In practice

Research assistants split a question into lines of inquiry, give each to a subagent that searches
and reads, and write the report from their summaries. Coding agents send a subagent to explore an
unfamiliar part of a codebase and report the few files that matter, keeping the search out of the
main conversation. A common refinement is to give workers a smaller, cheaper model than the lead.
The sizes in these inputs are tiny and illustrative; real windows hold hundreds of thousands of
tokens, and the same arithmetic applies.
