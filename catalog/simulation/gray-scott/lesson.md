## The idea

In 1952 Alan Turing showed that two chemicals that react and spread at different speeds
can turn an even mixture into spots and stripes, a possible origin of the patterns on
animal coats. The **Gray–Scott model** (Peter Gray and Stephen Scott, 1983; its patterns
were mapped by John Pearson in 1993) is the best-known example. Every cell of a grid
holds amounts `u` and `v` of two chemicals:

- `U` is fed in at rate `F`, topping `u` up towards 1;
- the reaction `U + 2V → 3V` turns `U` into `V` at rate `u·v²`, so `V` makes more of
  itself where there is `U` to use;
- `V` is removed at rate `F + k`;
- both spread to the neighbouring cells, `U` twice as fast as `V`.

Each step (time step 1) computes, for every cell at once from the old grid,

`u' = u + (Du·∇²u − u·v² + F·(1 − u))`
`v' = v + (Dv·∇²v + u·v² − (F + k)·v)`

with `Du = 0.4`, `Dv = 0.2`. The **Laplacian** `∇²` weights the four side neighbours by
0.2 and the four corner neighbours by 0.05 and subtracts the cell itself; the grid wraps
round at the edges. The run starts with `u = 1`, `v = 0` everywhere, apart from three
3 by 3 drops with `u = v = 0.5`.

The plane shows `v` on the 24 by 24 grid, and the chart its average. Only every 125th
step is shown (every 20th in the last input); in between the model runs unseen. The
shading of each picture is scaled to its own smallest and largest value, so it shows
where `v` is high or low; the chart gives the actual amounts.

**F = 0.0367, k = 0.0649: spots that divide** turns each drop into a spot that grows,
splits into two, and repeats, until spots fill the grid at roughly even spacing; the
average of `v` levels off at about 0.10. **F = 0.058, k = 0.065: worms** grows the drops
into lines that lengthen and curl, and the average is still rising after 2000 steps.
**F = 0.04, k = 0.06: a maze with holes** fills the grid with a connected pattern within
about 500 steps, and the average settles at 0.19. **F = 0.03, k = 0.068: the reaction
dies out** removes `V` faster than the reaction can make it once the drops have spread
out: the average rises briefly, then falls, and by step 160 `v` is below 0.01 in every
cell, where the run stops: what is left keeps fading towards the uniform state.

## Why it works

Two effects compete. The reaction is **autocatalytic**: where `v` is high it makes more
`v`, an activator. But it uses up `U`, and a patch rich in `V` drains `U` from around
itself. Because `U` spreads twice as fast as `V`, the shortage of `U` reaches farther than
the `V` does: a growing patch is surrounded by a ring where `U` is too scarce for a new
patch, and new patches can form only at a certain distance. That short-range activation
and long-range inhibition is Turing's mechanism, and it sets a typical spacing between
spots or stripes.

`F` and `k` decide what wins. A high kill rate starves `V` everywhere and the uniform
state `u = 1`, `v = 0` returns, as in the last input. Lower kill rates let patches survive;
depending on the balance, a patch splits when it grows too large (spots), extends at its
ends (worms) or joins its neighbours (mazes). Pearson's map of the `(F, k)` plane shows
a dozen such regimes in a narrow band.

## Cost

A step updates every cell from its eight neighbours: `O(n)` for `n` cells, with two
grids kept so the old values stay readable. Patterns take thousands of steps to develop,
so real simulations use larger grids and run on GPUs, where every cell is one thread.
The step size is limited by stability: with these weights, `D·Δt` must stay below about
1 for the diffusion to remain stable, and the reaction terms limit it further.

## Pitfalls

- **Updating in place.** All cells must be computed from the previous step; updating in
  reading order makes the pattern drift in that direction.
- **Diffusion ratio.** With `Du = Dv` there is no pattern at all; the faster spreading of
  `U` is essential.
- **Too large a step.** An explicit step with a large `D` or `Δt` makes values
  oscillate and blow up.
- **Sensitivity.** Small changes of `F` or `k`, of the grid size or of the starting drops
  change which pattern appears and where; the patterns are typical, not exact.

## In practice

Reaction–diffusion models are used in developmental biology to explain stripes on
zebrafish, spots on leopards, the spacing of hair follicles and the pattern of fingers,
and in chemistry, where real reactions (the CIMA reaction) produce Turing patterns.
Graphics uses them to grow natural-looking textures, and the Gray–Scott model in
particular is a favourite for generative art, since a few numbers produce an endless
variety of organic patterns.
