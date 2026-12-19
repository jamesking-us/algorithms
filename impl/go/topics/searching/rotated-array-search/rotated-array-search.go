// Search in a rotated sorted array: binary search, deciding at each step which half is still in
// sorted order.
package rotatedarraysearch

import (
	"fmt"

	"algoviz"
)

// search returns the index of target in a, or -1 if it is absent.
//
// a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
func search(a *algoviz.Array, t *algoviz.Tracer, target int) int {
	t.Set("target", target)
	lo := 0
	hi := a.Len() - 1
	a.Range("search", lo, hi)
	for lo <= hi {
		oldLo := lo
		oldHi := hi
		mid := lo + (hi-lo)/2
		a.Pointer("mid", mid)
		value := a.Get(mid)
		if value == target {
			a.Mark(mid, "path")
			a.Range("sorted half", 0, -1)
			return mid
		}
		first := a.Get(lo)
		if first <= value {
			// a[lo..mid] rises: the break, if any, is to the right of mid.
			a.Range("sorted half", lo, mid)
			if first <= target && target < value {
				t.Note(fmt.Sprintf("a[%d..%d] is sorted and %d <= %d < %d: keep the left half",
					lo, mid, first, target, value))
				hi = mid - 1
			} else {
				t.Note(fmt.Sprintf("a[%d..%d] is sorted but %d is not between %d and %d: keep the right half",
					lo, mid, target, first, value))
				lo = mid + 1
			}
		} else {
			// The break is in a[lo..mid], so a[mid..hi] rises.
			last := a.Get(hi)
			a.Range("sorted half", mid, hi)
			if value < target && target <= last {
				t.Note(fmt.Sprintf("a[%d..%d] is sorted and %d < %d <= %d: keep the right half",
					mid, hi, value, target, last))
				lo = mid + 1
			} else {
				t.Note(fmt.Sprintf("a[%d..%d] is sorted but %d is not between %d and %d: keep the left half",
					mid, hi, target, value, last))
				hi = mid - 1
			}
		}
		for i := oldLo; i <= oldHi; i++ {
			if i < lo || i > hi {
				a.Mark(i, "rejected")
			}
		}
		a.Range("search", lo, hi)
	}
	a.Pointer("mid", -1)
	a.Range("sorted half", 0, -1)
	t.Note("The search range is empty: the target is not in the array")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
