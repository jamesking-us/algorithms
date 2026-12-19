// Interpolation search: guess where the target is from the values at the two ends.
package interpolationsearch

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
		low := a.Get(lo)
		high := a.Get(hi)
		if target < low || target > high {
			break
		}
		var probe int
		if low == high {
			probe = lo // every value left equals the target; also avoids dividing by zero
		} else {
			// The product can exceed 32 bits; Go's int is 64 bits, as Java's long.
			probe = lo + (target-low)*(hi-lo)/(high-low)
		}
		a.Pointer("probe", probe)
		value := a.Get(probe)
		if value == target {
			a.Mark(probe, "path")
			return probe
		}
		if value < target {
			lo = probe + 1
			a.Pointer("lo", lo)
		} else {
			hi = probe - 1
			a.Pointer("hi", hi)
		}
		a.Range("search", lo, hi)
	}
	a.Pointer("probe", -1)
	t.Note("The target is outside the values that remain: it is not in the array")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
