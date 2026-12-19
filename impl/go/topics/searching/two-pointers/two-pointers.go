// Two pointers: find two values in a sorted array that add up to a target.
package twopointers

import "algoviz"

// pairWithSum returns indices left, right, left < right, with a[left] + a[right] == target.
// The array must be sorted. It returns -1, -1 if no such pair exists.
func pairWithSum(a *algoviz.Array, t *algoviz.Tracer, target int) (int, int) {
	t.Set("target", target)
	left := 0
	right := a.Len() - 1
	a.Pointer("left", left)
	a.Pointer("right", right)
	for left < right {
		total := a.Get(left)
		total += a.Get(right)
		t.Set("sum", total)
		if total == target {
			a.Mark(left, "path")
			a.Mark(right, "path")
			return left, right
		}
		if total < target {
			a.Mark(left, "rejected") // too small even with the largest value left
			left++
			a.Pointer("left", left)
		} else {
			a.Mark(right, "rejected") // too large even with the smallest value left
			right--
			a.Pointer("right", right)
		}
	}
	t.Note("The pointers met: no two values add up to the target")
	return -1, -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	pairWithSum(t.Array("a", input.Get("values").Ints()), t, input.Get("target").Int())
}
