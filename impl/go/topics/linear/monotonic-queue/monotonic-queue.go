// Monotonic queue: a deque of positions whose values decrease from front to back. It gives the
// maximum of every window of k consecutive values in one pass, at a constant cost per value on average.
package monotonicqueue

import "algoviz"

// slidingMaximum writes the maximum of values[s..s+k-1] into maximum[s] for every start s.
//
// The deque holds, in deque[front..back-1], positions inside the window whose values decrease
// from front to back. Each one is the maximum of some window still to come; a value that is
// beaten by a newer one to its right never can be, so it leaves from the back. The front is
// therefore the maximum of the current window, and it leaves once the window has slid past it.
func slidingMaximum(values *algoviz.Array, k int, deque, maximum *algoviz.Array) {
	front := 0 // deque[front] is the position of the current maximum
	back := 0  // one past the last position in the deque
	for i := 0; i < values.Len(); i++ {
		values.Range("window", max(0, i-k+1), i)
		// The window lost position i - k: if that was the front, it goes.
		if front < back {
			first := deque.Get(front)
			if first <= i-k {
				values.Mark(first, "idle")
				front++
				deque.Range("deque", front, back-1)
			}
		}
		// Values not greater than the new one can never be a maximum again.
		for front < back {
			last := deque.Get(back - 1)
			if values.Less(i, last) {
				break
			}
			values.Mark(last, "rejected")
			back--
			deque.Range("deque", front, back-1)
		}
		deque.Set(back, i)
		back++
		deque.Range("deque", front, back-1)
		values.Mark(i, "frontier")
		if i >= k-1 {
			first := deque.Get(front)
			best := values.Get(first)
			maximum.Set(i-k+1, best)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "In the deque")
	t.Legend("rejected", "Beaten")
	k := input.Get("k").Int()
	values := input.Get("values").Ints()
	n := len(values)
	array := t.Array("values", values)
	deque := t.Array("deque", make([]int, n)) // each position enters once, so n slots are enough
	deque.Extent(0, n)
	windows := max(0, n-k+1)
	maximum := t.Array("maximum", make([]int, windows))
	maximum.Extent(0, windows)
	t.Set("k", k)
	slidingMaximum(array, k, deque, maximum)
}
