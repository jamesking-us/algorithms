// Linear search: look at every element in turn until the target turns up.
package linearsearch

import "algoviz"

// search returns the index of the first element equal to target, or -1 if there is none.
func search(a *algoviz.Array, t *algoviz.Tracer, target int) int {
	t.Set("target", target)
	for i := 0; i < a.Len(); i++ {
		a.Pointer("i", i)
		if a.Get(i) == target {
			a.Mark(i, "path")
			return i
		}
		a.Mark(i, "rejected")
	}
	a.Pointer("i", -1)
	t.Note("Every element was checked: the target is not in the array")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
