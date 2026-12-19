// Bogosort: shuffle the values at random until they happen to come out in order.
package bogosort

import (
	"strconv"

	"algoviz"
)

// sort shuffles a until it is sorted, giving up after maxShuffles shuffles. It returns whether it is sorted.
func sort(a *algoviz.Array, prng *algoviz.Prng, t *algoviz.Tracer, maxShuffles int) bool {
	shuffles := 0
	for !isSorted(a) {
		if shuffles == maxShuffles {
			t.Note("Still not sorted after " + strconv.Itoa(maxShuffles) + " shuffles: giving up")
			return false
		}
		shuffle(a, prng)
		shuffles++
		t.Set("shuffles", shuffles)
	}
	for i := 0; i < a.Len(); i++ {
		a.Mark(i, "done")
	}
	return true
}

// isSorted reports whether every value is at most the one after it. It stops at the first pair out of order.
func isSorted(a *algoviz.Array) bool {
	for i := 0; i < a.Len()-1; i++ {
		if a.Less(i+1, i) {
			return false
		}
	}
	return true
}

// shuffle is Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i.
func shuffle(a *algoviz.Array, prng *algoviz.Prng) {
	for i := a.Len() - 1; i > 0; i-- {
		j := prng.NextInt(i + 1)
		if j != i {
			a.Swap(i, j)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), algoviz.NewPrng(uint64(input.Get("seed").Int())), t,
		input.Get("max_shuffles").Int())
}
