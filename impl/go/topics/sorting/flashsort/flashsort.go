// Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
// into its class's block by following cycles, then finish with insertion sort.
package flashsort

import (
	"strconv"

	"algoviz"
)

// sort sorts a into rising order with m = classes.Cols() classes. Row 0 of `classes` counts the values in
// each class; row 1 then holds the end of each class's block, which moves down as the block fills.
func sort(a *algoviz.Array, classes *algoviz.Grid, t *algoviz.Tracer) {
	n := a.Len()
	m := classes.Cols()
	if n < 2 {
		return
	}
	// 1. Find the smallest and the largest value.
	loAt := 0
	hiAt := 0
	a.Pointer("min", 0)
	a.Pointer("max", 0)
	for i := 1; i < n; i++ {
		if a.Less(i, loAt) {
			loAt = i
			a.Pointer("min", i)
		}
		if a.Less(hiAt, i) {
			hiAt = i
			a.Pointer("max", i)
		}
	}
	low := a.Get(loAt)
	high := a.Get(hiAt)
	a.Pointer("min", -1)
	a.Pointer("max", -1)
	if low == high {
		t.Note("Every value is the same: nothing to do")
		return
	}

	// 2. Count the values in each class.
	t.Note("Class of v = " + strconv.Itoa(m-1) + " * (v - " + strconv.Itoa(low) + ") / (" + strconv.Itoa(high) +
		" - " + strconv.Itoa(low) + "), rounded down")
	for c := 0; c < m; c++ {
		classes.Set(0, c, 0)
	}
	for i := 0; i < n; i++ {
		value := a.Get(i)
		c := klass(value, m, low, high)
		count := classes.Get(0, c)
		classes.Set(0, c, count+1)
	}
	// 3. Prefix sums: the block for class k ends just before position end[k].
	t.Note("Add up the counts: each class's block ends where the next one begins")
	total := 0
	for c := 0; c < m; c++ {
		count := classes.Get(0, c)
		total += count
		classes.Set(1, c, total)
	}
	// 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
	//    and carry on until the cycle comes back to where it started.
	t.Note("Move each value into its class's block, carrying the value it displaces onwards")
	a.Swap(0, hiAt) // the maximum goes first, so the first cycle starts from a value of class m - 1
	moves := 0
	start := 0
	k := m - 1
	for moves < n-1 {
		// A position at or past the end of its value's block has been filled already: move on to one that is not.
		for start > classes.Value(1, k)-1 {
			start++
			k = klass(a.Get(start), m, low, high)
		}
		a.Pointer("cycle", start)
		flash := a.Get(start)
		for start != classes.Value(1, k) {
			t.Set("carrying", flash)
			k = klass(flash, m, low, high)
			slot := classes.Get(1, k) - 1
			classes.Set(1, k, slot)
			a.Pointer("slot", slot)
			held := a.Get(slot)
			a.Set(slot, flash)
			flash = held
			moves++
		}
		t.Set("carrying", nil) // the cycle closed: the value left in hand was the one it started from
		a.Pointer("slot", -1)
	}
	a.Pointer("cycle", -1)
	// 5. Each value is now in its class's block; insertion sort puts each block in order.
	t.Note("Every value is in its class's block: insertion sort finishes the job")
	for i := 1; i < n; i++ {
		a.Range("insertion sort", 0, i)
		j := i
		for j > 0 && a.Less(j, j-1) {
			a.Swap(j-1, j)
			j--
		}
	}
	a.Range("insertion sort", 0, -1)
	for i := 0; i < n; i++ {
		a.Mark(i, "done")
	}
}

// klass is linear interpolation: the minimum is in class 0, the maximum in class m - 1.
func klass(value, m, low, high int) int {
	return (m - 1) * (value - low) / (high - low)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	m := input.Get("classes").Int()
	a := t.Array("a", input.Get("values").Ints())
	cols := []string{}
	for k := 0; k < m; k++ {
		cols = append(cols, strconv.Itoa(k))
	}
	sort(a, t.Table("classes", []string{"count", "end"}, cols), t)
}
