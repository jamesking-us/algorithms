## The idea

A hidden Markov model describes a system that moves between states nobody can see and, at
each step, shows a symptom that depends on the state. In **Healthy or fever** a patient is
Healthy or has a Fever each day, and reports feeling normal, cold or dizzy. Given the
reports, which sequence of states is the most likely explanation?

The model gives three kinds of probability: of starting in a state, of moving from one
state to another, and of seeing a symptom in a state. The probability of a whole sequence is
the product of all of these along the way. To avoid multiplying small fractions, each
probability `p` is replaced by a **cost**, `−10 · log₂ p` rounded to a whole number. A
likely event is cheap and an unlikely one is expensive. Multiplying probabilities becomes
adding costs, and the most likely sequence becomes the cheapest one.

| | start | to Healthy | to Fever | normal | cold | dizzy |
|---|---|---|---|---|---|---|
| Healthy | 0.6 → 7 | 0.7 → 5 | 0.3 → 17 | 0.5 → 10 | 0.4 → 13 | 0.1 → 33 |
| Fever | 0.4 → 13 | 0.4 → 13 | 0.6 → 7 | 0.1 → 33 | 0.3 → 17 | 0.6 → 7 |

The `cost` table has a row for each state and a column for each observation. Both are
labelled with first letters, and `observations` shows the full words. A cell holds the cost of the cheapest sequence that explains the
observations so far and ends in that state. The first column is the start cost plus the cost
of the first observation: 7 + 10 = 17 for Healthy.

Every later cell looks at each cell of the column before it, which flash in turn, adds the
cost of moving from that state, and keeps the cheapest. Then it adds the cost of its own
observation. The `from` table records which state the cheapest came from, by row number.

At the end, the cheapest cell of the last column gives `total cost`. Walking back through
`from` recovers the states, and the cells on the way turn orange.

## Why it works

Take the cheapest sequence that ends in state `s` at step `k`, and suppose its state at step
`k − 1` is `r`. Its first `k − 1` steps must be the cheapest way to end in `r`. If there were
a cheaper way, swapping it in would make the whole sequence cheaper, because what happens
after step `k − 1` depends only on the state `r` and not on how it was reached.

So for each state and step, one survivor is enough. Every other sequence ending there can be
dropped: it could never be part of the best answer. Trying every `r` covers every choice of
previous state.

Seen another way, the table is a graph with one node per cell and edges between neighbouring
columns, and the algorithm finds its shortest path from left to right.

## Cost

With `S` states and `T` observations there are `S · T` cells and each looks at `S` cells:
**O(T · S²)** time. The `from` table needs **O(T · S)** space; the costs themselves need
only the previous column.

**Three kinds of weather** has 3⁶ = 729 possible sequences. The table settles it by looking
back 45 times: 15 cells, each at the 3 cells of the column before.

## Pitfalls

- **The cheapest cell of each column is not the answer.** In **Three kinds of weather** the
  cheapest cell of the second column is Sunny, 41. The best sequence passes through Cloudy,
  47, because the rainy days that follow are much easier to reach from Cloudy. Choosing each
  day's state greedily from the one before gives a sequence that costs 143 instead of 132.
- **Multiplying probabilities directly.** A product of a few hundred probabilities underflows
  to zero in floating point. Sums of logarithms do not.
- **Impossible events.** A probability of zero has no logarithm. Real code uses an infinite
  cost or leaves the transition out.
- **Ties.** In **A fair and a loaded coin** both cells of the last column hold 68. This
  version keeps the earlier state on a tie and answers that the coin was fair throughout,
  but a coin that was loaded throughout is exactly as likely.
- **Rounded costs.** Whole-number costs keep the eight implementations identical here. In a
  close race the rounding could change the winner, so real code keeps the logarithms as
  floating-point numbers.
- **The most likely sequence is not the most likely state at each step.** That is a
  different question, answered by the forward-backward algorithm.

## In practice

Viterbi devised the algorithm in 1967 to decode convolutional codes, and that is still its
largest use: mobile phones, Wi-Fi, satellite links and deep-space probes all run it on
noisy received bits.

It is also the standard decoder wherever a hidden Markov model is used: speech recognition,
tagging words with their part of speech, finding genes in DNA, and matching a trail of GPS
fixes to roads on a map. When there are too many states to fill whole columns, a beam search
keeps only the cheapest few cells of each column and accepts that it may miss the best
answer.
