// Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.
package medianofmedians

import (
	"strconv"

	"algoviz"
)

// find returns the k-th smallest value, counting from k = 0 for the minimum.
// It rearranges a so that the answer is at index k. It requires 0 <= k < a.Len().
func find(a *algoviz.Array, t *algoviz.Tracer, k int) int {
	t.Set("k", k)
	a.Pointer("k", k)
	selectRange(a, t, 0, a.Len()-1, k)
	a.Range("search", k, k)
	answer := a.Get(k)
	a.Mark(k, "path")
	return answer
}

// selectRange rearranges a[lo..hi] so that a[k] holds the value that sorting the range would put there.
func selectRange(a *algoviz.Array, t *algoviz.Tracer, lo, hi, k int) {
	t.Enter("select", "lo", lo, "hi", hi, "k", k)
	a.Range("search", lo, hi)
	if hi-lo < 5 {
		insertionSort(a, lo, hi)
	} else {
		pivot := medianOfGroupMedians(a, t, lo, hi)
		a.Range("search", lo, hi)
		lt, gt := partition(a, lo, hi, pivot)
		t.Note("Pivot " + strconv.Itoa(a.Peek(lt)) + ": " + strconv.Itoa(lt-lo) + " of the " + strconv.Itoa(hi-lo+1) +
			" values are smaller and " + strconv.Itoa(hi-gt) + " are larger")
		if k < lt {
			selectRange(a, t, lo, lt-1, k)
		} else if k > gt {
			selectRange(a, t, gt+1, hi, k)
		}
	}
	t.Exit()
}

// medianOfGroupMedians finds a pivot for a[lo..hi] that is certain to be near the middle and returns its index.
func medianOfGroupMedians(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) int {
	// Sort each group of five (the last may be shorter): its median is then its middle value.
	for start := lo; start <= hi; start += 5 {
		end := min(start+4, hi)
		a.Range("group", start, end)
		insertionSort(a, start, end)
		a.Mark((start+end)/2, "active")
	}
	a.Range("group", 0, -1)
	// Gather the medians at the front of the range.
	count := 0
	for start := lo; start <= hi; start += 5 {
		median := (start + min(start+4, hi)) / 2
		a.Mark(median, "idle")
		a.Swap(lo+count, median)
		count++
	}
	a.Range("row of medians", lo, lo+count-1)
	// Their median is found by this same algorithm, on a fifth as many values.
	middle := lo + (count-1)/2
	selectRange(a, t, lo, lo+count-1, middle)
	if count > 5 { // that call partitioned: its marks are true of the medians, not of this range
		for i := lo; i < lo+count; i++ {
			a.Mark(i, "idle")
		}
	}
	a.Range("row of medians", 0, -1)
	return middle
}

// partition splits a[lo..hi] three ways around the value at index pivot: afterwards a[lo..lt-1] is smaller
// than the pivot, a[lt..gt] equals it, and a[gt+1..hi] is larger. It returns lt and gt.
func partition(a *algoviz.Array, lo, hi, pivot int) (int, int) {
	a.Swap(pivot, hi) // park the pivot at the end while the others are split
	a.Mark(hi, "pivot")
	// Throughout the loop:
	//   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
	lt := lo
	i := lo
	gt := hi - 1
	for i <= gt {
		if a.Less(i, hi) {
			a.Swap(lt, i)
			lt++
			i++
		} else if a.Less(hi, i) {
			a.Swap(i, gt)
			gt--
		} else {
			i++
		}
	}
	gt++
	a.Swap(gt, hi) // the pivot joins the values equal to it
	a.Mark(hi, "idle")
	for j := lt; j <= gt; j++ {
		a.Mark(j, "done")
	}
	return lt, gt
}

// insertionSort sorts a[lo..hi], at most five values.
func insertionSort(a *algoviz.Array, lo, hi int) {
	for i := lo + 1; i <= hi; i++ {
		for j := i; j > lo && a.Less(j, j-1); j-- {
			a.Swap(j-1, j)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	find(t.Array("a", input.Get("values").Ints()), t, input.Get("k").Int())
}
