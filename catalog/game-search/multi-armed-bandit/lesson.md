## The idea

A row of slot machines, the "arms", each pays 1 with its own fixed probability and 0
otherwise. The player does not know the probabilities, has a fixed number of pulls, and wants
to win as often as possible. Every pull serves two purposes that pull against each other:
*exploiting* the arm that has paid best so far, and *exploring* the others, whose estimates
are still uncertain and one of which might be better. A bandit strategy is a rule for
striking that balance.

Two strategies are shown. **Epsilon-greedy** pulls the arm with the best estimate, except
that with probability `ε` it pulls an arm chosen at random. **UCB1** ("upper confidence
bound") first pulls every arm once and from then on pulls the arm with the highest

`estimate + √(2 ln n / pulls of this arm)`

where `n` is the number of pulls so far. The added term is a bonus for uncertainty: it is
large for an arm that has been tried rarely and shrinks as the arm is tried.

On screen, the table `arms` has one row per arm with its true rate (shown for reference, not
known to the player), how often it has been pulled, how often it has paid, and the estimate,
which is wins divided by pulls. For UCB1 there is a fifth column, `bound`, the estimate plus
the bonus. The estimate of the arm being pulled is highlighted. The first 12 pulls are shown
one at a time; after that the table is brought up to date after 25, 50, 100 and 200 pulls and
at the end. The chart shows the regret, plotted every ten pulls: the expected winnings lost by
not always pulling the best arm, which is the best rate minus the rate of the arm pulled,
added up over the pulls.

## Why it works

UCB1 follows the principle of optimism in the face of uncertainty. The bound is a value the
arm's true rate is unlikely to exceed, given what has been seen. Pulling the arm with the
highest bound works out well either way: if the arm is good, the pull earns a lot; if it is
not, the pull brings its estimate down and its bonus with it, and the arm will not be chosen
for a while. A poor arm is pulled only until its bound falls below the best arm's estimate,
which takes a number of pulls proportional to `ln n` divided by the square of its gap from
the best arm. Since `ln n` keeps growing, no arm is abandoned for good. This gives regret that
grows only logarithmically with the number of pulls, and no strategy can do better than that
by more than a constant factor.

In **UCB1 on the same four arms**, the arms pay with probabilities 0.3, 0.5, 0.7 and 0.4.
After 400 pulls the bounds of all four arms are within 0.01 of each other, about 0.92: the
bonus has made up for each poorer arm's lower estimate, and that equality is what the rule is
steering towards. The best arm, C, has 264 pulls; A, the worst, has 34.

Epsilon-greedy explores without regard to what it already knows: the random pull is as
likely to go to an arm that is clearly bad as to one that is uncertain. Its regret therefore
grows by a fixed amount per pull for as long as `ε` stays fixed, here about
0.1 × (0.4 + 0.2 + 0 + 0.3) / 4 ≈ 0.02 per pull.

## Cost

Choosing an arm takes `O(k)` time for `k` arms, and the memory is two counters per arm. The
interesting cost is the regret. In **Epsilon-greedy, exploring one pull in ten**, C gets 352
of the 400 pulls and the regret is 15.5. UCB1 on the same arms loses 38.5. Over a few hundred
pulls the coin-flipping strategy wins: UCB1's bonus with the constant 2 is cautious, and it
keeps checking B and D, which are not far behind. The shapes of the two curves tell the
longer story. Between pulls 300 and 400 epsilon-greedy's regret rises by 1.2 and UCB1's by
4.6, but UCB1's increase per pull keeps shrinking as `ln n / n`, while epsilon-greedy's
settles at a constant, so with enough pulls UCB1 overtakes it. Which one is better depends on
the horizon.

## Pitfalls

- **Never exploring.** **Never exploring** is epsilon-greedy with `ε = 0`. All estimates
  start at 0, so the first arm, A, is pulled first. It pays now and then, its estimate rises
  above 0, and every other arm's estimate stays at 0 because it is never tried. A, the worst
  arm, gets all 400 pulls and the regret line is straight: 0.4 per pull, 160 in total. An
  estimate is only corrected by trying the arm.
- **Arms that are close together.** In **UCB1 on three arms that pay almost the same** the
  rates are 0.45, 0.5 and 0.55. After 400 pulls B, not C, has the most pulls, and C's
  estimate is below B's. Telling apart rates that differ by 0.05 needs on the order of
  `1 / 0.05² = 400` pulls of each. The good news is that mistakes are cheap: the regret is
  only 18.
- **Ties.** Among equal estimates or bounds the first arm is chosen. With `ε = 0` this decides
  which arm gets stuck, as above.
- **Rewards outside 0 to 1.** The bonus `√(2 ln n / pulls)` assumes rewards between 0 and 1.
  For other rewards it must be scaled by their range, or UCB1 explores far too little or far
  too much.
- **A changing world.** Both strategies assume each arm's rate stays fixed. If it drifts, old
  pulls mislead, and estimates need to be computed over a sliding window or with discounting.

## In practice

Bandit algorithms decide which version of a web page, advertisement or recommendation to show,
where every impression is a pull and showing a poor variant has a real cost. Compared with a
fixed A/B test, they shift traffic to the better variant while the test is still running.
Thompson sampling, which pulls each arm with the probability that it is the best given the
data, is often preferred in production because it does as well or better and handles delayed
feedback easily. UCB1 is the basis of the selection rule in Monte Carlo tree search (UCT),
where every node of the game tree treats its moves as the arms of a bandit.
