// Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones.
package cocktailshakersort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	start := 0
	end := a.Len() - 1 // everything outside start..end is in its final position
	passes := 0
	for start < end {
		a.Range("unsorted", start, end)
		swapped := false
		for j := start; j < end; j++ { // left to right: carry the largest value to the end
			if a.Less(j+1, j) {
				a.Swap(j, j+1)
				swapped = true
			}
		}
		a.Mark(end, "done")
		end--
		passes++
		t.Set("passes", passes)
		if !swapped || start == end {
			break
		}

		a.Range("unsorted", start, end)
		swapped = false
		for j := end; j > start; j-- { // right to left: carry the smallest value to the start
			if a.Less(j, j-1) {
				a.Swap(j-1, j)
				swapped = true
			}
		}
		a.Mark(start, "done")
		start++
		passes++
		t.Set("passes", passes)
		if !swapped {
			break
		}
	}
	a.Range("unsorted", 0, -1)
	for i := start; i <= end; i++ { // no swap in the last pass: the rest is in order too
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
