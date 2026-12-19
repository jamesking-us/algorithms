// Lower and upper bound: where a run of equal values starts and ends in a sorted array.
package lowerandupperbound

import "algoviz"

// lowerBound returns the first index whose value is not less than target (a.Len() if none).
func lowerBound(a *algoviz.Array, target int) int {
	lo := 0
	hi := a.Len()
	a.Range("search", lo, hi-1)
	a.Pointer("lo", lo)
	a.Pointer("hi", hi)
	for lo < hi {
		mid := lo + (hi-lo)/2
		a.Pointer("mid", mid)
		if a.Get(mid) < target {
			lo = mid + 1
			a.Pointer("lo", lo)
		} else {
			hi = mid
			a.Pointer("hi", hi)
		}
		a.Range("search", lo, hi-1)
	}
	a.Pointer("mid", -1)
	return lo
}

// upperBound returns the first index whose value is greater than target (a.Len() if none).
func upperBound(a *algoviz.Array, target int) int {
	lo := 0
	hi := a.Len()
	a.Range("search", lo, hi-1)
	a.Pointer("lo", lo)
	a.Pointer("hi", hi)
	for lo < hi {
		mid := lo + (hi-lo)/2
		a.Pointer("mid", mid)
		if a.Get(mid) <= target {
			lo = mid + 1
			a.Pointer("lo", lo)
		} else {
			hi = mid
			a.Pointer("hi", hi)
		}
		a.Range("search", lo, hi-1)
	}
	a.Pointer("mid", -1)
	return lo
}

// equalRange returns lower, upper: the values equal to target are exactly a[lower .. upper-1].
func equalRange(a *algoviz.Array, t *algoviz.Tracer, target int) (int, int) {
	t.Set("target", target)
	t.Note("Lower bound: find the first value that is not less than the target")
	lower := lowerBound(a, target)
	a.Pointer("lower", lower)
	t.Note("Upper bound: find the first value that is greater than the target")
	upper := upperBound(a, target)
	a.Pointer("upper", upper)
	a.Pointer("lo", -1)
	a.Pointer("hi", -1)
	t.Set("count", upper-lower)
	for i := lower; i < upper; i++ {
		a.Mark(i, "path")
	}
	if lower == upper {
		t.Note("The target is absent: both bounds are the position where it would be inserted")
	}
	return lower, upper
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	equalRange(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
