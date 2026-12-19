// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
package retrywithbackoff

import (
	"slices"
	"strconv"

	"algoviz"
)

// waitSteps is how many steps a client waits after its rejections-th rejection in a row.
func waitSteps(strategy string, rejections, base, limit int, prng *algoviz.Prng) int {
	switch strategy {
	case "immediate":
		return 1
	case "fixed":
		return base
	}
	window := base // base, 2 * base, 4 * base, ... but never more than `limit`
	for k := 0; k < rejections-1; k++ {
		if window >= limit {
			break
		}
		window *= 2
	}
	if window > limit {
		window = limit
	}
	if strategy == "exponential" {
		return window
	}
	return 1 + prng.NextInt(window) // full jitter: anywhere in the window, chosen at random
}

// simulate runs steps time steps. Client c makes its first call at step arrivals[c]; in each step the
// service serves the first capacity callers, lowest client number first. Return the step at which each
// client was served (-1 if it never was) and the number of rejected calls.
func simulate(arrivals []int, capacity, steps int, strategy string, base, limit int,
	prng *algoviz.Prng, timeline *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) ([]int, int) {
	clients := len(arrivals)
	nextCall := slices.Clone(arrivals)
	rejections := make([]int, clients)
	servedAt := make([]int, clients)
	for c := range servedAt {
		servedAt[c] = -1
	}
	wasted := 0
	for step := 0; step < steps; step++ {
		calls := 0
		for client := 0; client < clients; client++ {
			if servedAt[client] >= 0 || nextCall[client] != step {
				continue
			}
			calls++
			timeline.Set(client, step, rejections[client]+1) // which attempt this is
			if calls <= capacity {
				servedAt[client] = step
				timeline.Mark(client, step, "done")
			} else {
				wasted++
				rejections[client]++
				nextCall[client] = step + waitSteps(strategy, rejections[client], base, limit, prng)
				timeline.Mark(client, step, "rejected")
			}
		}
		chart.Add("calls", float64(step), float64(calls))
		if calls > capacity {
			t.Set("rejected calls", wasted)
		}
	}
	return servedAt, wasted
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Served")
	t.Legend("rejected", "Rejected")
	arrivals := input.Get("arrivals").Ints()
	steps := input.Get("steps").Int()
	capacity := input.Get("capacity").Int()
	var rows, columns []string
	for c := 1; c <= len(arrivals); c++ {
		rows = append(rows, "client "+strconv.Itoa(c))
	}
	for s := 0; s < steps; s++ {
		columns = append(columns, strconv.Itoa(s))
	}
	timeline := t.Table("calls", rows, columns)
	chart := t.Plot("load", []string{"calls", "capacity"}, "step", "calls in the step")
	chart.Add("capacity", 0, float64(capacity)) // a level line to compare the load against
	chart.Add("capacity", float64(steps-1), float64(capacity))
	t.Set("rejected calls", 0)
	servedAt, wasted := simulate(arrivals, capacity, steps, input.Get("strategy").Str(),
		input.Get("base").Int(), input.Get("limit").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())), timeline,
		chart, t)
	served := 0
	last := 0
	for _, step := range servedAt {
		if step >= 0 {
			served++
			if step > last {
				last = step
			}
		}
	}
	if served == len(arrivals) {
		t.Note("All " + strconv.Itoa(served) + " clients were served by step " + strconv.Itoa(last) +
			", at the price of " + strconv.Itoa(wasted) + " rejected calls")
	} else {
		t.Note("After " + strconv.Itoa(steps) + " steps " + strconv.Itoa(served) + " of " + strconv.Itoa(len(arrivals)) +
			" clients have been served, at the price of " + strconv.Itoa(wasted) + " rejected calls")
	}
}
