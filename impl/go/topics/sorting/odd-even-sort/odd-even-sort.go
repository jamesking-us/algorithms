// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
package oddevensort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	quiet := 0                           // phases in a row without a swap: after two, every neighbouring pair is in order
	for phase := 0; phase < n; phase++ { // n phases always suffice
		first := phase % 2 // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
		t.Set("phase", phase+1)
		if first == 0 {
			t.Set("pairs", "(0,1), (2,3), ...")
		} else {
			t.Set("pairs", "(1,2), (3,4), ...")
		}
		swapped := false
		// The pairs of one phase share no position, so they could all be compared at the same time.
		for i := first; i < n-1; i += 2 {
			if a.Less(i+1, i) {
				a.Swap(i, i+1)
				swapped = true
			}
		}
		if swapped {
			quiet = 0
		} else {
			quiet++
		}
		if quiet == 2 {
			break
		}
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
