// Dutch national flag: sort an array of 0s, 1s and 2s in one pass with three pointers.
package dutchnationalflag

import "algoviz"

// threeWayPartition rearranges a, whose values are 0, 1 and 2, into all 0s, then all 1s, then
// all 2s.
//
// a[0 .. low-1] holds 0s, a[low .. mid-1] holds 1s, a[mid .. high] is not yet looked at, and
// a[high+1 .. n-1] holds 2s.
func threeWayPartition(a *algoviz.Array) {
	low := 0
	mid := 0
	high := a.Len() - 1
	a.Range("unknown", mid, high)
	a.Pointer("low", low)
	a.Pointer("mid", mid)
	a.Pointer("high", high)
	for mid <= high {
		value := a.Get(mid)
		switch value {
		case 0:
			a.Swap(low, mid) // the 0 joins the 0s; the 1 it displaces moves to the end of the 1s
			a.Mark(mid, "visited")
			a.Mark(low, "done")
			low++
			mid++
			a.Pointer("low", low)
			a.Pointer("mid", mid)
		case 1:
			a.Mark(mid, "visited")
			mid++
			a.Pointer("mid", mid)
		default:
			a.Swap(mid, high) // the 2 joins the 2s; what comes back is not yet looked at
			a.Mark(high, "done")
			high--
			a.Pointer("high", high)
		}
		a.Range("unknown", mid, high)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	threeWayPartition(t.Array("a", input.Get("values").Ints()))
}
