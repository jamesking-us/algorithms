// The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up
// to k/2 values that cannot be the answer, until k is 1 or one array runs out.
package kthoftwosortedarrays

import (
	"fmt"
	"strconv"

	"algoviz"
)

// kthSmallest returns the k-th smallest value (k from 1) of the sorted arrays a and b together.
func kthSmallest(a, b *algoviz.Array, t *algoviz.Tracer, k int) int {
	i := 0 // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
	j := 0
	t.Set("k", k)
	a.Range("candidates", i, a.Len()-1)
	b.Range("candidates", j, b.Len()-1)
	for {
		if i == a.Len() {
			t.Note("a is used up: the answer is the " + ordinal(k) + " value left in b")
			b.Mark(j+k-1, "path")
			return b.Get(j + k - 1)
		}
		if j == b.Len() {
			t.Note("b is used up: the answer is the " + ordinal(k) + " value left in a")
			a.Mark(i+k-1, "path")
			return a.Get(i + k - 1)
		}
		if k == 1 {
			front := a.Get(i)
			other := b.Get(j)
			t.Note("k is 1: the answer is the smaller of the two front values")
			if front <= other {
				a.Mark(i, "path")
				return front
			}
			b.Mark(j, "path")
			return other
		}
		half := k / 2
		// Look k/2 values into each array, or at its last value if it is shorter.
		p := min(i+half, a.Len()) - 1
		q := min(j+half, b.Len()) - 1
		a.Pointer("probe", p)
		b.Pointer("probe", q)
		x := a.Get(p)
		y := b.Get(q)
		if x <= y {
			// Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them,
			// so a[p] and everything before it are among the k - 1 smallest and none of them is
			// the k-th.
			t.Note(fmt.Sprintf("%d <= %d: a[%d..%d] are all among the smallest %d; discard them",
				x, y, i, p, k-1))
			for s := i; s <= p; s++ {
				a.Mark(s, "rejected")
			}
			k -= p - i + 1
			i = p + 1
			a.Range("candidates", i, a.Len()-1)
		} else {
			t.Note(fmt.Sprintf("%d < %d: b[%d..%d] are all among the smallest %d; discard them",
				y, x, j, q, k-1))
			for s := j; s <= q; s++ {
				b.Mark(s, "rejected")
			}
			k -= q - j + 1
			j = q + 1
			b.Range("candidates", j, b.Len()-1)
		}
		t.Set("k", k)
		a.Pointer("probe", -1)
		b.Pointer("probe", -1)
	}
}

// ordinal writes 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
func ordinal(k int) string {
	if k%100 == 11 || k%100 == 12 || k%100 == 13 {
		return strconv.Itoa(k) + "th"
	}
	switch k % 10 {
	case 1:
		return strconv.Itoa(k) + "st"
	case 2:
		return strconv.Itoa(k) + "nd"
	case 3:
		return strconv.Itoa(k) + "rd"
	default:
		return strconv.Itoa(k) + "th"
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	a := t.Array("a", input.Get("a").Ints())
	b := t.Array("b", input.Get("b").Ints())
	kthSmallest(a, b, t, input.Get("k").Int())
}
