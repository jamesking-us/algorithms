// Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
// whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.
package batcheroddevenmergesort

import (
	"strconv"

	"algoviz"
)

// sort sorts a, whose length must be a power of two.
func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	stages := 0 // log2(n)
	for (2 << stages) <= n {
		stages++
	}
	t.Set("comparators", ((stages*stages-stages+4)<<stages)/4-1) // depends on n alone
	for width := 1; width < n; width *= 2 {
		// Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
		for gap := width; gap >= 1; gap /= 2 {
			// One layer: every comparator joins positions `gap` apart, and no two share a position,
			// so a circuit could do them all at once.
			if gap == width {
				t.Note("Merge runs of " + strconv.Itoa(width) + " into runs of " + strconv.Itoa(2*width) +
					": first compare each value with the one " + strconv.Itoa(gap) + " further on")
			} else {
				t.Note("Next layer: compare values " + strconv.Itoa(gap) + " apart; the first and last " + strconv.Itoa(gap) +
					" of each run of " + strconv.Itoa(2*width) + " sit it out")
			}
			block := -1
			for start := gap % width; start < n-gap; start += 2 * gap {
				for i := 0; i < min(gap, n-start-gap); i++ {
					lo := start + i
					hi := start + i + gap
					if lo/(2*width) == hi/(2*width) { // both inside the same pair of runs
						if block != lo/(2*width) {
							block = lo / (2 * width)
							a.Range("merge", block*2*width, block*2*width+2*width-1)
						}
						compareExchange(a, lo, hi)
					}
				}
			}
		}
	}
	if n > 1 {
		a.Range("merge", 0, -1)
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

// compareExchange is one comparator, for i < j: put the smaller of a[i] and a[j] first.
func compareExchange(a *algoviz.Array, i, j int) {
	if a.Less(j, i) {
		a.Swap(i, j)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
