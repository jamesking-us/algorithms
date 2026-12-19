// Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.
package eggdropping

import (
	"strconv"

	"algoviz"
)

// span puts in words the floors from low to high that are still to be tested.
func span(low, high int) string {
	if low > high {
		return "nothing is left to test"
	}
	if low == high {
		return "floor " + strconv.Itoa(low) + " is left to test"
	}
	return "floors " + strconv.Itoa(low) + " to " + strconv.Itoa(high) + " are left to test"
}

// solve returns the fewest drops that are always enough, however the eggs land, with this many
// eggs and floors.
func solve(eggs, floors int, t *algoviz.Tracer) int {
	rowLabels := []string{"1 egg"}
	for e := 2; e <= eggs; e++ {
		rowLabels = append(rowLabels, strconv.Itoa(e)+" eggs")
	}
	var colLabels []string
	for f := 0; f <= floors; f++ {
		colLabels = append(colLabels, strconv.Itoa(f))
	}
	drops := t.Table("drops", rowLabels, colLabels)
	// drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
	first := make([][]int, eggs) // the floor that strategy drops from first
	for e := range first {
		first[e] = make([]int, floors+1)
	}
	for e := 1; e <= eggs; e++ {
		drops.Set(e-1, 0, 0) // no floors to test: no drops
	}
	for f := 1; f <= floors; f++ {
		drops.Set(0, f, f) // one egg: try every floor from the bottom up
		first[0][f] = 1
	}

	for e := 2; e <= eggs; e++ {
		for f := 1; f <= floors; f++ {
			best := -1
			for x := 1; x <= f; x++ { // drop from floor x of the f
				breaks := drops.Get(e-2, x-1)   // it breaks: the x - 1 floors below remain, with one egg fewer
				survives := drops.Get(e-1, f-x) // it survives: the f - x floors above remain
				worst := 1 + max(breaks, survives)
				if best == -1 || worst < best {
					best = worst
					first[e-1][f] = x
				}
			}
			drops.Set(e-1, f, best)
		}
	}
	fewest := drops.Value(eggs-1, floors)
	t.Set("fewest drops", fewest)

	// Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
	eggsLeft := eggs
	floorsLeft := floors
	safe := 0 // floors safe + 1 to safe + floorsLeft are still in question
	for floorsLeft > 0 {
		x := first[eggsLeft-1][floorsLeft]
		drops.Mark(eggsLeft-1, floorsLeft, "path")
		floor := safe + x
		if eggsLeft > 1 && drops.Value(eggsLeft-2, x-1) > drops.Value(eggsLeft-1, floorsLeft-x) {
			t.Note("Drop from floor " + strconv.Itoa(floor) + ". Worst case: it breaks, and " +
				span(safe+1, floor-1) + " with one egg fewer")
			eggsLeft -= 1
			floorsLeft = x - 1
		} else {
			t.Note("Drop from floor " + strconv.Itoa(floor) + ". Worst case: it survives, and " +
				span(floor+1, safe+floorsLeft))
			safe = floor
			floorsLeft -= x
		}
	}
	drops.Mark(eggsLeft-1, floorsLeft, "path")
	return fewest
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("eggs").Int(), input.Get("floors").Int(), t)
}
