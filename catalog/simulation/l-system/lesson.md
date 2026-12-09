## The idea

An L-system (after the biologist Aristid Lindenmayer, who invented them in 1968 to describe
how algae and plants grow) has three parts: an alphabet of symbols, a starting word called
the *axiom*, and a rule for some symbols, such as `F → F+F-F-F+F`. One generation rewrites
**every** symbol of the word at once by its rule; a symbol with no rule is copied as it is.
Repeating this a few times turns a one-letter word into a long, deeply self-similar one.

The word is then read by a *turtle* walking on the plane:

- `F` and `G`: step forward one unit, drawing a line;
- `+` and `-`: turn left or right by a fixed angle;
- `[`: save the turtle's position and heading on a stack; `]`: return to the last saved state;
- any other symbol (`X`, `Y`): do nothing. It only steers the rewriting.

On screen each generation's word is a row of tiles, as long as it is short enough to show;
the rewriting reads a symbol of one row and appends its replacement to the next. Longer
words are rewritten off screen and only their length is shown. The drawing is a set of
lines: the turtle is always at the end of the line growing. In bracketed words a dot marks
each saved position, and the **saved** stack lists those dots.

**One generation, read symbol by symbol: a branch** rewrites `F` into `F[+F]F[-F]F`, and the
pointer under that word follows the turtle through all 11 symbols: a step up, a dot saved
on the stack, a twig to the left, back to the dot (popped), another step up, a twig to the
right, back again and a last step. **Koch snowflake, three generations** starts from a
triangle, `F--F--F`, and replaces every side by four smaller ones with a spike; the third
generation has 448 symbols and 192 sides. **Dragon curve: symbols that only steer the
rewriting** uses `X` and `Y`, which draw nothing but carry the rules that fold the curve;
eight generations give 256 steps that never cross the same edge twice. **A branching plant:
brackets save and restore the turtle** grows the bracketed word for three generations and
draws a plant whose every side branch is a smaller copy of the plant.

## Why it works

Rewriting is *parallel*: in each generation every symbol is replaced using only the word
as it was, just as in a cellular automaton every cell is updated from the old board. That
is why each generation is built in a fresh row (or string) rather than by editing the word
in place; edited in place, the replacement of the first `F` would itself be rewritten
before the generation ends.

Self-similarity comes straight from the rules. After `n` generations, every `F` of the
axiom has become a copy of the `n - 1` generation word of a single `F`, so the drawing is
made of smaller copies of itself; in both Koch curves each copy is a third of the size of
the whole. The stack makes branching work: whatever happens between `[`
and `]` is a side branch, and afterwards the turtle is exactly where it was, so a branch
can hold its own branches to any depth.

## Cost

Each generation reads the word once and writes the next, `O(L)` time and space for a word
of length `L`. But `L` grows exponentially: a rule that turns `F` into `k` symbols, `m` of
them `F`, multiplies the number of `F` by `m` each generation. The snowflake's sides go
3, 12, 48, 192; the dragon's word roughly doubles (6, 14, 30, ..., 1,022
symbols). Drawing is `O(L)` too. In practice a few generations are all that is ever
needed, because the details become smaller than a pixel.

## Pitfalls

- **Rewriting in place.** Replacing symbols inside the word while scanning it applies rules
  to their own output. Build a new word each generation.
- **Accumulated angles.** The heading is a floating-point sum of turns, and `cos` of a
  right angle is about 6 × 10⁻¹⁷, not 0. Positions drift by tiny amounts that pile up
  over hundreds of steps. The code rounds every position to nine decimals, so a grid
  point stays a grid point; compare positions with a tolerance all the same.
- **Unbalanced brackets.** A `]` without a `[` pops an empty stack. Rules must keep brackets
  nested; the random inputs used for testing are built that way.
- **Exponential growth.** One generation too many can turn a word of a million symbols
  into one of five million. Count first, as the trace does with **symbols**.

## In practice

Lindenmayer and Prusinkiewicz's *The Algorithmic Beauty of Plants* (1990) is the classic
source; its rules, with angles, randomness and parameters added, generate realistic trees,
ferns and flowers. Tools such as SpeedTree and Houdini use L-system ideas to model
vegetation for films and games. The same rewriting also produces space-filling curves
(Hilbert, Peano), and turtle graphics itself comes from Logo, the language Seymour Papert
designed to teach children programming.
