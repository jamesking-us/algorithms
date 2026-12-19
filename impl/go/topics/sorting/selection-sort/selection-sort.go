// Selection sort: repeatedly move the smallest remaining value to the front.
package selectionsort

import "algoviz"

func sort(a *algoviz.Array) {
	n := a.Len()
	for i := 0; i < n-1; i++ {
		smallest := i
		a.Pointer("smallest", smallest)
		for j := i + 1; j < n; j++ {
			if a.Less(j, smallest) {
				smallest = j
				a.Pointer("smallest", smallest)
			}
		}
		a.Swap(i, smallest)
		a.Mark(i, "done")
	}
	a.Pointer("smallest", -1)
	if n > 0 {
		a.Mark(n-1, "done") // the one value left is the largest
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()))
}
