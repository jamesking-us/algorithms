## The idea

Which pages of a web matter most? Counting the links that point at a page is a start, but
it treats a link from an obscure page the same as a link from a famous one. PageRank
makes the definition circular on purpose: a page is important if important pages link to
it.

Picture a reader who clicks at random. On each page they follow one of its links, chosen
evenly, with probability 0.85, the **damping factor**. Otherwise they give up and jump to
a page picked evenly from the whole web. A page's rank is the share of time this reader
spends on it. Ranks are positive and add up to 1.

The ranks are found by repetition. Start with every page equal. In each round, every page
hands 0.85 of its rank to the pages it links to, split evenly among them, and the
remaining 0.15 of all rank is shared equally among all pages. The new ranks replace the
old ones together, at the end of the round. Stop when a round changes the ranks by less
than the `tolerance` in total.

On screen the number beside each node is its rank. In the first round each link pulses as
rank passes along it. Later rounds only update the numbers, and the chart plots how much
they moved in total: it falls steadily towards zero. The numbers are the ranks exactly as
computed, which is why some end in a long tail of digits. 0.85 has no exact binary form.

**A hub and its spokes** shows the circular definition at work. Five pages link to H,
which ends with 0.39. H's only link goes to A, so A gets 0.36 from one incoming link. A
splits its links between H and B, lifting B to 0.18. Nobody links to C, D or E. They
keep only the shared-out part: 0.15 / 6 = 0.025 each.

In **A cycle: all pages equal** each page passes its whole rank to the next and receives
the same amount, so the starting ranks are already the answer and the first round changes
nothing.

## Why it works

Write the round as a function that takes one list of ranks to the next. The ranks wanted
are a list that this function leaves unchanged.

The function shrinks differences. Take two lists of ranks that both add up to 1, and
measure how far apart they are by adding up the differences page by page. One round
passes on 0.85 of each page's difference, possibly splitting it and possibly cancelling
some against others, and the shared-out part is the same for both lists. So after the
round the two lists are at most 0.85 times as far apart as before. Apply this to the
current ranks and the true ones: each round removes at least 15% of the remaining error.
The chart shows this decay. It also means there is exactly one answer, and that the
starting ranks do not matter.

The random jump is what makes this work. Without it, on a plain cycle of two pages with
unequal starting ranks, the two would swap for ever. And in a web with two parts that do
not link to each other, any split of rank between the parts would be stable, so there
would be no single answer.

A page with no links is a problem for the model: the reader has nowhere to go, and the
rank handed to that page would vanish from the total. The usual fix, used here, is to
treat such a page as if it linked to every page. In **A page that links to nothing** the
note points out D. Each round D's rank is spread evenly, and the ranks still add up to 1.

## Cost

A round touches every link once and every page a constant number of times: O(V + E).

The number of rounds k depends on the tolerance and the damping factor, not on the size of
the web. The total change shrinks by 0.85 per round at worst, so a tolerance of 0.001
needs fewer than 50 rounds, and each further digit of precision about 14 more. The
inputs here settle in 1 to 16 rounds. The total is O(k · (V + E)).

Space is O(V + E): the links, and two lists of ranks. The second list is needed because
every page must read the old ranks until the round is over.

## Pitfalls

- **Losing rank at pages without links.** If their rank is simply dropped, the total
  falls below 1 every round and all ranks drift towards the shared-out minimum.
- **Updating in place.** Writing a new rank where later pages in the same round will read
  it gives a different process. It also converges, but its rounds are not the ones
  described here, and the result of each round depends on the numbering of the pages.
- **Damping of 1.** Without the random jump the iteration may never settle, and the
  answer may not be unique.
- **Comparing ranks between graphs.** Ranks add up to 1, so they shrink as the web grows.
  Only the order and the ratios within one graph mean anything.
- **Expecting identical digits everywhere.** Floating-point sums depend on the order of
  addition. A parallel implementation that adds in a different order will differ in the
  last digits, which is harmless unless results are compared for exact equality.
- **Believing the ranking.** The ranks measure link structure and nothing else, and link
  structure can be manufactured.

**A link farm** shows the last point. A, B and C are a small honest web. S is a page
nobody honest links to. Its owner has made four more pages, p to s, that link to S and
to one another in a ring, and S links back to them. The random jump lands on the farm in proportion to
its size, and no link leads out of it, so the farm keeps five eighths of all the rank and
steers most of it to S. S finishes at 0.20, well above the best honest page at 0.15.

## In practice

PageRank was the idea that set Google's search apart in 1998. Search engines now combine
a great many signals, and defences against link farms came early: one of them,
TrustRank, changes the random jump so that it lands only on pages checked by people,
which starves a farm that no trusted page links to.

Changing where the jump lands is useful in general. **Personalised PageRank** jumps back
to one user or one item, and the ranks then measure closeness to it. This is a standard
way to recommend accounts to follow or products to view.

The same computation ranks scientific papers and journals by citations, teams by results,
and proteins by their interactions. In every case the graph is large and sparse, and the
round is one multiplication of a sparse matrix by a vector. That is easy to spread over
many machines, which is one reason the method was practical on the whole web.
