// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
package radixsort

import "algoviz"

const base = 10

// sort sorts a, whose values must all be integers in 0..largest.
func sort(a *algoviz.Array, t *algoviz.Tracer, largest int) {
	count := t.Array("count", make([]int, base))
	output := t.Array("output", make([]int, a.Len()))
	place := 1 // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
	for place <= largest {
		t.Set("place", place)
		sortByDigit(a, count, output, place)
		place *= base
	}
	for i := 0; i < a.Len(); i++ {
		a.Mark(i, "done")
	}
}

// sortByDigit reorders a by one decimal digit, keeping values with the same digit in their current order.
func sortByDigit(a, count, output *algoviz.Array, place int) {
	n := a.Len()
	for i := 0; i < n; i++ { // count how many values have each digit
		d := a.Get(i) / place % base
		count.Set(d, count.Get(d)+1)
	}
	start := 0
	for d := 0; d < base; d++ { // turn each count into the position where that digit's block starts
		occurrences := count.Get(d)
		count.Set(d, start)
		start += occurrences
	}
	for i := 0; i < n; i++ { // place each value at the next free position of its digit's block
		v := a.Get(i)
		d := v / place % base
		position := count.Get(d)
		output.Set(position, v)
		output.Mark(position, "visited")
		count.Set(d, position+1)
	}
	for i := 0; i < n; i++ { // copy back
		a.Set(i, output.Get(i))
		output.Mark(i, "idle")
	}
	for d := 0; d < base; d++ { // clear the counts for the next digit
		count.Set(d, 0)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	largest := 0
	for _, value := range input.Get("values").Ints() {
		largest = max(largest, value)
	}
	sort(t.Array("a", input.Get("values").Ints()), t, largest)
}
