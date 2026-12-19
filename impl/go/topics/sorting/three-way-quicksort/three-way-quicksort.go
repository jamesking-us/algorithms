// Quicksort with three-way partitioning (first element as pivot).
package threewayquicksort

import "algoviz"

func quicksort(a *algoviz.Array, t *algoviz.Tracer) {
	sort(a, t, 0, a.Len()-1)
	a.Range("subarray", 0, -1)
}

func sort(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) {
	t.Enter("sort", "lo", lo, "hi", hi)
	a.Range("subarray", lo, hi)
	if lo < hi {
		// The pivot is the value that starts at a[lo]. Throughout the loop:
		//   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
		lt := lo
		i := lo + 1
		gt := hi
		a.Range("pivot block", lt, i-1)
		for i <= gt {
			if a.Less(i, lt) { // smaller: swap it in front of the pivot block
				a.Swap(lt, i)
				lt++
				i++
				a.Range("pivot block", lt, i-1)
			} else if a.Less(lt, i) { // larger: swap it to the far end
				a.Swap(i, gt)
				gt--
			} else { // equal: the pivot block grows
				i++
				a.Range("pivot block", lt, i-1)
			}
		}
		for k := lt; k <= gt; k++ {
			a.Mark(k, "done")
		}
		a.Range("pivot block", 0, -1)
		sort(a, t, lo, lt-1)
		sort(a, t, gt+1, hi)
	} else if lo == hi {
		a.Mark(lo, "done")
	}
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	quicksort(t.Array("a", input.Get("values").Ints()), t)
}
