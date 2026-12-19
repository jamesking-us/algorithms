// Meet in the middle: subset sum by listing the sums of each half and matching them up.
package meetinthemiddle

import (
	"strconv"
	"strings"

	"algoviz"
)

// subsetSums fills sums with the sum of every subset of values[lo .. hi - 1], in no particular
// order.
//
// Entry mask is the subset that holds values[lo + k] exactly when bit k of mask is set.
func subsetSums(values *algoviz.Array, lo, hi int, sums *algoviz.Array) {
	sums.Set(0, 0)
	size := 1
	for k := 0; k < hi-lo; k++ {
		values.Pointer("item", lo+k)
		value := values.Get(lo + k)
		for mask := 0; mask < size; mask++ { // every subset so far, now with the item added
			total := sums.Get(mask)
			sums.Set(size+mask, total+value)
		}
		size *= 2
	}
	values.Pointer("item", -1)
}

// sortedSubsetSums fills sums with the sum of every subset of values[lo .. hi - 1], in increasing
// order.
//
// masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
func sortedSubsetSums(values *algoviz.Array, lo, hi int, sums *algoviz.Array, masks []int) {
	sums.Set(0, 0)
	masks[0] = 0
	size := 1
	for k := 0; k < hi-lo; k++ {
		values.Pointer("item", lo+k)
		value := values.Get(lo + k)
		// The old sums, and the old sums plus the item, are two sorted lists. Merge them from
		// the back, so that no old sum is overwritten before it is read.
		i := size - 1
		j := size - 1
		for out := 2*size - 1; out >= 0; out-- {
			if j < 0 {
				break // the old sums that are left are already in place
			}
			withItem := sums.Get(j) + value
			if i >= 0 {
				without := sums.Get(i)
				if without > withItem {
					sums.Set(out, without)
					masks[out] = masks[i]
					i--
					continue
				}
			}
			sums.Set(out, withItem)
			masks[out] = masks[j] | (1 << k)
			j--
		}
		size *= 2
	}
	values.Pointer("item", -1)
}

// find binary searches the sorted sums for need; it returns its index or -1.
func find(sums *algoviz.Array, need int) int {
	lo := 0
	hi := sums.Len() - 1
	for lo <= hi {
		mid := lo + (hi-lo)/2
		sums.Pointer("mid", mid)
		value := sums.Get(mid)
		if value == need {
			return mid
		}
		if value < need {
			lo = mid + 1
		} else {
			hi = mid - 1
		}
	}
	sums.Pointer("mid", -1)
	return -1
}

// chosen returns the indices that a subset mask of the half starting at lo picks.
func chosen(lo, mask int) []int {
	var picked []int
	for k := 0; mask > 0; k++ {
		if mask%2 == 1 {
			picked = append(picked, lo+k)
		}
		mask /= 2
	}
	return picked
}

// subsetSum reports whether there is a subset of values that adds up to target.
func subsetSum(values *algoviz.Array, t *algoviz.Tracer, target int) bool {
	t.Set("target", target)
	n := values.Len()
	half := n / 2
	values.Range("left half", 0, half-1)
	values.Range("right half", half, n-1)
	t.Set("brute force sums", 1<<n)
	t.Set("sums listed", (1<<half)+(1<<(n-half)))

	left := t.Array("left sums", make([]int, 1<<half))
	subsetSums(values, 0, half, left)
	right := t.Array("right sums", make([]int, 1<<(n-half)))
	rightSubsets := make([]int, right.Len())
	sortedSubsetSums(values, half, n, right, rightSubsets)

	// For each left sum, the right half must supply exactly what is missing.
	for i := 0; i < left.Len(); i++ {
		left.Pointer("i", i)
		need := target - left.Get(i)
		t.Set("need", need)
		j := find(right, need)
		if j >= 0 {
			left.Mark(i, "path")
			right.Mark(j, "path")
			picked := chosen(0, i)
			picked = append(picked, chosen(half, rightSubsets[j])...)
			var subset []string
			for _, index := range picked {
				values.Mark(index, "path")
				subset = append(subset, strconv.Itoa(values.Peek(index)))
			}
			if len(picked) == 0 {
				t.Set("subset", "empty")
			} else {
				t.Set("subset", strings.Join(subset, " + "))
			}
			return true
		}
		left.Mark(i, "rejected")
	}
	left.Pointer("i", -1)
	t.Note("No left sum has its partner on the right: no subset adds up to the target")
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	subsetSum(t.Array("values", input.Get("values").Ints()), t, input.Get("target").Int())
}
