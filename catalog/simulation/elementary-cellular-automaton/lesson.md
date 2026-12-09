## The idea

An elementary cellular automaton is a single row of cells, each 0 or 1, that evolves one
generation at a time. Each generation is drawn as a new row under the last, so the grid on
screen fills downwards and shows the whole history at once. A live cell holds 1 and is
green; a dead cell is empty.

A cell's next state depends on three cells of the row above: the one directly above it and
its two neighbours. Three cells of 0 or 1 make eight possible patterns, 111 down to 000. A
rule only has to say which of the eight patterns produce a live cell, so it is eight bits,
and it is named by the number those bits spell. The table under the grid spells it out:
for rule 30 the bits are `00011110`, so 100, 011, 010 and 001 produce a live cell and the
other four patterns a dead one.

For the first rows every lookup is shown: the three cells above flash as they are read,
then the matching entry of the rule table, and the new cell is written if it is live. After
that the trace skips ahead, as the note says, and shows only each finished row.

**Rule 30: chaos from one cell** grows a triangle whose left edge is regular and whose
interior looks random. **Rule 90: Sierpinski's triangle** draws the famous fractal: rule 90
makes each cell the exclusive or of its two neighbours, so row `r` is Pascal's triangle
taken modulo 2. **Rule 110: structures that interact** grows to the left with a background
texture and moving structures that collide. **Rule 184: traffic on a ring road** treats
live cells as cars that move right if the cell ahead is free; the row wraps around. The
jam on the right dissolves backwards, against the traffic, because fewer than half the
cells hold cars.

## Why it works

There is nothing to prove about correctness: the automaton *is* its rule. What matters is
that every new row is computed from the previous row only, read before anything in the new
row is written, so the order in which the cells are computed does not matter. The program
keeps the previous row in a separate list for exactly this reason.

The numbering is a direct encoding. Read a neighbourhood as a three-bit number `k`
(`4·left + 2·centre + right`); the new state is bit `k` of the rule number. The table shows
the bits from the highest (pattern 111) to the lowest (pattern 000), which is why its
columns run from 111 down to 000.

## Cost

Each new cell costs three reads and one table lookup, so a row of `w` cells costs `O(w)`
and `g` generations cost `O(w · g)`. Only the previous row is needed to compute the next,
so the memory is `O(w)` unless, as here, every row is kept to draw it.

## Pitfalls

- **The ends of the row.** A cell at the edge has a neighbour that does not exist. Either
  treat it as 0, as rules 30, 90 and 110 do here, or wrap around, as rule 184 does. Rule 30
  from a single cell hits the edge after 15 rows on a 31-cell row; after that the edge
  changes the pattern.
- **Bit order.** Pattern 111 is bit 7, not bit 0. Getting it backwards gives a different,
  valid rule, and the mistake can go unnoticed.
- **Updating in place.** Writing the new state into the same row before its right-hand
  neighbour has been computed changes the rule.

## In practice

Stephen Wolfram catalogued all 256 rules in the 1980s and sorted them into four classes:
dying out, simple repetition, apparent randomness (rule 30) and complex interacting
structures (rule 110). Rule 30's centre column was used as a random number generator in
Mathematica; rule 110 was proved Turing complete by Matthew Cook. Rule 184 is a standard
toy model of traffic flow and of particle deposition. The same one-dimensional, nearest
neighbour structure appears in the design of stream ciphers and in hardware: a row of cells
updated in lock-step is exactly what a systolic array or a shift register does.
