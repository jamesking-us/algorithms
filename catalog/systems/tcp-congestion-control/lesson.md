## The idea

A TCP sender does not know how much the network path can carry: the bottleneck link may be fast or
slow, and other connections share it. If it sends too little, the path sits idle; if it sends too
much, router queues overflow and packets are dropped. **Congestion control** finds the right rate
by probing: send more until something is lost, then back off.

The sender keeps a **congestion window**, cwnd, the number of segments it may have in flight in one
round trip, and a threshold, **ssthresh**:

- **Slow start**: while cwnd < ssthresh, every acknowledged segment adds one segment to cwnd, so the
  window **doubles** every round trip (capped at ssthresh here). Despite its name it grows fast.
- **Congestion avoidance**: once cwnd ≥ ssthresh, the window grows by **one segment per round
  trip**, carefully probing for spare capacity.
- **Three duplicate acknowledgements**: the receiver keeps acknowledging the segment it is missing
  while later segments arrive, so one segment was lost but the path still works. ssthresh becomes
  half the window. TCP **Reno** sets cwnd to the new ssthresh and continues in congestion avoidance
  (fast recovery); the older **Tahoe** goes back to cwnd = 1 and slow start.
- **Timeout**: no acknowledgements at all came back, a sign of heavy congestion. ssthresh becomes
  half the window, cwnd falls to 1, and slow start begins again.

The **window** table has a column per round trip with the cwnd and ssthresh used in it; each cwnd
cell is coloured by what happened in that round trip. The chart **congestion window** plots both
against round trips, and `segments sent` adds up the windows. Here the path overflows whenever more
than its capacity is in flight.

## Why it works

Additive increase, multiplicative decrease (**AIMD**) is what makes connections share a link
fairly. When two connections back off, the larger one loses more, and when they grow, both gain the
same amount, so over repeated cycles their windows converge towards equal shares. Halving on loss
also brings the total back below the capacity at once, so queues drain quickly.

- **No loss**: cwnd goes 1, 2, 4, 8, 16 in four round trips, reaches ssthresh = 16, and then grows
  by one per round trip: 17, 18, ... 25.
- **Reno on a path that holds 20 segments**: slow start overshoots to 32, which overflows. ssthresh
  becomes 16 and cwnd drops straight to 16. From then on the window climbs by one per round trip to
  21, overflows, halves to 10 and climbs again: the TCP **sawtooth**, oscillating between half the
  capacity and just over it. 435 segments in 30 round trips.
- **Tahoe on the same path**: each loss sends cwnd back to 1, and slow start climbs back to the new
  ssthresh before congestion avoidance resumes. The dips are deeper, and the same 30 round trips
  carry only 349 segments. That is why Reno's fast recovery replaced it.
- **A timeout**: in round trip 11, with cwnd at 22, nothing comes back. ssthresh becomes 11 and cwnd
  drops to 1; slow start reaches 8 in three round trips, is capped at 11, and congestion avoidance
  takes over again.

## Cost

Each acknowledgement costs O(1) to process. Slow start reaches a window of w in about log₂ w round
trips. After a loss, Reno needs about w/2 round trips to climb from w/2 back to w, so each sawtooth
cycle lasts O(w) round trips. Averaged over the cycle, the window is about 3/4 of its peak. The well
known consequence is that throughput is roughly 1.22 · MSS / (RTT · √p) for loss rate p: long, fast
paths need very low loss rates to be used fully.

## Pitfalls

- **Slow start is not slow.** It doubles every round trip; the name contrasts it with sending a
  whole receiver window at once, which early TCP did.
- **Overshoot.** Slow start can double past the capacity, as the first loss in **Reno on a path
  that holds 20 segments** shows, causing a burst of losses.
- **Loss is not always congestion.** On wireless links, bit errors drop segments and needlessly
  halve the window.
- **The window is not the only limit.** The sender may not exceed the receiver's advertised window
  either; the actual limit is the smaller of the two.
- **ssthresh is set from cwnd, not from the old ssthresh.** After a loss it is half of what was in
  flight, with a minimum of two segments.

## In practice

Van Jacobson designed slow start and congestion avoidance in 1988 after the Internet suffered a
series of congestion collapses, and Tahoe and Reno were the BSD releases that carried them. NewReno
improved recovery from several losses in one window. Linux has used **CUBIC** by default since
2006: it grows the window as a cubic function of time since the last loss, which fills long, fast
paths much sooner. Google's **BBR** takes a different approach, estimating the bottleneck bandwidth
and round-trip time instead of treating loss as the only signal of congestion.
