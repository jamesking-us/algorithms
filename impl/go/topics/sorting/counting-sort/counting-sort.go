// Counting sort: sort small non-negative integers without comparing them.
package countingsort

import "algoviz"

// sort sorts a, whose values must all be integers in 0..k.
func sort(a *algoviz.Array, t *algoviz.Tracer, k int) {
	n := a.Len()
	count := t.Array("count", make([]int, k+1))
	output := t.Array("output", make([]int, n))

	t.Note("Count how many times each value occurs")
	for i := 0; i < n; i++ {
		v := a.Get(i)
		count.Set(v, count.Get(v)+1)
	}

	t.Note("Turn each count into the position where that value's block starts")
	start := 0
	for v := 0; v <= k; v++ {
		occurrences := count.Get(v)
		count.Set(v, start)
		start += occurrences
	}

	t.Note("Place each value at the next free position of its block")
	for i := 0; i < n; i++ {
		v := a.Get(i)
		position := count.Get(v)
		output.Set(position, v)
		output.Mark(position, "done")
		count.Set(v, position+1)
	}

	t.Note("Copy the sorted values back")
	for i := 0; i < n; i++ {
		a.Set(i, output.Get(i))
		a.Mark(i, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	largest := 0
	for _, value := range input.Get("values").Ints() {
		largest = max(largest, value)
	}
	sort(t.Array("a", input.Get("values").Ints()), t, largest)
}
