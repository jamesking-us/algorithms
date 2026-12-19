## The idea

**Bin packing** asks how few bins of a fixed capacity can hold a list of items of given sizes. It is
NP-hard, so in practice it is solved by quick rules that place one item at a time. This topic runs four
of them on the same items, one after the other, and compares them with two yardsticks: a **lower bound**
(the total size divided by the capacity, rounded up: no packing can do better) and the true **optimum**,
found by trying every placement.

- **Next fit** keeps only the newest bin open. If the item fits there it goes in; otherwise a new bin is
  opened and the old one is never looked at again.
- **First fit** puts the item into the first bin, from the left, that still has room.
- **Best fit** puts it into the bin where it fits most tightly, the one with the least room that is
  still enough.
- **First fit decreasing** sorts the items from largest to smallest, then uses first fit.

On screen the `items` array is walked by the `item` pointer, and on the `bins` plane each item lands as a
box labelled with its letter and size, stacked in the bin the rule chose; the outlines are the bins
opened so far. The variable `rule` names the rule running, and the plane is emptied before each new
rule. For first fit decreasing a second array, `items, largest first`, shows the sorted order. The
`bins used` table collects the counts, marking a rule that matched the optimum and one that did not.

All four rules are the real ones. The optimum comes from an exhaustive search with pruning, which is only
possible because the inputs have at most nine items; it is there to check the rules, and is not one of
the methods a real packer would use at scale.

## Why it works

None of the rules is optimal; each has a proven worst case.

**Next fit uses fewer than twice the optimum.** Any two neighbouring bins it closes together hold more
than one bin's capacity, or the second bin's first item would have fitted into the first. So the bins,
taken in pairs, are more than half full on average, and the count is below twice the lower bound. In
**Next fit never looks back and opens a bin for nearly every item** no two neighbouring items fit
together, so next fit gives each of the 9 items a bin of its own, while the other rules go back to
earlier bins, put the two 5s together and each 2 beside an 8 or a 7, and use 6, the optimum.

**First fit and best fit use at most 1.7 times the optimum**, a bound that is tight in the limit and
whose proof (Dósa and Sgall, 2013, settling a question from the 1970s) is a delicate weighting argument.
Intuitively, at most one bin can end up less than half full, since any item in a later such bin would
have fitted into the earlier one. In **First fit uses 7 bins where 5 suffice; sorting first finds 5** the
early items pair up badly: first fit puts 5 with 3 and 4 with 3, leaving gaps of 2 and 3 that no later
item fits, and the 5 and the two 6s that come last need a bin each. First fit and next fit use 7 bins,
best fit 6.

**First fit decreasing uses at most 11/9 of the optimum plus a small constant.** Placing the large items
first means the small ones are left to fill the gaps, which is why it finds 5 bins in the first input.
But it is not optimal either. In **Largest first is not always best: 3 bins where 2 suffice** the items
are 3, 2, 5, 3, 4, 3 with capacity 10. Sorted, first fit pairs the 5 with the 4, which leaves a gap of 1
that nothing fills, then puts the three 3s together and has to open a third bin for the 2. In the input
order every rule happens to find 3 + 2 + 5 and 3 + 4 + 3, two full bins.

## Cost

Next fit is O(n). First fit and best fit are O(n²) as written here, scanning every open bin, and
O(n log n) with a balanced tree of the bins' remaining room (best fit looks up the smallest room that
is at least the item; first fit uses a tree over bin positions). First fit decreasing adds an
O(n log n) sort. The exhaustive search for the optimum is exponential in n, which is why it only checks
small inputs; the lower bound is O(n).

## Pitfalls

- **Reading the counts here as typical.** The inputs were chosen to separate the rules. On random items
  first fit decreasing is usually within a bin of the optimum, and best fit and first fit are close to
  each other.
- **Sorting needs all the items first.** First fit decreasing is an offline rule. When items arrive one
  at a time and must be placed at once (online packing), only the first three rules apply, and no
  online rule can guarantee better than about 1.54 times the optimum.
- **The lower bound is not always reached.** Rounding up the total size is a bound, not a promise: items
  larger than half a bin each need their own bin, whatever the total.
- **Approximation limits.** Unless P = NP, no polynomial algorithm can guarantee better than 3/2 times
  the optimum on every input, since telling 2 bins from 3 is already the NP-hard partition problem.
  Schemes exist that come within a factor 1 + ε for large optima.

## In practice

Bin packing models loading trucks and containers, cutting stock from fixed lengths of material,
placing virtual machines or containers on servers by memory or CPU, assigning files to storage volumes,
and filling time slots in schedules and advertising breaks. Production solvers use first fit decreasing
or best fit decreasing as a starting point and improve it by local search or by integer programming
with column generation. For the related problem of choosing which items to take into a single bin to
maximise value see **0/1 knapsack**, and for local improvement of an initial solution see **2-opt for
TSP** and **Simulated annealing**.
