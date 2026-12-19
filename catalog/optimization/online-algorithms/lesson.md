## The idea

An **online algorithm** must act on each piece of input as it arrives, without knowing what comes next,
and cannot take its decisions back. It is judged against the best decision that could have been made
in hindsight, with the whole input known: its **competitive ratio** is the worst, over all inputs, of
its cost divided by that hindsight optimum. Three classic problems show the idea.

**Ski rental.** Skis cost 10 to buy or 1 a day to rent, and the season may end any day. The rule on
screen rents until one more day of rent would bring the total to the price, and then buys. The `cost`
chart shows what the rule has paid so far next to the best that could have been done knowing the
season's length (rent every day if it is short, buy on day 1 if it is long). The `ratio` chart then
tries every season length from 1 to 30 days, on a logarithmic scale, against two other rules: buy on
day 1, and always rent.

**The secretary problem.** Twenty candidates, scored 1 to 20 and shuffled by the shared random
generator, are interviewed one at a time, and each must be hired or turned away on the spot. The rule
watches the first n / e candidates (7 of 20, the `watched` range) without hiring, notes the best of them,
and then hires the first candidate who beats that. The `chance of hiring the best` chart repeats the game
400 times for every possible number watched, from 0 to 19, and plots how often the very best candidate
was hired.

**Paging.** A cache holds 3 pages, the requests arrive one by one along the `requests` text, and on a
miss (a **fault**) some page must be evicted. The `frames` table runs two policies side by side: **LRU**
evicts the page used longest ago, and **Belady** evicts the page that will be needed furthest in the
future. Belady is not online: it reads the rest of the request list, which is exactly what an online
policy cannot do, and it is optimal. The last page each policy loaded is marked, and the `faults` chart
counts the misses.

Everything here is the real algorithm. The only stand-ins are the inputs: the candidates' scores are a
random permutation and the requests are short strings of letters, where a real cache would see memory
addresses or keys.

## Why it works

**Ski rental.** If the season ends before the rule buys, the rule paid exactly the rent, which is also
the best in hindsight. If it lasts long enough for the rule to buy, the rule pays 9 days of rent plus
10 for the skis, 19, while the best in hindsight is 10. So the rule never pays more than 19/10 = 1.9
times the best, under 2: it is **2-competitive**, and no deterministic rule does better. **Ski rental:
the season ends on the day the skis are bought** is the worst case: the rule buys on day 10 and the
season ends that day. On the `ratio` chart the rule's line peaks at 1.9 and stays there, while buying
at once costs 10 times the best for a one-day season, and always renting grows without limit.

**Secretary.** If r candidates are watched, the best candidate is hired when it comes after position r
and the best of those before it was among the watched ones. Summing over the positions of the best
gives a chance of about (r / n) ln(n / r), which is largest at r = n / e, where it is 1/e, about 0.37. In
**The secretary problem: watch n/e, then take the first better one** the rule watches 7, the best of
them scores 19, and the first candidate after them to beat it, at position 13, is the 20 itself. The
Monte Carlo chart is a broad hump that stays near the 1/e line from about 3 to 10 watched; watching 6
did best here, winning 164 times in 400, and the hump's flat top is why the exact choice matters little. The guarantee does not depend on the scores, only on their order being random.

**Paging.** Belady is optimal because evicting the page needed latest postpones the next fault as long
as possible; an exchange argument turns any other choice into this one without adding faults. Sleator
and Tarjan showed that LRU, with k frames, faults at most k times as often as Belady (plus a constant),
and that no deterministic online policy can promise better than k. In **Paging against an adversary:
LRU faults on every request** the requests are built by watching LRU and always asking for the one page
of 4 it does not hold, so LRU misses all 18 times, while Belady, which sees the list in advance, misses
8 times. In **Paging with locality: LRU stays close to Belady** the requests keep returning to A and B,
the recently used pages, and LRU faults 9 times against Belady's 8.

## Cost

Each problem is cheap per step: the ski rule is one comparison a day; the secretary rule one comparison
per candidate; LRU an update to a recency order per request, O(1) with a hash map and a linked list.
Belady needs the future: scanning ahead for each page in a frame, as here, is O(k · n) per fault,
and with precomputed next-use positions and a heap it is O(log k). The secretary chart costs
n × trials simulated games, run untraced.

## Pitfalls

- **Competitive ratio is worst case.** A 2-competitive rule can be far better than 2 on most inputs,
  and the adversarial paging input is built to be as bad as possible for LRU. On ordinary request
  streams with locality LRU is usually close to optimal, as the second paging input shows.
- **Belady is a yardstick, not a policy.** It needs the future, so it can only be run offline, to
  measure how far an online policy is from the best.
- **Randomness changes the bounds.** A randomised ski rule achieves e / (e − 1), about 1.58, against an
  adversary who does not see its coin flips, and randomised paging (the marking algorithm) achieves
  O(log k). The bounds on screen are for deterministic rules.
- **The secretary rule needs a random order.** If an adversary chooses the order, no rule hires the best
  with any constant probability. It also maximises only the chance of the very best; a rule for a good
  expected score looks different.
- **Small n.** With 20 candidates the best number to watch is near 7, and 400 trials per point are
  noisy, so the chart's peak can land a step or two away from n / e.

## In practice

Ski rental is the model for every rent-or-buy choice: how long to spin on a lock before blocking, when to
spin down a disk, how long to keep a connection or a cloud machine idle before releasing it. Secretary
rules appear in auctions and in stopping rules for search. Paging is the heart of every cache; real
systems use LRU or approximations of it such as the clock algorithm, and adaptive schemes such as ARC.
See **Page replacement (FIFO, LRU, optimal)**, **Clock page replacement**, **Adaptive replacement cache**
and **LRU cache** for the caches, and **Reservoir sampling**, another algorithm that must decide on each
item as it streams past.
