// Binary search: halve a sorted range until the target is found or nothing is left.
package binarysearch

import "algoviz"

// search returns an index of target in the sorted array a, or -1 if it is absent.
func search(a *algoviz.Array, t *algoviz.Tracer, target int) int {
	t.Set("target", target)
	lo := 0
	hi := a.Len() - 1
	a.Range("search", lo, hi)
	a.Pointer("lo", lo)
	a.Pointer("hi", hi)
	for lo <= hi {
		mid := lo + (hi-lo)/2
		a.Pointer("mid", mid)
		value := a.Get(mid)
		if value == target {
			a.Mark(mid, "path")
			return mid
		}
		if value < target {
			lo = mid + 1
			a.Pointer("lo", lo)
		} else {
			hi = mid - 1
			a.Pointer("hi", hi)
		}
		a.Range("search", lo, hi)
	}
	a.Pointer("mid", -1)
	t.Note("The search range is empty: the target is not in the array")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
