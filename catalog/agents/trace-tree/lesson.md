## The idea

When an agent takes nine seconds and a surprising number of tokens to answer, the first
question is where they went. **Agent observability** is the practice of recording enough to
answer that. The record of one run is a **trace**, and it is made of **spans**: one span per
unit of work (the whole run, a turn of the loop, a model call, a tool call), each with an
id, the id of its parent, a start time, an end time, and whatever was measured inside it, here
a token count. The spans arrive as a flat list, often out of order and from different
machines. Linking each to its parent rebuilds the tree of what called what. Reading the tree
in time order gives the run's **trajectory**: the model calls and tool calls in the sequence
they happened.

Everything on screen is the real mechanism; the only invented part is the input, a list of
span records written by hand, with times in milliseconds and tokens counted as whole numbers.
No model runs. The algorithm has three steps. First it creates a node per record and attaches
each to its parent, sorting brothers by start time. Then it walks the tree from the leaves up
and fills in the `spans` table: `time` is end minus start, `all tokens` is a span's tokens
plus those of everything under it, and `self time` is the part of a span's time not covered
by any child. Last, it marks the **slowest path**: from the root, keep stepping to the child
with the largest time.

## Why it works

Every span's time already includes its children, so sorting spans by time only tells you that
the root is slowest. Self time removes the double counting. The children's intervals are
merged first, because tools can run at the same moment, and then subtracted from the parent.
Summed over the tree, self times account for every millisecond once.

The slowest path follows the largest child at each level and stops when the span's own time
is larger than any child's. That span is where the time actually went.

- **agent-run**: three turns, 2600 ms, 3570 tokens. In turn 2 the tool calls `read` and
  `tests` overlap by 100 ms; the turn's self time is still 0 because together with the model
  call they cover it completely. The slowest path ends at the first model call, 700 ms.
- **slow-tool**: the run takes 9000 ms, and the model is not why. The path goes `run`,
  `turn 2`, `tests`, `suite`: 6100 ms in one leaf, the test suite itself. All the model calls
  together take 1900 ms.
- **orphan**: the same trace with the record of the `tests` span lost. `build` and `suite`
  name a parent that is not there. They are kept as roots of their own and stay grey, and
  turn 2 now shows 6800 ms of self time that it did not spend: the missing span's time lands
  on its parent.

## Cost

Building the tree is O(n) with a table from id to node, plus sorting each node's children.
The roll-up visits every span once; merging a span's children costs O(c log c) for c
children, here done with a simple insertion sort. Space is O(n). At scale the cost is in
collecting and storing spans, which is why busy systems keep only a sample of traces.

## Pitfalls

- **Lost spans distort their parents.** As **orphan** shows, a missing record does not just
  leave a hole: its time is charged to the span above. Check for orphans before trusting self
  times.
- **Overlapping children.** Subtracting the sum of the children instead of their union gives
  negative self time as soon as two tools run in parallel.
- **Clocks.** Spans from different machines carry different clocks. A child that appears to
  start before its parent is usually clock skew, not time travel.
- **Tokens are not time.** The span with the most tokens is often not the slowest one. Look
  at both columns; cost follows tokens, latency follows time.
- **A trace shows what happened, not why.** It tells you the test suite took six seconds.
  Whether the agent needed to run it is a judgment a trace cannot make.

## In practice

Distributed tracing came from large web services, where one request fans out across many
machines; the span-and-parent model shown here is the one open tracing standards define.
Agent frameworks emit the same structure, with one span per model call and tool call and
attributes for tokens and cost, so the usual viewers (a tree on the left, a timeline of bars
on the right) work unchanged. Stored traces are also the raw material for evals that grade
how an agent reached its answer and not only the answer.
