// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
package fisheryatesshuffle

import "algoviz"

// shuffle shuffles the array in place so that every ordering is equally likely.
func shuffle(a *algoviz.Array, prng *algoviz.Prng) {
	for i := a.Len() - 1; i > 0; i-- {
		a.Range("unshuffled part", 0, i)
		j := prng.NextInt(i + 1) // any position of the unshuffled part, i itself included
		a.Pointer("j", j)
		a.Swap(i, j)
		a.Mark(i, "done")
	}
	a.Range("unshuffled part", 0, -1)
	a.Pointer("j", -1)
	if a.Len() > 0 {
		a.Mark(0, "done") // the one value left has nowhere else to go
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shuffle(t.Array("a", input.Get("values").Ints()), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
