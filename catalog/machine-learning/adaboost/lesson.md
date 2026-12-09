## The idea

**AdaBoost** (adaptive boosting) combines many weak classifiers into one strong one by
having them vote. Each point carries a **weight**, all equal at the start. Each round:

1. Pick the **stump** with the smallest **weighted error**: a single test such as "x < 3.5 is
   +" whose mistakes carry the least total weight.
2. Give the stump a say in the vote, **alpha** = ½ · ln((1 − error) / error). A stump that is
   rarely wrong gets a large alpha; one barely better than a coin toss gets almost none.
3. Multiply the weight of every point it got wrong by e^alpha and of every point it got right
   by e^−alpha, then scale the weights back to a sum of one.

The final classifier adds up alpha × (+1 or −1) over all stumps and takes the sign.

On screen the two classes are the two colours of point, numbered 1 to n. Each round draws
the new stump's boundary on the plane, named after its rule, and the points it gets wrong
are marked **Misclassified**. The shading is the vote so far: the sum of alpha × vote at
every position, so its zero line is the combined classifier's boundary. The table holds each
point's weight, and the chart shows the weighted error of each new stump next to the error
of the whole vote.

## Why it works

Reweighting makes the last stump exactly useless: after step 3, the points it got wrong hold
precisely half of the total weight. The next stump therefore has to be right about points
the last one got wrong, so successive stumps cover each other's mistakes.

The combined vote's training error is bounded by the product, over rounds, of
2·√(error · (1 − error)). Every factor is below 1 whenever the stump beats a coin toss, so
the bound shrinks geometrically: as long as some stump does better than 50% on every
reweighting, the vote eventually classifies every training point correctly. In **A diagonal
boundary built from stumps** no single stump can follow the diagonal, but by round 7 the
vote of seven boundaries gets all 14 points right. In **A box in the middle: slow, but
the vote gets there** the stumps' weighted errors stay between 0.34 and 0.42, so the alphas
are small, and the vote needs all 16 rounds to reach zero mistakes.

## Cost

| Measure | Cost |
|---|---|
| Best stump | O(d · n²) here: n thresholds on each of d axes, each scored over n points; O(d · n log n) with sorting |
| Reweighting | O(n) per round |
| Training | rounds × the cost of the best stump |
| Prediction | O(rounds) per point |

## Pitfalls

- **Label noise.** A mislabelled point can never be classified correctly, so its weight
  grows every round. In **One mislabelled point gathers the weight** point 15 sits among the
  other class; it starts with 1/15 of the weight and ends with about a quarter of it, and
  later stumps contort themselves to please it. The final vote still gets that one point
  wrong. Robust variants (LogitBoost, gentle AdaBoost) grow such weights more slowly.
- **A stump no better than chance.** If the best weighted error reaches 0.5, alpha is zero
  and nothing changes: the run stops with a note.
- **A perfect stump.** A weighted error of 0 makes alpha infinite. This implementation caps
  it by treating the error as 10⁻¹⁰ and stops, since one stump already separates the data.
- **Weights drift towards a few points.** Watch the table: by the end a handful of hard
  points hold most of the weight.

## In practice

AdaBoost with stumps was the core of the Viola-Jones face detector, which made real-time face
detection on cameras practical, and it is where boosting started (Freund and Schapire,
1995). Today gradient boosting, which reaches the same idea through gradients and works with
any differentiable loss, has largely replaced it; AdaBoost turns out to be gradient boosting
with the exponential loss e^(−label × score).
