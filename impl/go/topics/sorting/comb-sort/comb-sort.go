// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
package combsort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	gap := n
	done := false
	for !done {
		gap = gap * 10 / 13 // divide by 1.3, in integers so that every language agrees
		if gap <= 1 {
			gap = 1
			done = true // with gap 1 this is bubble sort: a pass without a swap ends it
		}
		t.Set("gap", gap)
		for i := 0; i < n-gap; i++ {
			if a.Less(i+gap, i) {
				a.Swap(i, i+gap)
				done = false
			}
		}
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
