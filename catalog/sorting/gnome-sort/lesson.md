## The idea

A garden gnome sorts a line of flower pots. He looks at the pot in front of him and the one
to its left. If they are in order he steps forward; if not, he swaps them and steps back.
When he steps past the last pot, the line is sorted. That is the whole algorithm: one loop
and one position, the pointer `gnome` on screen.

The range `prefix` marks how far the gnome has ever got. Each time he reaches a new position,
one more value joins the prefix, and the gnome then carries it left, swap by swap, until it
meets a smaller or equal value. That is exactly what insertion sort does with its inner loop.

## Why it works

Everything to the left of the gnome is always sorted. Stepping forward past a value that is
not smaller than its left neighbour keeps it so. A swap puts the smaller value on the left,
and stepping back means the gnome next checks that value against its new neighbour. When the
gnome walks off the end, everything is to his left, so everything is sorted.

The swaps are the same swaps that insertion sort makes, in the same order: the new value at
the edge of the prefix is swapped leftwards until it is in place. (The tests check this swap
for swap against `sorting/insertion-sort`.) Each swap removes one inversion, so both make
exactly as many swaps as the input has inversions.

## Cost

| Input | Comparisons | Swaps | Insertion sort |
|---|---|---|---|
| **Already sorted** | 11 | 0 | 11 comparisons |
| **Nearly sorted, 16 values** | 23 | 4 | 19 comparisons |
| **Random, 12 values** | 73 | 32 | 41 comparisons |
| **Reversed** | 132 | 66 | 66 comparisons |

The swaps match insertion sort exactly; the comparisons do not. Insertion sort remembers
where the value it is inserting came from and jumps straight back there. The gnome has no
such memory: after sinking a value he walks forward again, comparing pairs he already knows
are in order. So he makes about two comparisons per swap plus `n-1`, against one per swap
for insertion sort.

Choose **Reversed** and watch the gnome: every new value goes all the way to the front and
he walks all the way back, 132 comparisons for 66 swaps. On **Already sorted** he simply
walks forward, `n-1` comparisons and no swaps, the best case of insertion sort.

## Pitfalls

- **Comparing at position 0.** There is no left neighbour there; the gnome must just step
  forward, or the code reads outside the array.
- **Swapping equal values.** Step back only when the value is strictly smaller than its left
  neighbour. With `<=` the gnome swaps two equal neighbours, steps back, steps forward,
  finds them "out of order" again and swaps them back, for ever.
- **Calling it a different algorithm.** Its cost is insertion sort's, with extra comparisons.
  Adding a variable that remembers the furthest position, and jumping back to it after each
  insertion, turns gnome sort into insertion sort.

## In practice

Gnome sort, described by Hamid Sarbazi-Azad in 2000 as "stupid sort" and renamed by Dick
Grune, is used to show how little code a correct sort needs. It is stable, in place and
adaptive like insertion sort, but always at least as slow, so insertion sort is the one to
use for short or nearly sorted arrays.
