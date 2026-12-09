## The idea

The **sliding-window maximum** asks for the largest value in every window of k consecutive
values. Taking the maximum of each window afresh costs O(k) per window, O(nk) in all. A
**monotonic queue** keeps just enough of the window to answer each one in O(1) amortised
time.

It is a deque (a queue open at both ends) of positions whose values fall from front to back.
New positions join at the back; positions leave at the back when a newer value beats them,
and at the front when the window slides past them. The front is always the position of the
current window's maximum.

On screen the top array is the input, with the range `window` over the current window. The
`deque` array below it holds positions; its highlighted part, from the front on the left to
the back on the right, is the deque. The values whose positions are in the deque are marked
in the top array, and those beaten from the back are marked as beaten. `maximum` fills in one
answer per window.

## Why it works

Two rules keep the deque correct.

- **Beaten values can never be a maximum again.** If a newer value is at least as large as an
  older one, every future window that contains the older one also contains the newer one, so
  the older one is useless. That is why the new position first pops from the back every
  position whose value is not greater than its own. After that, the values in the deque fall
  from front to back.
- **Expired values must go.** A position before the start of the window is no longer in it. Only
  the front can be that old, so the front is checked once per step and dropped if it has
  expired.

The values fall from front to back, and every value in the window that could be a maximum
is in the deque, so the front is the maximum of the window.

In **Sliding a window of 3: the front is always the maximum**, 12 at index 2 empties the
deque and stays at its front for three windows, even while smaller values join behind it.
When the window moves to start at index 3, 12 expires from the front and 8 takes over.

**Falling values: nothing is beaten, the front expires** is the case where every value
stays: the deque fills up to k positions, and each step the oldest leaves from the front.
**Rising values: each new value empties the deque** is the opposite: every new value beats
everything before it, so the deque never holds more than one position and nothing ever
expires. **Equal values: the older one leaves first** shows why the comparison pops on
"not greater": of two equal values, the newer one stays in the window longer, so it is the
one to keep.

## Cost

| | Time | Space |
|---|---|---|
| All n − k + 1 window maxima | O(n) | O(k) for the deque |

Each position enters the deque once and leaves at most once, from one end or the other.
One step can pop many positions from the back, but no more than n in the whole run.

## Pitfalls

- **Storing values instead of positions.** Without the position there is no way to tell when
  the front has left the window.
- **Checking expiry on the wrong end.** Only the front can be older than the window. The back is
  always the newest position.
- **Popping only on strictly smaller.** It still works, but keeps duplicates that will never be
  answers and makes the deque longer than it needs to be.
- **Writing the first answer too early.** The first window is complete only at index k − 1.

## In practice

The same deque gives the sliding-window minimum (reverse the comparison), and it speeds up
dynamic programs of the form "best of the last k states", such as the constrained subsequence
sum, the jump game with a window, and some knapsack variants. Streaming systems use it for
rolling maxima over the last k readings.

A ring buffer or the standard deques implement it: `std::deque`, Java's `ArrayDeque`, C#'s
`LinkedList<T>`, Python's `collections.deque`. This picture uses a plain array of n slots,
because each position enters only once, so the back never runs past the end.
