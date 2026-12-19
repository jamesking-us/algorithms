// Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.
package pancakesort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	flips := 0
	t.Set("flips", flips)
	for size := a.Len(); size > 1; size-- { // a[size..] is sorted and final
		a.Range("stack", 0, size-1)
		largest := 0
		a.Pointer("largest", largest)
		for i := 1; i < size; i++ {
			if a.Less(largest, i) {
				largest = i
				a.Pointer("largest", largest)
			}
		}
		a.Pointer("largest", -1)
		if largest != size-1 {
			if largest != 0 {
				flip(a, largest) // the largest value to the front...
				flips++
				t.Set("flips", flips)
			}
			flip(a, size-1) // ...and from there to the end of the stack
			flips++
			t.Set("flips", flips)
		}
		a.Mark(size-1, "done")
	}
	a.Range("stack", 0, -1)
	if a.Len() > 0 {
		a.Mark(0, "done")
	}
}

// flip reverses a[0..k], the only move allowed: a spatula under pancake k turns over everything above it.
func flip(a *algoviz.Array, k int) {
	a.Range("flip", 0, k)
	i := 0
	j := k
	for i < j {
		a.Swap(i, j)
		i++
		j--
	}
	a.Range("flip", 0, -1)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
