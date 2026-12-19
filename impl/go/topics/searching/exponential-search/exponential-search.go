// Exponential search: double a bound until it reaches the target, then binary search.
package exponentialsearch

import "algoviz"

// search returns an index of target in the sorted array a, or -1 if it is absent.
func search(a *algoviz.Array, t *algoviz.Tracer, target int) int {
	t.Set("target", target)
	n := a.Len()
	bound := 1
	a.Pointer("bound", bound)
	for bound < n && a.Get(bound) < target {
		bound *= 2
		a.Pointer("bound", bound)
	}
	a.Pointer("bound", -1)
	return binarySearch(a, t, target, bound/2, min(bound, n-1))
}

// binarySearch returns an index of target within a[lo .. hi], or -1 if it is absent.
func binarySearch(a *algoviz.Array, t *algoviz.Tracer, target, lo, hi int) int {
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
