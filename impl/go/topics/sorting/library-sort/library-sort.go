// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
package librarysort

import (
	"strconv"

	"algoviz"
)

// sort sorts a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
// spread out again with a gap before each, so that later insertions find room nearby.
func sort(a *algoviz.Array, shelf *algoviz.Grid, t *algoviz.Tracer) {
	n := a.Len()
	full := make([]bool, shelf.Cols()) // which slots of the shelf hold a value
	end := 0                           // slots from `end` on are all empty
	shifts := 0                        // values moved one slot right to make room
	for i := 0; i < n; i++ {
		if i > 0 && (i&(i-1)) == 0 {
			end = rebalance(shelf, t, full, i)
		}
		a.Pointer("next", i)
		x := a.Get(i)
		t.Set("inserting", x)
		slot := search(shelf, t, full, end, x)
		moved := place(shelf, full, slot, x)
		if moved > 0 {
			shifts += moved
			t.Set("shifts", shifts)
		}
		end = max(end, slot+1)
		for end < shelf.Cols() && full[end] {
			end++
		}
		a.Mark(i, "visited")
	}
	a.Pointer("next", -1)
	t.Set("inserting", nil)
	// Take the values off the shelf in order, skipping the gaps.
	t.Note("Take the values off the shelf from left to right, skipping the gaps")
	k := 0
	for s := 0; s < shelf.Cols(); s++ {
		if full[s] {
			value := shelf.Get(0, s)
			a.Set(k, value)
			a.Mark(k, "done")
			k++
		}
	}
}

// rebalance spreads the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
//
// No value ever sits to the right of its new slot, so moving them from the right end leftwards never
// overwrites a value that has not moved yet. It returns the new end of the used part.
func rebalance(shelf *algoviz.Grid, t *algoviz.Tracer, full []bool, count int) int {
	t.Note("Shelved so far: " + strconv.Itoa(count) + ". Spread the shelf out, with a gap before each value")
	var slots []int
	for s := 0; s < len(full); s++ {
		if full[s] {
			slots = append(slots, s)
		}
	}
	for r := count - 1; r >= 0; r-- {
		oldSlot := slots[r]
		newSlot := 2*r + 1
		if oldSlot != newSlot {
			value := shelf.Get(0, oldSlot)
			shelf.Clear(0, oldSlot)
			full[oldSlot] = false
			shelf.Set(0, newSlot, value)
			full[newSlot] = true
		}
	}
	return 2 * count
}

// search binary searches the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
//
// Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
// gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
func search(shelf *algoviz.Grid, t *algoviz.Tracer, full []bool, end, x int) int {
	lo := 0
	hi := end
	for lo < hi {
		t.Set("search", "slots "+strconv.Itoa(lo)+" to "+strconv.Itoa(hi-1))
		mid := lo + (hi-lo)/2
		probe := mid
		for probe < hi && !full[probe] {
			shelf.Get(0, probe) // an empty slot: look one further right
			probe++
		}
		if probe == hi {
			hi = mid // only gaps from mid to hi
		} else if shelf.Get(0, probe) <= x {
			lo = probe + 1
		} else {
			hi = mid
		}
	}
	t.Set("search", nil)
	return lo
}

// place puts x into the gap at `slot`, or just before it; if both are taken, it shifts the run that starts at
// `slot` one place right, into the first gap after it. It returns the number of values shifted.
func place(shelf *algoviz.Grid, full []bool, slot, x int) int {
	if !full[slot] {
		shelf.Set(0, slot, x)
		full[slot] = true
		return 0
	}
	if slot > 0 && !full[slot-1] {
		shelf.Set(0, slot-1, x)
		full[slot-1] = true
		return 0
	}
	gap := slot
	for full[gap] {
		gap++
	}
	for s := gap; s > slot; s-- {
		moved := shelf.Get(0, s-1)
		shelf.Set(0, s, moved)
	}
	full[gap] = true
	shelf.Set(0, slot, x)
	return gap - slot
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	a := t.Array("a", input.Get("values").Ints())
	slots := []string{}
	for s := 0; s < 2*a.Len(); s++ {
		slots = append(slots, strconv.Itoa(s))
	}
	sort(a, t.Table("shelf", []string{"shelf"}, slots), t)
}
