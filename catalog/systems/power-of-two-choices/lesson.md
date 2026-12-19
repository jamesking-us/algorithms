## The idea

A load balancer sends each request to one of several servers. The classic model is **balls into
bins**: balls arrive one at a time and each goes into a bin. Three ways to choose a bin run side by side
on the same arrivals, one array of bin loads each:

- **random**: a bin chosen at random. Needs no information at all.
- **two choices**: two different bins chosen at random (the `first` and `second` pointers on the `two
  choices` array), and the ball goes to the less loaded of the two.
- **least loaded**: the emptiest bin of all. Needs every bin's load, for every ball.

The fullest bin of each strategy is marked, and the `fullest bin` chart follows its load as the balls
arrive, against the dashed line of the average load at the end. The randomness comes from a seeded
generator, so every run of an input is the same.

The **stale** inputs model what happens when the loads a balancer sees are out of date, as when many
front ends share load reports that are refreshed only now and then. Here the loads that two choices
and least loaded look at are a snapshot refreshed every few balls (every ball in **fresh**). Balls,
bins and the refresh interval are a model; the effects it shows are the ones the theory predicts, at a
small scale.

## Why it works

With random placement, some bins are unlucky: the fullest bin ends up well above the average, and the
gap grows (slowly) with the number of bins. Asking two bins instead of one changes this dramatically. A
bin becomes very full only if it was the less loaded of two random picks every time it received a ball,
and the chance of that drops off doubly exponentially with its load. The theory says the excess of the
fullest bin over the average falls from about log n / log log n for random placement to about log log n
for two choices, for n balls in n bins: from "grows" to "practically constant". A third choice helps
only a little more.

- **fresh**: 40 balls in 10 bins, average 4. Random reaches 8, two choices 5, least loaded exactly 4.
  Two choices gets most of the benefit of full information from two looks.
- **stale**: the loads are refreshed only every 10 balls. Between refreshes every bin looks as it did,
  so least loaded sends all 10 balls of a batch to the same bin, the one that looked emptiest: it
  reaches 10, worse than random. Two choices still spreads them, because its two random picks differ
  from ball to ball: 6.
- **slightly-stale**: loads 3 balls old are enough to make least loaded (6) worse than two choices (5).
- **few-bins**: 40 balls in 5 bins, average 8. Random reaches 11, while two choices and least loaded
  both reach 8, the average itself.

## Cost

Random placement costs one random number per ball. Two choices costs two random numbers and two load
reads: O(1) per ball, regardless of the number of bins. Least loaded costs O(bins) per ball, or O(log
bins) with a heap, and, more importantly, needs current loads from every server, which in a distributed
system means a message to every server or a shared, contended view.

## Pitfalls

- **Full information goes stale.** Least loaded is optimal only with exact, current loads. With delayed
  loads it herds (**stale**), and in a real system with many balancers acting at once it herds even with
  fresh loads, because they all pick the same bin at the same moment.
- **Two different bins.** Picking the same bin twice wastes the second look; the second draw here skips
  the first bin.
- **Small numbers.** With 10 bins the asymptotic formulas say little; what this topic shows is the
  ordering of the strategies and the herding, not the exact constants. Another seed gives other numbers.
- **Balls are not requests.** Real requests differ in cost and leave again; the model counts arrivals
  only, and a server's queue length or recent latency stands in for "load" in practice.

## In practice

The result is due to Azar, Broder, Karlin and Upfal (1994) and was developed by Mitzenmacher, who also
studied the stale-information case. It is used in load balancers and proxies (pick two backends, send to
the one with fewer active requests), in schedulers that place tasks on machines, and in hashing schemes
that give each key two candidate buckets. Related ideas: **Consistent hashing** and **Rendezvous
hashing** assign keys to servers by hashing alone, with no load information at all, and **Work
stealing** balances after the fact, letting idle workers take tasks from busy ones.
