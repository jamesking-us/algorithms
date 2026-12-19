// Cycle sort: write every value straight into its final place, following the cycles of the permutation.
package cyclesort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	item := t.Array("item", []int{0}) // the value in hand, on its way to its place
	item.Extent(0, 1)                 // empty for now
	writes := 0                       // writes into a
	t.Set("writes", writes)
	for start := 0; start < n-1; start++ {
		value := a.Get(start)
		place := findPlace(a, start, value)
		if place == start {
			a.Mark(start, "done") // already where it belongs
			continue
		}
		item.Set(0, value)
		a.Mark(start, "active") // its slot is free until the cycle comes back round to it
		for {
			displaced := a.Get(place)
			for displaced == value { // a copy is already there: step past it, so each copy gets a slot
				place++
				a.Pointer("place", place)
				displaced = a.Get(place)
			}
			a.Set(place, value)
			a.Mark(place, "done")
			writes++
			t.Set("writes", writes)
			if place == start {
				item.Extent(0, 1) // the cycle is closed: nothing left in hand
				break
			}
			value = displaced
			item.Set(0, value)
			place = findPlace(a, start, value)
		}
	}
	a.Pointer("place", -1)
	if n > 0 {
		a.Mark(n-1, "done") // the one value left is the largest
	}
}

// findPlace returns the final position of `value`: `start` plus the number of smaller values after `start`.
func findPlace(a *algoviz.Array, start, value int) int {
	place := start
	for i := start + 1; i < a.Len(); i++ {
		if a.Get(i) < value {
			place++
		}
	}
	a.Pointer("place", place)
	return place
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
