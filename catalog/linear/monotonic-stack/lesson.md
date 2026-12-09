## The idea

Some questions about an array ask, for every position, about the nearest position to its
right (or left) that is bigger or smaller. "What is the next warmer day?" "How far does this
bar reach before a shorter one stops it?" Answering each position by scanning onwards costs
O(n) per position and O(n²) in all. A **monotonic stack** answers them all in one pass.

It is an ordinary stack with one rule: the values it refers to stay in order from bottom to
top. Before a new position is pushed, every position on top that breaks the order is
popped, and the moment of popping is exactly when that position learns its answer.

On screen the array is drawn as bars, `i` marks the position being read, and the panel under
the player is the stack. It holds positions, not values: position 3 on the stack means the bar
at index 3.

## Why it works

**Next greater element.** The stack holds the positions still waiting for a greater value to
their right. Their values never increase from bottom to top: if a later value were greater
than one below it, it would have answered that one already. So when a new value arrives at
`i`, compare it with the top. If it is greater, it is the first greater value to the right of
the top position (everything between them was smaller, or the top would have been answered
earlier); pop it and write the answer. Repeat until the top is not smaller, then push `i`.

In **Next greater element: each value waits on the stack for its answer**, the bars marked
waiting are on the stack, and answered ones change colour as `next greater` fills in below.
When 5 arrives at index 4, it pops 2 and then 3; it stops at 7, which is bigger. What is
left on the stack at the end has nothing greater to its right, and its answer stays −1.

**One large value answers everything waiting** starts with seven falling values: each is
pushed and none is popped, so the stack grows to seven. Then 10 arrives and pops all seven
in a row. That single step costs seven pops, but every position is pushed once and popped at
most once over the whole run, so the pass as a whole is O(n).

**Largest rectangle in a histogram.** The stack now holds positions of non-decreasing height.
A bar can extend to the left until the first shorter bar, and to the right until the first
shorter bar. When a shorter bar arrives at `i`, each taller bar popped has found its right
limit (just before `i`), and its left limit is just after the bar below it on the stack,
because that is the nearest shorter bar to its left. Its rectangle is its height times that
width, shown as the range `rectangle` with `area` written out. An imaginary bar of height 0
after the last one empties the stack at the end.

In **Largest rectangle in a histogram** the 2 at index 4 pops 6 (area 6 × 1) and then 5
(area 5 × 2 = 10, the best). The 1 at index 7 pops 4, 3 and the 2 at index 4, whose rectangle
reaches back to index 2: 2 × 5 = 10, no better. In **Rising bars: every rectangle is measured
at the end** nothing is popped until the imaginary last bar, and then each bar's rectangle
reaches the end of the array: 7 × 1, 6 × 2, 5 × 3, 4 × 4 = 16, and so on.

## Cost

| Problem | Time | Extra space |
|---|---|---|
| Next greater element, all positions | O(n) | O(n) |
| Largest rectangle in a histogram | O(n) | O(n) |

Each position is pushed once and popped at most once. A single step can pop many positions,
but the total over the pass is at most n pops: the cost is amortised O(1) per position.

## Pitfalls

- **Pushing values instead of positions.** The answer has to be written somewhere, and the
  rectangle's width is a distance. Keep positions on the stack and read the values from the
  array.
- **Strict or not.** For next greater, equal values do not answer each other, so pop only on a
  strictly greater value. For the histogram either choice works, but think about why: with
  strict popping, of two equal bars the later one measures the full rectangle.
- **Forgetting what is left.** At the end of next greater the stack still holds positions;
  their answer is "none". At the end of the histogram the stack still holds bars whose
  rectangles have not been measured, which is what the imaginary bar of height 0 is for.
- **The left limit.** It is the position below on the stack plus one, or 0 if the stack is
  empty, not the popped position itself.

## In practice

The same pattern answers next smaller element, previous greater element, stock span, daily
temperatures, trapping rain water, and the largest rectangle of ones in a binary matrix
(one histogram per row). It is also the core of building a Cartesian tree in linear time, and
of the "all nearest smaller values" problem in parallel algorithms.

No standard library has a monotonic stack: it is a technique, written with an ordinary stack
or array (`std::vector`, `ArrayDeque`, `Stack<T>`, a Python list) in a few lines.
