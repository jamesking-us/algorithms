## The idea

Some quantities are hard to calculate and easy to sample. A Monte Carlo method answers a
question about areas, averages or odds by trying random cases and counting.

The example here estimates pi. Take a square of side 1 and the quarter circle of radius 1
drawn inside it from one corner. The quarter circle has area `pi / 4` and the square has
area 1. A point chosen at random in the square therefore lands inside the quarter circle
with probability `pi / 4`. Throw many points, count the share that land inside, and
multiply by 4.

The plane shows the square and the arc. Each step draws two random numbers for a point,
tests whether `x² + y² ≤ 1`, and colours the point by the side of the arc it fell on. The
chart follows the estimate after every point, with a level line at the true value of pi.
At the end `points`, `inside` and `estimate` are listed below the stage.

In **Sixty points**, 44 land inside: 4 × 44 / 60 = 2.933.

## Why it works

Every point is an independent trial that succeeds with probability `p = pi / 4`. By the
law of large numbers the share of successes approaches `p` as the trials go on.

The estimate is right on average for any number of points. What shrinks with more points
is its spread. The standard deviation of the estimate is `4 × √(p(1 − p) / n)`, which is
about `1.64 / √n`: 0.21 for 60 points and 0.13 for 160.

The three inputs agree with that.

- **Sixty points** gives 2.933, which is 0.21 away.
- **Sixty points, another seed** gives 3.133, which is 0.008 away. Method and effort are
  the same. Only the luck differs.
- **One hundred and sixty points** uses the first seed again, so its first sixty points
  are the same ones. It ends at 3.25, which is 0.11 away.

Each result lies about where the spread says it should. None deserves more trust than its
spread allows, and that includes the one that happened to come close.

The chart shows the usual course of such a run: wild swings at the start, when a single
point moves the estimate a long way, and then a slow drift towards the line.

## Cost

One pass, two random numbers for each point, and a single counter to remember. The points
are kept here only so that they can be drawn.

The error falls as `1 / √n`. One more correct digit costs a hundred times as many points.
A million points give pi to about three digits. As a way of computing pi this is hopeless:
a good series gets more digits from a few terms.

The strength of the method is that the `1 / √n` rate does not depend on the number of
dimensions. Covering a space with a grid takes a number of points that grows exponentially
with the dimension, and random points do not have that problem.

## Pitfalls

- **Reading too much into one run.** More points make a close result more likely, not
  certain. Here 160 points ended further from pi than the lucky 60. Always report the
  spread with the estimate.
- **The same seed gives the same answer.** That is right for tests. It is not a second
  opinion. To see the spread, run again with different seeds.
- **A weak generator.** The method assumes that the coordinates are independent. With a
  poor generator consecutive numbers are related, the points fall into patterns, and the
  estimate is biased however many points are thrown.
- **Rare events.** If the region of interest is tiny, almost no point lands in it, and the
  relative error is enormous. Importance sampling aims the points where they matter and
  corrects for it afterwards.

## In practice

Monte Carlo methods compute integrals over many variables where nothing else is feasible.
Renderers trace random light paths to compute how a scene is lit. Banks price options by
simulating many possible futures. Physicists simulate particles, statisticians sample from
distributions they cannot write down, and game programs judge a position by playing random
games from it.

Much of the craft lies in reducing the spread without adding points: stratifying the
samples, weighting them, or using sequences that cover the space more evenly than random
points do.
