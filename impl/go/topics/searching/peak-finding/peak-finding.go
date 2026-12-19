// Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row
// of values or, column by column, in a grid.
package peakfinding

import (
	"fmt"

	"algoviz"
)

// findPeak returns an index i with a[i] >= a[i - 1] and a[i] >= a[i + 1] (a missing neighbour
// counts as smaller).
func findPeak(a *algoviz.Array, t *algoviz.Tracer) int {
	lo := 0
	hi := a.Len() - 1
	a.Range("search", lo, hi)
	for lo < hi {
		mid := lo + (hi-lo)/2
		a.Pointer("mid", mid)
		if a.Less(mid, mid+1) {
			// Uphill to the right: walking right from mid must reach a peak before the end.
			t.Note(fmt.Sprintf("a[%d] < a[%d]: the slope rises, so a peak lies to the right", mid, mid+1))
			for i := lo; i <= mid; i++ {
				a.Mark(i, "rejected")
			}
			lo = mid + 1
		} else {
			// Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
			t.Note(fmt.Sprintf("a[%d] >= a[%d]: the slope falls, so a peak lies at %d or to its left",
				mid, mid+1, mid))
			for i := mid + 1; i <= hi; i++ {
				a.Mark(i, "rejected")
			}
			hi = mid
		}
		a.Range("search", lo, hi)
	}
	a.Pointer("mid", -1)
	a.Mark(lo, "path")
	return lo
}

// findPeak2d returns the row and column of a cell whose value is no smaller than the four cells
// around it.
func findPeak2d(m *algoviz.Grid, t *algoviz.Tracer) (int, int) {
	lo := 0
	hi := m.Cols() - 1
	for {
		mid := lo + (hi-lo)/2
		t.Set("column", mid)
		// The largest value in the middle column is no smaller than anything above or below it.
		best := 0
		top := m.Get(0, mid)
		for r := 1; r < m.Rows(); r++ {
			value := m.Get(r, mid)
			if value > top {
				best = r
				top = value
			}
		}
		m.Mark(best, mid, "active")
		left := top
		if mid > 0 {
			left = m.Get(best, mid-1)
		}
		if left > top {
			t.Note(fmt.Sprintf("%d on the left beats the column's largest, %d: a peak lies in the columns to the left",
				left, top))
			for c := mid; c <= hi; c++ {
				for r := 0; r < m.Rows(); r++ {
					m.Mark(r, c, "rejected")
				}
			}
			hi = mid - 1
			continue
		}
		right := top
		if mid < m.Cols()-1 {
			right = m.Get(best, mid+1)
		}
		if right > top {
			t.Note(fmt.Sprintf("%d on the right beats the column's largest, %d: a peak lies in the columns to the right",
				right, top))
			for c := lo; c <= mid; c++ {
				for r := 0; r < m.Rows(); r++ {
					m.Mark(r, c, "rejected")
				}
			}
			lo = mid + 1
			continue
		}
		t.Note(fmt.Sprintf("%d is the largest in its column and no smaller than its left and right neighbours: a peak",
			top))
		m.Mark(best, mid, "path")
		return best, mid
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("values") {
		findPeak(t.Array("a", input.Get("values").Ints()), t)
	} else {
		findPeak2d(t.Grid("heights", input.Get("heights")), t)
	}
}
