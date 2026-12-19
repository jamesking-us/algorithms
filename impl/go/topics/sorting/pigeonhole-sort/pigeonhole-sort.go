// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
package pigeonholesort

import (
	"strconv"

	"algoviz"
)

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	if n == 0 {
		return
	}
	t.Note("Find the smallest and largest values: the range decides how many holes there are")
	smallest := a.Get(0)
	largest := smallest
	for i := 1; i < n; i++ {
		v := a.Get(i)
		smallest = min(smallest, v)
		largest = max(largest, v)
	}
	t.Set("min", smallest)
	t.Set("max", largest)
	// Hole h is for the value smallest + h, and is headed by that value.
	var values []string
	for h := 0; h <= largest-smallest; h++ {
		values = append(values, strconv.Itoa(smallest+h))
	}
	holes := t.Buckets("holes", largest-smallest+1, values...)

	t.Note("Drop each value into its hole")
	for i := 0; i < n; i++ {
		v := a.Get(i)
		h := v - smallest
		t.Set("hole", h)
		holes.Put(h, v)
	}
	t.Set("hole", nil)

	t.Note("Visit the holes in order and take the values out, first in first out")
	k := 0
	for h := 0; h < holes.Count(); h++ {
		holes.Probe(h)
		for holes.Size(h) > 0 {
			v := holes.PeekKey(h, 0)
			holes.Remove(h, 0)
			a.Set(k, v)
			a.Mark(k, "done")
			k++
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
