## The idea

A service that usually answers in 20 milliseconds will now and then take 200. The cause is
rarely the request: a queue was long, a garbage collection ran, a neighbour was busy. For
one call the slow case is rare. For an agent that makes a hundred calls to finish a task,
or a page built from a hundred calls, hitting it at least once is the normal case, and
the slowest call sets the pace.

A **hedged request** uses the fact that the next attempt will probably be fast. Send the
request. If no answer has come after a short **hedge delay**, send a second copy, to
another replica where there is one, and take whichever answer arrives first. Setting the
delay at a high percentile of the usual latency, say the 95th, means only about one request
in twenty gets a second copy.

The plane `timeline` shows ten requests, one per row, against time in milliseconds. Each
first copy is a line from 0 to when it would answer. Where a request is still waiting at
the hedge delay, drawn as a vertical line, a second copy starts below it. The diamond is
the answer that is used, labelled with its time. The chart `latency by percentile` is read
off all 300 requests: above each percentile from the 50th to the 100th is the time within
which that share of the requests was answered, once without hedging and once with it. The
slow tail is the climb at the right-hand end. The table `summary` gives the median (p50),
the 95th and 99th percentiles and the number of copies sent, and `extra load` is the added
share of requests.

The hedging rule and the percentile arithmetic are the real mechanism. The service is a
stand-in: every latency is a draw from the shared random generator, fast (8 to 40 ms) 97% of
the time and slow (100 to 200 ms) otherwise, independently for each copy. Nothing is sent
anywhere.

## Why it works

With a second copy sent at time d, the answer arrives at the smaller of the first copy's
latency and d plus the second's. If slowness strikes each copy independently with
probability 3%, both are slow with probability under 0.1%. The slow tail is replaced by
"the delay plus one more fast answer", and the price is one extra request for each one that
was still waiting at the delay.

- **hedge-after-p95**: 95% of single requests answer within 39 ms, so the delay is 39 ms.
  On the timeline, request 36 would have taken 186 ms; its second copy brings the answer at
  52 ms. Over 300 requests the 99th percentile falls from 179 ms to 62 ms, the median stays
  at 23 ms, and 14 second copies are sent: 5% more load.
- **hedge-immediately**: a delay of zero sends two copies of everything. The 99th
  percentile is 36 ms and even the median improves, from 23 to 16 ms, because the faster of
  two draws is taken every time. The load doubles. Most of the tail benefit was already
  bought at 5%.
- **no-hedging**: the service alone. Half the requests answer within 23 ms; one in a
  hundred takes 179 ms or more. The chart is nearly flat up to the 97th percentile, at
  40 ms, and then climbs to 199 ms: that climb is the tail hedging removes.
- **slow-period**: for 60 requests in a row every copy is slow, as in an overload. Each of
  them waits past the delay and sends a second copy that is as slow as the first. Of 72
  second copies, 60 go out in that period; the 99th percentile barely moves, from 197 to
  182 ms, and the struggling service gets 24% more requests overall and twice as many while
  it is slow.

## Cost

The rule itself is O(1) per request: one timer. The cost is load: the share of requests
still unanswered at the delay, which is 100 minus the percentile chosen, plus the work the
losing copy does before it is cancelled or ignored. Finding the percentile by sorting, as
here, is O(n log n); a running service keeps a histogram of recent latencies and reads the
percentile off it.

## Pitfalls

- **The latencies are made up.** The two ranges and the 3% are inputs chosen so that the
  effect is easy to see. Real distributions have longer and messier tails; measure your
  own.
- **Hedging assumes the copies fail independently.** When the whole service is slow, a
  second copy is slow too, and hedging multiplies the load exactly when the service can
  least bear it. Cap the share of requests that may be hedged, and stop hedging when the
  cap is hit. The **Circuit breaker** topic shows the guard that stops calls to a service
  in trouble.
- **The request must be safe to send twice.** Both copies may be carried out. That is fine
  for a read. For anything that changes state, such as a payment, a sent message or a file
  write, the receiver must recognise the second copy as the same request; the
  **Idempotency keys** topic shows how.
- **Cancel the loser.** A copy whose answer will be thrown away still occupies a server.
  Tell it to stop. For calls to a language model the losing copy also costs tokens.
- **Two answers may differ.** Two copies of a database read agree. Two copies of a model
  call need not. Taking the first to arrive is a choice, so make sure either answer is
  acceptable.
- **The delay must track the service.** A fixed delay that was the 95th percentile last
  month may be the median today, and then half the requests are doubled. Recompute it from
  recent first-copy latencies.
- **Hedging hides the slow tail from the caller, not from the service.** Keep measuring the
  latency of first copies, or the underlying problem goes unnoticed.

## In practice

Jeffrey Dean and Luiz André Barroso described hedged requests in "The Tail at Scale"
(2013). They suggested waiting until a request has been outstanding longer than the 95th
percentile of its expected latency, and reported a storage benchmark in which a short hedge
delay cut the 99.9th-percentile latency from 1,800 ms to 74 ms for 2% more requests. They
also described a refinement, tied requests, in which the two copies know of each
other and the first server to start work cancels the other. Remote procedure call
libraries offer hedging as a policy with a delay, a maximum number of copies and a budget.
Agents meet the same problem with tool calls and model calls, where a single stalled call
holds up a whole chain of steps.
