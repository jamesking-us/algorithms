// Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room.
package binaryinsertionsort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	probes := 0 // comparisons made by the binary searches
	shifts := 0 // values moved one place right
	linear := 0 // comparisons plain insertion sort would have made, for contrast
	for i := 1; i < n; i++ {
		a.Range("prefix", 0, i) // a[0..i-1] is sorted; a[i] joins it
		a.Pointer("key", i)
		// Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
		// after any equal values, which keeps the sort stable.
		lo := 0
		hi := i
		for lo < hi {
			a.Range("search", lo, hi-1)
			mid := lo + (hi-lo)/2
			a.Pointer("mid", mid)
			probes++
			t.Set("probes", probes)
			if a.Less(i, mid) {
				hi = mid
			} else {
				lo = mid + 1
			}
		}
		a.Pointer("mid", -1)
		a.Range("search", 0, -1)
		linear += i - lo // one per larger value passed...
		if lo > 0 {
			linear++ // ...and one to stop
		}
		t.Set("comparisons by scanning", linear)
		// Shift a[lo..i-1] one place right and drop the held value into the gap.
		if lo < i {
			key := a.Get(i)
			for j := i; j > lo; j-- {
				moved := a.Get(j - 1)
				a.Set(j, moved)
				shifts++
			}
			t.Set("shifts", shifts)
			a.Set(lo, key)
		}
	}
	a.Pointer("key", -1)
	a.Range("prefix", 0, -1)
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
