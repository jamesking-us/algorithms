## The idea

Two groups of the same size, here A to D on the left and W to Z on the right, each rank
everyone in the other group, 1 for the favourite. The tables under the graph hold the ranks:
one row per person, read across. A matching pairs everyone off. It is **stable** if no two
people who are not paired would both rather be with each other than with their partners;
such a pair would simply leave.

The Gale–Shapley algorithm finds a stable matching by proposals. One group proposes. A free
proposer, taken from the front of the `free` queue, proposes to the best receiver they have
not yet asked; the edge between them flashes. A free receiver says yes for now: the edge
turns yellow and the pair turns blue. A receiver who is already engaged compares the two
offers and keeps the one they rank higher. The loser's edge and their cell in the proposer
table turn grey, and they go back into the queue. When the queue is empty the engagements
become final: the edges turn red and everyone green. The number beside each person is the
rank they give their current partner, so lower is happier, and `proposals` counts the
proposals.

## Why it works

**It stops.** Every proposal goes down a proposer's list, and nobody proposes to the same
receiver twice, so there are at most n² proposals.

**Everyone ends up paired.** A receiver who has been proposed to stays engaged, only ever
trading up. If a proposer were rejected by all n receivers, all n would be engaged to other
proposers, but there are only n − 1 others.

**The result is stable.** Take a proposer p and a receiver r who are not paired at the end,
and suppose p prefers r to p's partner. Then p proposed to r earlier, and r turned p down or
dropped p later, each time for someone r ranks higher. Receivers only trade up, so r's final
partner is someone r prefers to p, and the pair does not want to leave.

## Cost

Each proposal takes constant time with the two rank tables: the proposer's next choice is a
lookup, and so is the receiver's comparison. At most n² − 2n + 2 proposals are needed, so
`O(n²)` time, which is linear in the size of the input, the two n × n tables. **Everyone gets
their first choice** is the best case: n proposals and done.

## Pitfalls

- **The proposers win.** Of all stable matchings, this one gives every proposer the best
  partner they can have in any of them, and every receiver the worst. Compare **A to D
  propose** with **Same people, W to Z propose**: the preferences are identical, only the side
  that proposes changes. When A to D propose, A gets X and D gets Y, each their second
  choice; when they receive, A gets Y and D gets X, both third choices. The rank totals at the
  end show it: A to D add up to 10 when proposing and 12 when receiving, W to Z to 9 when
  receiving and 7 when proposing. In **Everyone gets their first choice** the proposers'
  ranks add up to 4 and the receivers' to 16: every receiver gets their last choice.
- **Searching preference lists.** Comparing two offers by scanning the receiver's list
  costs `O(n)` per proposal. Store each receiver's ranks, as in the table here, so the
  comparison is one lookup.
- **Order of proposals.** Which free proposer goes next does not change the result: the
  proposer-optimal matching is unique. It changes only the order of events.
- **Unequal groups or incomplete lists.** Then some people stay single, and the argument
  above needs care. The hospitals and residents version handles both.

## In practice

The National Resident Matching Program in the United States uses a variant of this algorithm
to place medical graduates in hospitals; it was redesigned in the 1990s so that the
applicants propose, which favours them. School choice systems in Boston and New York work the
same way, with students proposing. Gale and Shapley published the algorithm in 1962, and
Shapley shared the 2012 Nobel Prize in economics with Alvin Roth for this line of work. When
designing such a system, the decision that matters most is which side proposes.
