## The idea

A service that accepts every request a client sends can be flooded by one busy client. A
**rate limiter** puts a ceiling on how fast requests get through. A token bucket has two
numbers: a **capacity**, the most tokens the bucket can hold, and a **rate**, the tokens added
at every tick. A request that finds a token spends it and goes through. A request that finds
the bucket empty is dropped (a real service would answer "429 Too Many Requests", or make the
request wait).

The `bucket` row shows one slot per token the bucket can hold. A full slot is a saved token,
and the slots go grey as requests spend them. At the start of each tick the bucket gains up to
`rate` tokens, never going past the capacity; then that tick's requests arrive. The `ticks`
table has one column per tick: how many requests came, how many were `accepted` (pink) and
`dropped` (grey), and the tokens left. The `over time` chart draws the same three numbers as
lines, so a burst shows up as a spike in `requests` with `accepted` cut off below it.

## Why it works

Tokens arrive at a fixed rate, so over any run of k ticks at most `capacity + k · rate`
requests get through: the saved tokens plus the new ones. Over a long run that is just the
rate. Over a short run the bucket lets through a burst as large as its capacity, but only if
the client was quiet before and saved up for it.

- **steady**: requests come at about the refill rate of 1 a tick. The bucket hovers near full
  and nothing is dropped: 15 of 15 accepted.
- **burst**: the quiet ticks top the bucket of 6 back up. Nine requests arrive at tick 6;
  six are served from the saved tokens and three are dropped. The next tick's single new token covers
  only one of its two requests. 18 accepted, 5 dropped.
- **small-bucket**: the same requests with a capacity of 2. The quiet ticks can only save two
  tokens, so the burst at tick 6 loses 7 of 9, and the burst at tick 13 loses 2 of 4. 12
  accepted, 11 dropped. The capacity is what decides how big a burst is tolerated.
- **overload**: 3 requests every tick against a rate of 2. The bucket of 4 absorbs the excess
  for two ticks, then runs dry, and from there exactly 2 of every 3 requests get through. 30
  accepted, 12 dropped: in the long run the rate wins, whatever the capacity.

## Cost

Each request is O(1): compare the token count with zero and decrement it. The bucket is two
integers, O(1) space; the array of slots here is only a picture of the counter. A real limiter
does not tick at all. It stores the time of the last update, and when a request comes it adds
`rate × elapsed time` tokens (capped at the capacity) before checking, so idle clients cost
nothing.

## Pitfalls

- **Refill before checking.** Forgetting to add the tokens earned since the last request
  starves clients that send rarely.
- **Cap the refill.** Without the capacity, a client that is idle for an hour could then
  send an hour's worth of requests at once.
- **Capacity and rate are different knobs.** The rate sets the long-run average; the capacity
  sets the largest burst. A capacity of 1 turns the bucket into a strict "one per interval"
  limiter that rejects any burst at all.
- **One bucket per client.** A single shared bucket lets one heavy client use up everyone's
  tokens. Limiters usually keep a bucket per user, key or address.
- **Distributed counting.** With several servers, each needs the same view of the bucket, or
  each grants the full rate. Shared counters (for example in Redis) or a split of the rate
  between servers are the usual fixes, and both make the limits approximate.

## In practice

Token buckets limit API calls in cloud services and API gateways (AWS API Gateway documents
its throttling in terms of a rate and a burst), traffic in routers and Linux's `tc` shaper
(its `tbf` queueing discipline is a token bucket filter), and requests in proxies such as
Envoy's local rate limiter. nginx's `limit_req` uses the **leaky bucket**, a close relative
that smooths output to a constant rate and allows bursts only within a queue. Fixed-window
and sliding-window counters are simpler alternatives that limit the requests in each time
window.
