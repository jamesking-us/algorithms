// Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).
package shellsort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	gap := 1
	for gap < n/3 {
		gap = 3*gap + 1 // 1, 4, 13, 40, ...
	}
	for gap >= 1 {
		t.Set("gap", gap)
		// Insertion sort, but comparing and swapping values `gap` positions apart.
		for i := gap; i < n; i++ {
			for j := i; j >= gap && a.Less(j, j-gap); j -= gap {
				a.Swap(j-gap, j)
			}
		}
		gap /= 3
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
