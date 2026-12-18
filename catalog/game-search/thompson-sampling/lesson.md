## The idea

A site has two or three versions of a page and wants to know which one makes the most
visitors sign up. The classic A/B test shows each version to the same number of people and
compares at the end. Every visitor sent to a worse version during the test is a sign-up
lost. **Thompson sampling** runs the same experiment but moves the traffic as it learns.

For each variant it keeps a **belief**: not one estimate of the success rate but a whole
distribution over what the rate might be. Before any visitor every rate from 0 to 1 is
equally plausible. After `w` sign-ups and `l` visitors who left, the belief is the
Beta(w + 1, l + 1) distribution: a hump near `w / (w + l)` that narrows as visitors arrive.
The plane `beliefs` draws one curve per variant over the success rate, each scaled so that
its peak is at the same height.

For every visitor the rule is:

1. Draw one random rate from each variant's belief. These are the diamonds along the bottom.
2. Show the visitor the variant whose draw is highest; its diamond is highlighted.
3. See whether the visitor signs up, and update that one variant's belief.

A variant with a wide curve sometimes draws a high number and gets tried. A variant whose
curve sits clearly to the left almost never draws the highest number and is left alone.
That is all the exploring there is, and it switches itself off as the curves separate.

The bars `traffic` count the visitors each variant has had. The dots along the top mark the
true rates, which the algorithm never sees. The chart `regret` shows the sign-ups lost, in
expectation, against sending everyone to the best variant, with the same quantity for an
even split beside it. The first 5 visitors are shown one at a time, then every 20th.

The algorithm is real and complete. The visitors are simulated: each signs up with the fixed
probability given in the input, and those rates were made up for the illustration.

## Why it works

The chance that a variant's draw is the highest is exactly the chance, under the current
beliefs, that this variant is the best. So traffic is split in proportion to how likely each
variant is to be the winner. Early on that is close to even. As evidence comes in, the split
follows it without any threshold or schedule having to be set.

In **clear-winner** the true rates are 10%, 30% and 15%. After 100 visitors B has had 79 of
them. At the end B has 263 of 300, A 18 and C 19: the two losers were given just enough
traffic to push their curves to the left of B's. The regret is 6.5 sign-ups; an even split
would have lost 35.0. **even-split** is that even split on the same three variants, for
comparison: every curve becomes narrow, including the two nobody needed to know precisely.

**near-equal** has rates of 20% and 24%, and it goes badly. A happens to convert 23 of its
first 66 visitors, B only 7 of 34. Thompson sampling believes what it has seen and sends A
most of the traffic: 226 of the first 300 visitors. It turns only in the last hundred. B
converts well on the visitors it still gets, its curve moves right past A's, and B is shown
to 76 of the last 100. Over the whole run B was shown to 38% and the regret is 10.0, against
8.0 for an even split. The curves still overlap at the end: 400 visitors
cannot separate rates this close, whatever the strategy.

## Cost

A draw from Beta(w + 1, l + 1) is made here as X / (X + Y), where X is a sum of `w + 1`
exponential waits and Y a sum of `l + 1`. That is simple and exact for whole numbers but
takes time proportional to the visitors so far; libraries use constant-time samplers. Memory
is two counters per variant. Nothing is stored per visitor.

## Pitfalls

- **Short runs can go the wrong way.** **near-equal** did worse than an even split. The
  guarantee is about the long run: regret grows with the logarithm of the number of visitors,
  where an even split grows in proportion to it.
- **The losers stay uncertain.** In **clear-winner** A's rate is known only from 18 visitors.
  If the goal is a precise estimate of every variant, as in a scientific trial, an even
  split is the better design.
- **The rates must hold still.** The belief pools all visitors ever seen. If a variant gets
  better or worse over time, or weekday visitors differ from weekend ones, old evidence
  misleads.
- **Feedback must be prompt.** The method assumes the outcome is known before the next
  choice. With sign-ups that arrive days later, many visitors are assigned on stale beliefs.
- **These visitors are simulated.** Real ones are not independent coin flips.

## In practice

Thompson sampling is a standard choice for online experiments with several variants, for
choosing which headline, recommendation or advert to show, and in adaptive clinical trials.
It is one answer to the [multi-armed bandit](../../game-search/multi-armed-bandit/) problem,
whose lesson shows two others: epsilon-greedy, which explores at a fixed rate, and UCB1,
which adds a computed bonus to each estimate. Thompson sampling needs no such constant; the
width of the belief does the work. The same idea extends past yes/no outcomes by swapping
the Beta belief for whichever distribution fits the data.
