// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
package introsort

import (
	"strconv"

	"algoviz"
)

const small = 5 // a range shorter than this is finished by insertion sort; libraries use 16 to 32

func introsort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	limit := 2 * floorLog2(n) // balanced quicksort needs about log2(n) levels; twice that means it is going badly
	t.Set("depth limit", limit)
	sort(a, t, 0, n-1, 0, limit)
	a.Range("subarray", 0, -1)
}

func sort(a *algoviz.Array, t *algoviz.Tracer, lo, hi, depth, limit int) {
	t.Enter("sort", "lo", lo, "hi", hi, "depth", depth)
	a.Range("subarray", lo, hi)
	if hi-lo+1 < small {
		insertionSort(a, lo, hi)
	} else if depth == limit {
		t.Note("Depth " + strconv.Itoa(depth) + " is the limit: quicksort stops here and heapsort finishes positions " +
			strconv.Itoa(lo) + " to " + strconv.Itoa(hi))
		heapsort(a, lo, hi)
	} else {
		p := partition(a, lo, hi)
		sort(a, t, lo, p-1, depth+1, limit)
		sort(a, t, p+1, hi, depth+1, limit)
	}
	t.Exit()
}

// partition partitions a[lo..hi] around the median of its first, middle and last values; it returns the
// pivot's index.
func partition(a *algoviz.Array, lo, hi int) int {
	mid := lo + (hi-lo)/2
	// Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
	if a.Less(mid, lo) {
		a.Swap(lo, mid)
	}
	if a.Less(hi, lo) {
		a.Swap(lo, hi)
	}
	if a.Less(hi, mid) {
		a.Swap(mid, hi)
	}
	a.Swap(mid, hi-1) // park the pivot beside the last value while the rest is partitioned
	a.Mark(hi-1, "pivot")
	i := lo + 1
	for j := lo + 1; j < hi-1; j++ {
		if a.Less(j, hi-1) {
			a.Swap(i, j)
			i++
		}
	}
	a.Mark(hi-1, "idle")
	a.Swap(i, hi-1)
	a.Mark(i, "done")
	return i
}

// insertionSort sorts a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
func insertionSort(a *algoviz.Array, lo, hi int) {
	for i := lo + 1; i <= hi; i++ {
		j := i
		for j > lo && a.Less(j, j-1) {
			a.Swap(j-1, j)
			j--
		}
	}
	for i := lo; i <= hi; i++ {
		a.Mark(i, "done")
	}
}

// heapsort sorts a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest
// to the end.
func heapsort(a *algoviz.Array, lo, hi int) {
	n := hi - lo + 1
	a.Range("heap", lo, hi)
	for i := n/2 - 1; i >= 0; i-- {
		siftDown(a, lo, i, n)
	}
	for end := n - 1; end > 0; end-- {
		a.Swap(lo, lo+end)
		a.Mark(lo+end, "done")
		a.Range("heap", lo, lo+end-1)
		siftDown(a, lo, 0, end)
	}
	a.Range("heap", 0, -1)
	a.Mark(lo, "done")
}

// siftDown lets the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its
// root at lo.
func siftDown(a *algoviz.Array, lo, i, n int) {
	for 2*i+1 < n {
		child := 2*i + 1
		if child+1 < n && a.Less(lo+child, lo+child+1) {
			child++ // the larger of the two children
		}
		if !a.Less(lo+i, lo+child) {
			break
		}
		a.Swap(lo+i, lo+child)
		i = child
	}
}

// floorLog2 returns the largest k with 2^k <= n, and 0 when n is 0.
func floorLog2(n int) int {
	k := 0
	for n > 1 {
		n /= 2
		k++
	}
	return k
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	introsort(t.Array("a", input.Get("values").Ints()), t)
}
