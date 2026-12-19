// MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.
package msdradixsort

import "algoviz"

const base = 10

// radixSort sorts a, whose values are integers in 0..largest. Shorter values have leading zeros.
func radixSort(a *algoviz.Array, t *algoviz.Tracer, largest int) {
	count := t.Array("count", make([]int, base))
	aux := t.Array("aux", make([]int, a.Len()))
	place := 1 // the place value of the leading digit of the largest value
	for place <= largest/base {
		place *= base
	}
	sort(a, count, aux, t, 0, a.Len()-1, place)
	a.Range("group", 0, -1)
}

// sort sorts a[lo..hi], whose values agree on every digit above `place`.
func sort(a, count, aux *algoviz.Array, t *algoviz.Tracer, lo, hi, place int) {
	if lo > hi {
		return
	}
	a.Range("group", lo, hi)
	if lo == hi || place == 0 { // one value, or no digits left to tell them apart
		for i := lo; i <= hi; i++ {
			a.Mark(i, "done")
		}
		return
	}
	t.Enter("sort", "lo", lo, "hi", hi, "place", place)
	for i := lo; i <= hi; i++ { // count how many values have each digit
		d := a.Get(i) / place % base
		seen := count.Get(d)
		count.Set(d, seen+1)
	}
	var start [base + 1]int     // where each digit's block starts, counted from lo; start[base] is the end
	for d := 0; d < base; d++ { // turn each count into the position where that digit's block starts
		occurrences := count.Get(d)
		if occurrences > 0 {
			count.Set(d, start[d])
		}
		start[d+1] = start[d] + occurrences
	}
	for i := lo; i <= hi; i++ { // place each value at the next free position of its digit's block
		v := a.Get(i)
		d := v / place % base
		position := count.Get(d)
		aux.Set(lo+position, v)
		count.Set(d, position+1)
	}
	for i := lo; i <= hi; i++ { // copy back
		v := aux.Get(i)
		a.Set(i, v)
	}
	for d := 0; d < base; d++ { // clear the counts for the next call
		if start[d+1] > start[d] {
			count.Set(d, 0)
		}
	}
	for d := 0; d < base; d++ { // each block agrees on one more digit: sort it by the next one
		sort(a, count, aux, t, lo+start[d], lo+start[d+1]-1, place/base)
	}
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	largest := 0
	for _, value := range input.Get("values").Ints() {
		largest = max(largest, value)
	}
	radixSort(t.Array("a", input.Get("values").Ints()), t, largest)
}
