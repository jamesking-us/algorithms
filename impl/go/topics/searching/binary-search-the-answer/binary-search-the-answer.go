// Binary search on the answer: the smallest ship capacity that delivers every package in time.
package binarysearchtheanswer

import "algoviz"

// shipsInTime loads packages in order, starting a new day whenever the next one would not fit.
// It reports whether that takes at most days days. Every package must weigh at most capacity.
func shipsInTime(weights *algoviz.Array, t *algoviz.Tracer, capacity, days int) bool {
	t.Enter("ships_in_time", "capacity", capacity)
	day := 1
	load := 0
	first := 0
	t.Set("day", day)
	for i := 0; i < weights.Len(); i++ {
		weight := weights.Get(i)
		if load+weight > capacity { // does not fit: it goes on the next day
			day++
			load = 0
			first = i
			t.Set("day", day)
			if day > days {
				weights.Range("day", 1, 0)
				t.Exit()
				return false
			}
		}
		load += weight
		weights.Range("day", first, i)
	}
	weights.Range("day", 1, 0)
	t.Exit()
	return true
}

// leastCapacity returns the smallest capacity that ships every package, in order, within days days.
func leastCapacity(weights *algoviz.Array, t *algoviz.Tracer, days int) int {
	t.Set("days", days)
	lo := 0
	hi := 0
	for i := 0; i < weights.Len(); i++ {
		weight := weights.Peek(i)
		lo = max(lo, weight) // a ship must carry the heaviest package
		hi += weight         // carrying everything at once always works
	}
	t.Set("lo", lo)
	t.Set("hi", hi)
	for lo < hi {
		capacity := lo + (hi-lo)/2
		if shipsInTime(weights, t, capacity, days) {
			hi = capacity // works: the answer is this or smaller
			t.Set("hi", hi)
		} else {
			lo = capacity + 1 // too small: so is everything below it
			t.Set("lo", lo)
		}
	}
	t.Set("day", nil)
	t.Set("answer", lo)
	return lo
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	leastCapacity(t.Array("weights", input.Get("weights").Ints()), t, input.Get("days").Int())
}
