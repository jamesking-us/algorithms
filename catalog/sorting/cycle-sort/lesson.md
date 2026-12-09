## The idea

Where does a value belong in the sorted array? At the position equal to the number of values
smaller than it. Cycle sort counts those values, writes the value straight into that
position, and picks up the value it displaced. That value also has a home; write it there and
pick up the next. Sooner or later a value's home is the slot the first one came from, and the
cycle is closed.

On screen, the bar `item` below the array is the value in hand. The slot it was lifted from
is marked active until the cycle comes back round to it. The pointer `place` shows where the
count says the value belongs, and every write turns a bar green, because it is final. The
variable `writes` counts writes into the array.

## Why it works

For the value in hand, `start` plus the number of smaller values after `start` is its final
position: everything before `start` is already final and no larger than it. Writing it there
can only displace a value that is not yet in its final position, so no value is ever written
twice.

The positions of an array form *cycles*: position 0 holds the value that belongs at 4, which
holds the value that belongs at 6, and so on until one holds the value that belongs at 0.
Cycle sort walks each cycle once. **Random, 10 values** has two: one through seven positions
(0, 4, 6, 9, 7, 5, 1) and one through three (2, 8, 3).

**Duplicates** need one extra rule. Equal values share a block of positions, and the count
points at the start of the block. If a copy is already there, the pointer `place` steps on to
the next slot, so that each copy gets a slot of its own. Choose **Few distinct values** to see
it.

## Cost

| Input | Reads | Writes | Selection sort writes |
|---|---|---|---|
| **Already sorted** | 54 | 0 | 18 (9 swaps of a value with itself) |
| **Random, 10 values** | 132 | 10 | 18 |
| **One long cycle** | 145 | 10 | 18 |
| **Few distinct values** | 138 | 8 | 22 |

The number of writes is the smallest possible: exactly one for each position whose value is
not already the right one, and none for the others. Any sort must write at least that many.

The price is reading. Finding a value's place scans the rest of the array, so the reads are
`O(n²)` whatever the input; even **Already sorted** reads 54 times only to write nothing. The
reads are shown as reads rather than comparisons because the value in hand is not in the
array.

## Pitfalls

- **Skipping duplicates wrongly.** Without the step past equal values, a value equal to the
  one at its place is "written" over its twin, the twins swap for ever, and the sort never
  ends.
- **Counting smaller values from 0.** Only positions after `start` need counting; those
  before are final and all smaller or equal.
- **Expecting speed.** Minimal writes is not minimal work: cycle sort always does `O(n²)`
  reads and is not stable.

## In practice

Cycle sort earns its place where writing is far more expensive than reading: flash memory and
EEPROM that wear out after a limited number of writes, or records too large to move twice. In
ordinary memory, writes are cheap, and any `O(n log n)` sort is faster. The same cycle
structure appears elsewhere: applying a permutation in place, and counting the swaps needed
to sort (`n` minus the number of cycles).
