// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
package viterbi

import (
	"strconv"
	"strings"

	"algoviz"
)

// viterbi returns the cost of the cheapest sequence of states that explains the observations, and
// that sequence. Every number in the model is a cost: the negative logarithm of a probability,
// scaled and rounded to a whole number. Adding costs multiplies probabilities, so the cheapest
// sequence is the most likely one. start[s] is the cost of beginning in state s, transition[r][s]
// of moving from r to s, and emission[s][o] of seeing symbol o while in state s. There must be at
// least one observation.
func viterbi(states, symbols []string, start []int, transition, emission [][]int, observations []int,
	t *algoviz.Tracer) (int, []int) {
	n, steps := len(states), len(observations)
	var seen, rowLabels, colLabels []string
	for _, o := range observations {
		seen = append(seen, symbols[o])
		colLabels = append(colLabels, symbols[o][:1])
	}
	t.Set("observations", strings.Join(seen, " "))
	for s := 0; s < n; s++ {
		rowLabels = append(rowLabels, strconv.Itoa(s)+" "+states[s][:1]) // tiles are narrow: a number and an initial
	}
	cost := t.Table("cost", rowLabels, colLabels)   // cost[s][k]: the cheapest way to be in state s at step k
	source := t.Table("from", rowLabels, colLabels) // from[s][k]: the state before s on that cheapest way
	for s := 0; s < n; s++ {
		cost.Set(s, 0, start[s]+emission[s][observations[0]])
	}

	for k := 1; k < steps; k++ {
		for s := 0; s < n; s++ {
			best, bestFrom := -1, 0
			for r := 0; r < n; r++ { // the cheapest way to arrive in s: through which state r?
				arrive := cost.Get(r, k-1) + transition[r][s]
				if best == -1 || arrive < best { // on a tie the earlier state stays
					best = arrive
					bestFrom = r
				}
			}
			cost.Set(s, k, best+emission[s][observations[k]])
			source.Set(s, k, bestFrom)
		}
	}

	// The cheapest cell of the last column ends the best sequence.
	last := 0
	total := cost.Get(0, steps-1)
	for s := 1; s < n; s++ {
		ending := cost.Get(s, steps-1)
		if ending < total {
			last = s
			total = ending
		}
	}
	t.Set("total cost", total)

	// Walk back along the from-table: each cell names the state before it.
	path := make([]int, steps)
	var names []string
	state := last
	for k := steps - 1; k >= 0; k-- {
		path[k] = state
		names = append([]string{states[state]}, names...)
		cost.Mark(state, k, "path")
		if k > 0 {
			state = source.Get(state, k)
		}
	}
	t.Set("states", strings.Join(names, " "))
	return total, path
}

func matrix(rows algoviz.JSON) [][]int {
	out := make([][]int, rows.Len())
	for r := 0; r < rows.Len(); r++ {
		out[r] = rows.At(r).Ints()
	}
	return out
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	viterbi(input.Get("states").Strs(), input.Get("symbols").Strs(), input.Get("start").Ints(),
		matrix(input.Get("transition")), matrix(input.Get("emission")), input.Get("observations").Ints(), t)
}
