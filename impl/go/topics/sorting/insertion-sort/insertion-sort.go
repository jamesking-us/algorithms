// Insertion sort: grow a sorted prefix by sinking each new value into place.
package insertionsort

import "algoviz"

func sort(a *algoviz.Array) {
	n := a.Len()
	for i := 1; i < n; i++ {
		a.Range("prefix", 0, i) // a[0..i-1] is sorted; a[i] joins it
		for j := i; j > 0 && a.Less(j, j-1); j-- {
			a.Swap(j-1, j)
		}
	}
	a.Range("prefix", 0, -1)
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()))
}
