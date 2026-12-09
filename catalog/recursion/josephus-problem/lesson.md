## The idea

`n` people stand in a circle, in seats numbered from 0. Counting starts at seat 0, and the
`k`-th person counted leaves the circle. Counting starts again with the next person, and the
`k`-th leaves, and so on until one person is left. Which seat survives?

The first half of the trace simply plays it out. The people are nodes of a circular linked
list: each links to the next, and the last links back to the first. The `prev` tag walks
`k − 1` steps round the ring; the person after it is marked as leaving, joins the **removed**
list and is unlinked, and `prev` now links straight past the gap. In **7 people, every 3rd leaves** the
removed list fills as 2, 5, 1, 6, 4, 0, and seat 3 is left, shown in green.

The second half gets the same answer without the ring. The call stack descends from
`josephus(n=7)` to `josephus(n=1)`, and on the way back up each call writes one cell of the
**J** table: the survivor's seat for a circle of that size.

## Why it works

Number the seats from where the counting starts. A circle of one person has survivor 0. In a
circle of `m`, the first person to leave is in seat `(k − 1) mod m`, and counting resumes in
seat `k mod m`. What remains is a circle of `m − 1` people in which counting starts at that
seat, so it plays out exactly like a fresh game of size `m − 1`, with every seat number
shifted by `k`. If the smaller game's survivor sits `J(m − 1)` seats after its starting point,
then in the larger game they sit in seat

`J(m) = (J(m − 1) + k) mod m`.

That is the line each frame computes as it returns. The J row for **7 people, every 3rd
leaves** reads 0, 1, 1, 0, 3, 0, 3: the last cell agrees with the simulation. The `simulation`
and `recurrence` variables show both answers.

## Cost

The simulation removes `n − 1` people and walks `k − 1` steps for each: `O(nk)` time, and a
node per person. The recurrence does one addition and one remainder per circle size: `O(n)`
time, and `O(n)` stack, which a loop from `m = 2` up to `n` reduces to `O(1)`.

For `k = 2` there is a closed form. Write `n = 2ᵃ + L` with `L < 2ᵃ`; the survivor is seat
`2L`. In **10 people, every 2nd leaves**, `10 = 8 + 2`, so seat 4 survives, and the J row
shows the pattern: it resets to 0 at every power of two and climbs by 2 in between.

## Pitfalls

- **Off by one in the seat numbers.** The recurrence is cleanest with seats from 0. Puzzles
  usually number people from 1; add one at the end, not inside the recurrence.
- **Counting the wrong person.** The person who leaves is the `k`-th counted, so the walk is
  `k − 1` steps from the person before the start. **6 people, every 1st leaves** has no steps
  at all: people leave in seat order and the last seat survives.
- **`k` larger than the circle.** The count simply goes round more than once. In **5 people,
  every 8th leaves**, `prev` laps the ring before each removal, and the recurrence needs no
  special case because of the `mod m`.
- **Deep recursion.** For large `n` the recursive version overflows the stack; use the loop.

## In practice

The story is attributed to the historian Josephus, and the problem is a classic exercise in
spotting a recurrence behind a simulation. The same shift-and-renumber step appears whenever
a process removes one element and restarts on what remains, as in round-robin elimination
schedules. The simulation is still the right tool when the rules change from round to round
(a different `k` each time), because then there is no fixed shift for the recurrence to use.
