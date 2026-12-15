## The idea

Model providers put a **rate limit** on every account: so many requests, or so many tokens,
per window of time. A call over the limit is rejected at once with an error that means "try
again later". An agent that fans out into parallel workers hits the limit easily, because all
of the workers start calling at the same moment. What each client does after a rejection
decides whether the pile-up clears or keeps coming back. Teams often put that decision in one
place, an **AI gateway**: a proxy that every model call passes through on its way out.

Four retry rules are compared. **Retry at once** tries again in the next step. **Fixed
delay** waits the same number of steps every time. **Exponential backoff** doubles the wait
after each rejection in a row, up to a limit. **Backoff with jitter** uses the same doubling
window but waits a random number of steps inside it.

The `calls` table has a row per client and a column per time step. A cell shows the attempt
number of a call made in that step, green if it was served and grey if it was rejected. The
`load` chart draws the number of calls in each step against the capacity. Nothing here talks
to a real service. The service is a stand-in that serves the first two callers in every step
and rejects the rest, and the clients are rows in a table; the retry rules and the arithmetic
of the wait are the real mechanism. The four inputs share one workload: eight clients call
at step 0 and four more arrive over the next few steps.

## Why it works

A rejection tells a client that the service is busy, but not for how long. Doubling the wait
is a search for the right pace: a client that keeps being rejected slows down quickly, and one
that gets through goes back to the start. That alone is not enough, as the third input shows:
clients that were rejected together wait the same time and come back together. Jitter breaks
the tie by spreading them over the window, so each step sees a few of them.

- **retry-at-once**: everyone rejected returns in the next step. The queue drains at two per
  step and is empty by step 5, the fastest of the four, but 17 calls were rejected along the
  way. Here a rejection is free. On a real service every one of them is load.
- **fixed-delay**: the crowd returns every 3 steps as one block. The chart shows spikes of 7,
  5 and 3 with nearly idle steps in between. Served by step 12, 15 rejected.
- **thundering-herd**: exponential backoff without jitter. The six clients rejected at
  step 0 all wait 2, then 4, then 8: they arrive together at steps 2, 6 and 14 and only two
  get through each time. Fewer wasted calls (12), but the last two clients wait until step
  14 while the service sits idle for seven steps in a row.
- **backoff-with-jitter**: the same windows, a random wait inside each. The load is spread
  out, everyone is served by step 6, and only 9 calls are rejected: nearly as fast as
  retrying at once, with about half the waste.

## Cost

Computing a wait is O(1): a shift, a comparison with the cap and one random number. The
simulation is O(clients × steps). The costs that matter are time and wasted calls, and the
four runs show that the two pull against each other until randomness is added.

## Pitfalls

- **This service is kinder than a real one.** The stand-in forgets a rejected call at once.
  Real limiters often count rejected calls against the window, and some lengthen the penalty,
  so retrying at once can be far worse than it looks here.
- **Backoff without a cap** grows without bound. A few rejections in a row would have a
  client waiting minutes. The `limit` input is the cap.
- **Backoff without a retry budget** never gives up. Give each call a maximum number of
  attempts or a deadline, and report the failure when it runs out.
- **Read the server's hint.** A rejection often says how long to wait. That number beats any
  guess.
- **Only retry what is safe to repeat.** A rejected call was not processed. A call that timed
  out may have been, and repeating it can do the work twice.
- **Retries stack.** If a library, the agent loop and a proxy each retry three times, one
  failure becomes 27 calls.

## In practice

Ethernet used random exponential backoff to settle collisions on a shared cable, and TCP uses
exponential backoff for its retransmission timer. Client libraries for web APIs ship with
capped exponential backoff and jitter as the default. For agents this logic usually lives
in the AI gateway between a team's agents and its model providers: it holds the keys, tracks
each provider's limit, queues or retries calls, and can send a call to another provider when
one is saturated, so individual agents do not each reinvent it.
