## The idea

A server that runs a language model does not serve one request at a time. The hardware
can run the model on several texts in one step for little more than the price of one, so
the server keeps a **batch** of requests and, at every step, writes one token for each of
them. The batch has a fixed number of **slots**. The question is what to do when a request
in the batch finishes while others are still writing.

- **Static batching.** Fill the slots from the queue, run until *every* request of the
  batch has finished, then fill them again. A slot whose request ended early stays empty
  until the longest request of the batch is done.
- **Continuous batching.** At every step, give each free slot to the next request in the
  queue. Requests join and leave the batch independently.

Requests differ a lot in how many tokens they write, and nobody knows the number in
advance. That is what makes the difference large.

What is real and what is a stand-in: nothing is generated here. A request is two numbers
from the input, the step at which it arrives and the number of tokens it will write. Time
is counted in steps, and every step is taken to cost the same. The two admission rules and
the queue are the real mechanism. The latencies are exact for these made-up requests and
only illustrate what a real server would measure.

On screen the *requests* table lists each request's arrival and length and, once it has
finished, its latency under each policy: the number of steps from its arrival to its last
token. The *static* and *continuous* tables are timelines: one row per slot, one column
per step, and the number in a cell is the request that wrote a token there. The last token
of a request is marked, and so is every slot that sits idle while a request waits. The
*waiting* queue holds the requests that have arrived and not started.

## Why it works

In **Short and long requests together: static batching idles behind the long one** three
requests start at step 0 and write 2, 8 and 3 tokens. Under static batching, request 1 is
done after two steps and request 3 after three, but request 2 runs for eight. Slots 1 and
3 stay empty until step 8 while five more requests arrive and wait. The timeline shows
13 marked cells: slot-steps in which a slot was free and somebody was waiting. Everything
is finished at step 15 and the mean latency is 7.9 steps.

The *continuous* timeline of the same input has no marked cell. Request 4 takes slot 1 at
step 2, the step after request 1 left it; request 5 takes slot 3 at step 3. Everything is
finished at step 10 and the mean latency is 4.5 steps. Request 2 takes eight steps either
way: the policy cannot make a long request shorter, it stops the long request from holding
up the others.

Continuous batching is never worse for any request: a request starts as soon as it has
reached the front of the queue and a slot is free, and a first-come, first-served server
with the same slots cannot start it earlier. Static batching adds a second condition, that the whole batch be over,
and that condition is the only source of the idle cells.

**Equal lengths, all at once: the two policies do the same** is the case in which static
batching loses nothing: six requests of four tokens arrive together, every batch ends for
all its members in the same step, and the two timelines are identical. This is the
situation static batching was designed for, such as scoring a fixed set of texts of
similar length.

**Requests trickle in: a static batch of one keeps the others waiting** shows a second
weakness. One request arrives per step. Static batching starts a batch as soon as it can,
with the single request that is there, and the two free slots cannot be used by the
requests that arrive one, two and three steps later. Mean latency is 8.3 steps against
6.0. Waiting to fill a static batch before starting would trade this for a different
delay.

## Cost

| Measure | Static | Continuous |
|---|---|---|
| Steps to finish everything | sum over batches of the longest request in each | about total tokens / slots when the queue is never empty |
| Slot-steps wasted in a batch | sum over its requests of (longest − own length) | none while a request waits |
| Latency of a request | wait for the batch before it to end, then its own length | wait for a free slot, then its own length |
| Scheduling work per step | none inside a batch | O(slots) |
| Memory | the batch, and the queue | the same |

The cost of one step is taken as constant here. In a real server a step over a fuller
batch is somewhat slower, which is the price of the higher throughput.

## Pitfalls

- **Counted in steps, not seconds.** Every step costs the same here. Really, a step's time
  depends on how many slots are busy and how long their texts are, so the numbers are
  illustrative.
- **Joining is not free.** A request that joins must first have its prompt processed,
  which is more work than one token. Servers budget for this, often by tokens rather than
  by slots; here a request simply starts writing in the step it is admitted.
- **Memory is the real limit.** Each running request holds a key-value cache that grows
  with its text. The number of slots is a stand-in for that memory budget, and a real
  server may have to refuse or pause a request because the batch's caches are full.
- **First come, first served is not the only order.** Both policies here admit in arrival
  order. A long request at the front can still delay short ones behind it when all slots
  are busy; servers add priorities or limits per user.
- **Throughput and latency pull apart.** More slots finish more tokens per second and make
  every step slower for everyone in the batch.
- **Static batching is not wrong everywhere.** For offline work on inputs of similar
  length it wastes nothing and is simpler, as the equal-lengths input shows.

## In practice

Continuous batching (also called dynamic or rolling batching, or iteration-level
scheduling) is the default in current inference servers for language models. It is the
reason a hosted model can serve many users at once at a reasonable cost, and it explains
some things users notice: the speed of a response varies with how busy the server is, and
a response streams token by token because the server is advancing many requests one step
at a time. It is combined with the key-value cache, which makes each step cheap, and with
admission limits that keep the batch within memory.
