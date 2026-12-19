// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
package bucketsort

import (
	"strconv"

	"algoviz"
)

// sort sorts a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width.
func sort(a *algoviz.Array, t *algoviz.Tracer, count, limit int) {
	n := a.Len()
	buckets := t.Buckets("buckets", count)

	t.Note("Scatter: each value goes into the bucket that covers its part of the range")
	for i := 0; i < n; i++ {
		v := a.Get(i)
		b := v * count / limit
		t.Set("bucket", "floor("+strconv.Itoa(v)+" * "+strconv.Itoa(count)+" / "+strconv.Itoa(limit)+") = "+strconv.Itoa(b))
		buckets.Put(b, v)
	}

	t.Note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion")
	start := 0 // where the current bucket's values begin in the array
	for b := 0; b < count; b++ {
		size := buckets.Size(b)
		if size == 0 {
			continue
		}
		end := start + size - 1
		a.Range("bucket", start, end)
		for i := start; i <= end; i++ {
			v := buckets.PeekKey(b, 0)
			buckets.Remove(b, 0)
			a.Set(i, v)
		}
		insertionSort(a, start, end)
		for i := start; i <= end; i++ {
			a.Mark(i, "done")
		}
		start = end + 1
	}
	if n > 0 {
		a.Range("bucket", 0, -1)
	}
}

// insertionSort sorts a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
func insertionSort(a *algoviz.Array, lo, hi int) {
	for i := lo + 1; i <= hi; i++ {
		j := i
		for j > lo && a.Less(j, j-1) {
			a.Swap(j, j-1)
			j--
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t, input.Get("buckets").Int(), input.Get("limit").Int())
}
