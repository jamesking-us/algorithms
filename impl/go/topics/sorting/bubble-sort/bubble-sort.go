// Bubble sort, stopping early when a pass makes no swap.
package bubblesort

import "algoviz"

func bubbleSort(a *algoviz.Array) {
	end := a.Len() - 1 // everything after end is in its final position
	swapped := true
	for end > 0 && swapped {
		swapped = false
		for j := 0; j < end; j++ {
			if a.Less(j+1, j) {
				a.Swap(j, j+1)
				swapped = true
			}
		}
		a.Mark(end, "done")
		end--
	}
	for i := end; i >= 0; i-- { // no swap in the last pass: the rest is in order too
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	bubbleSort(t.Array("a", input.Get("values").Ints()))
}
