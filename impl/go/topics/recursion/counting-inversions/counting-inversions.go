// Counting inversions: merge sort that also counts the pairs it finds out of order.
package countinginversions

import "algoviz"

// counter sorts an array by merge sort, adding up the inversions each merge uncovers.
type counter struct {
	a     *algoviz.Array
	aux   *algoviz.Array // scratch space: each merge overwrites the part it uses
	t     *algoviz.Tracer
	total int // inversions found so far
}

func newCounter(a *algoviz.Array, t *algoviz.Tracer) *counter {
	return &counter{a: a, aux: t.Array("aux", a.Values()), t: t}
}

// sort sorts a[lo..hi], counting the inversions inside it.
func (c *counter) sort(lo, hi int) {
	c.t.Enter("sort", "lo", lo, "hi", hi)
	if lo < hi {
		mid := (lo + hi) / 2
		c.sort(lo, mid)
		c.sort(mid+1, hi)
		c.merge(lo, mid, hi)
	}
	c.t.Exit()
}

// merge merges the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them
// that are out of order.
func (c *counter) merge(lo, mid, hi int) {
	a, aux := c.a, c.aux
	a.Range("subarray", lo, hi)
	aux.Range("left run", lo, mid)
	aux.Range("right run", mid+1, hi)
	for k := lo; k <= hi; k++ {
		aux.Set(k, a.Get(k))
	}
	i := lo
	j := mid + 1
	before := c.total
	for k := lo; k <= hi; k++ {
		if i > mid || (j <= hi && aux.Less(j, i)) {
			if i <= mid {
				// The right value is smaller than every value still waiting in the left run.
				// It stood behind each of them, so each one makes an inversion with it.
				aux.Range("greater and before it", i, mid)
				c.total += mid - i + 1
				c.t.Set("inversions", c.total)
			}
			a.Set(k, aux.Get(j))
			j++
		} else {
			a.Set(k, aux.Get(i))
			i++
		}
	}
	if c.total > before {
		aux.Range("greater and before it", 0, -1)
	}
}

// count sorts a and returns the number of pairs i < j with a[i] > a[j] it had before.
func count(a *algoviz.Array, t *algoviz.Tracer) int {
	c := newCounter(a, t)
	t.Set("inversions", 0)
	c.sort(0, a.Len()-1)
	a.Range("subarray", 0, -1)
	c.aux.Range("left run", 0, -1)
	c.aux.Range("right run", 0, -1)
	return c.total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	count(t.Array("values", input.Get("values").Ints()), t)
}
