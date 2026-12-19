// Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.
package bitonicsort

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
	t.Set("comparators", n*stages*(stages+1)/4) // the size of the network: it depends on n alone
	size := 2
	for stage := 1; stage <= stages; stage++ {
		if size < n {
			t.Note("Stage " + strconv.Itoa(stage) + ": merge bitonic sequences of length " + strconv.Itoa(size) +
				", into rising and falling order in turn")
		} else {
			t.Note("Stage " + strconv.Itoa(stage) + ": merge the bitonic sequence of length " + strconv.Itoa(size) + " into rising order")
		}
		for lo := 0; lo < n; lo += size {
			// Neighbouring blocks are sorted in opposite directions, so that together they rise and
			// then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
			bitonicMerge(a, lo, size, lo/size%2 == 0)
		}
		size *= 2
	}
	if n > 1 {
		a.Range("bitonic sequence", 0, -1)
	}
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

// bitonicMerge sorts a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order.
func bitonicMerge(a *algoviz.Array, lo, size int, rising bool) {
	a.Range("bitonic sequence", lo, lo+size-1)
	for half := size / 2; half >= 1; half /= 2 {
		// Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
		// bitonic again, and no value is on the wrong side of the boundary between two stretches.
		for start := lo; start < lo+size; start += 2 * half {
			for i := start; i < start+half; i++ {
				compareExchange(a, i, i+half, rising)
			}
		}
	}
}

// compareExchange is one comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger
// first if not.
func compareExchange(a *algoviz.Array, i, j int, rising bool) {
	if rising {
		if a.Less(j, i) {
			a.Swap(i, j)
		}
	} else {
		if a.Less(i, j) {
			a.Swap(i, j)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
