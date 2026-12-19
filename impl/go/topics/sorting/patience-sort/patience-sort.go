// Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.
package patiencesort

import (
	"strconv"

	"algoviz"
)

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	n := a.Len()
	piles := t.Buckets("piles", n) // never more piles than values; the top of a pile is its last entry
	count := deal(a, piles, t)
	merge(a, piles, count, t)
}

// deal puts each value on the leftmost pile whose top is at least as large. It returns the number of piles.
func deal(a *algoviz.Array, piles *algoviz.Buckets, t *algoviz.Tracer) int {
	n := a.Len()
	count := 0
	topFrom := make([]int, n) // for each pile, the position in a of the value now on top
	before := make([]int, n)  // for each position, the top of the pile to the left when its value was dealt
	for i := range n {
		topFrom[i] = -1
		before[i] = -1
	}
	t.Note("Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile")
	for i := 0; i < n; i++ {
		a.Pointer("next", i)
		value := a.Get(i)
		// Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
		lo := 0
		hi := count
		for lo < hi {
			mid := (lo + hi) / 2
			top := piles.Key(mid, piles.Size(mid)-1)
			if top < value {
				lo = mid + 1
			} else {
				hi = mid
			}
		}
		piles.Put(lo, value)
		a.Mark(i, "visited")
		if lo > 0 {
			before[i] = topFrom[lo-1]
		} else {
			before[i] = -1
		}
		topFrom[lo] = i
		if lo == count {
			count++
			t.Set("pile count", count)
		}
	}
	a.Pointer("next", -1)
	if count > 0 {
		// Following "the top to the left" back from the last pile spells out an increasing subsequence.
		t.Note("Piles: " + strconv.Itoa(count) + ", the length of the longest increasing subsequence; one is marked")
		i := topFrom[count-1]
		for i >= 0 {
			a.Mark(i, "path")
			i = before[i]
		}
	}
	return count
}

// merge writes the values back smallest first. Every pile is sorted with its smallest value on top.
func merge(a *algoviz.Array, piles *algoviz.Buckets, count int, t *algoviz.Tracer) {
	if count == 0 {
		return
	}
	t.Note("Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it")
	tops := t.PriorityQueue("pile tops") // entries are piles, ordered by their tops
	for p := 0; p < count; p++ {
		top := piles.Key(p, piles.Size(p)-1)
		tops.Push(p, float64(top))
	}
	for k := 0; k < a.Len(); k++ {
		p := tops.Pop()
		size := piles.Size(p)
		value := piles.PeekKey(p, size-1)
		piles.Remove(p, size-1)
		a.Set(k, value)
		a.Mark(k, "done")
		if size > 1 {
			top := piles.Key(p, size-2)
			tops.Push(p, float64(top))
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
