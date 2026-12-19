// Ternary search: find the peak of values that rise and then fall.
package ternarysearch

import "algoviz"

// search returns the index of the maximum of a unimodal array.
// The values must strictly increase up to the maximum and strictly decrease after it
// (either side may be empty). It requires a.Len() >= 1.
func search(a *algoviz.Array) int {
	lo := 0
	hi := a.Len() - 1
	a.Range("search", lo, hi)
	for lo < hi {
		third := (hi - lo) / 3
		m1 := lo + third
		m2 := hi - third
		a.Pointer("m1", m1)
		a.Pointer("m2", m2)
		if a.Less(m1, m2) {
			lo = m1 + 1 // still rising at m1: the peak is to its right
		} else {
			hi = m2 - 1 // already falling at m2: the peak is to its left
		}
		a.Range("search", lo, hi)
	}
	a.Pointer("m1", -1)
	a.Pointer("m2", -1)
	a.Mark(lo, "path")
	return lo
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()))
}
