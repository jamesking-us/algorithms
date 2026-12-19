// Quickselect: the value that sorting would put at index k, without sorting everything.
package quickselect

import "algoviz"

// selectKth returns the k-th smallest value, counting from k = 0 for the minimum.
// It rearranges a so that the answer is at index k. It requires 0 <= k < a.Len().
func selectKth(a *algoviz.Array, t *algoviz.Tracer, k int) int {
	t.Set("k", k)
	a.Pointer("k", k)
	lo := 0
	hi := a.Len() - 1
	for lo < hi {
		a.Range("search", lo, hi)
		p := partition(a, lo, hi)
		if p == k {
			break
		}
		if k < p {
			hi = p - 1
		} else {
			lo = p + 1
		}
	}
	a.Range("search", k, k)
	answer := a.Get(k)
	a.Mark(k, "path")
	return answer
}

// partition moves everything smaller than the pivot to its left and returns the pivot's index.
func partition(a *algoviz.Array, lo, hi int) int {
	a.Mark(hi, "pivot")
	i := lo
	for j := lo; j < hi; j++ {
		if a.Less(j, hi) {
			a.Swap(i, j)
			i++
		}
	}
	a.Swap(i, hi)
	a.Mark(i, "done")
	return i
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	selectKth(t.Array("a", input.Get("values").Ints()), t, input.Get("k").Int())
}
