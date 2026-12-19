// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
// Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
// sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
// the state slides downhill until no unit wants to change.
package hopfieldnetwork

import (
	"strconv"
	"strings"

	"algoviz"
)

func stateOf(unit int) string {
	if unit == 1 {
		return "frontier" // on
	}
	return "visited" // off
}

// store is Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself.
func store(patterns [][]int) [][]int {
	units := len(patterns[0])
	weights := make([][]int, units)
	for i := 0; i < units; i++ {
		weights[i] = make([]int, units)
		for j := 0; j < units; j++ {
			if i != j {
				total := 0
				for _, pattern := range patterns {
					total += pattern[i] * pattern[j]
				}
				weights[i][j] = total
			}
		}
	}
	return weights
}

// field is the input to unit i: the weighted sum of every other unit's state.
func field(weights [][]int, state []int, i int) int {
	total := 0
	for j := range state {
		total += weights[i][j] * state[j]
	}
	return total
}

// energy is E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys.
func energy(weights [][]int, state []int) int {
	total := 0
	for i := range state {
		total += state[i] * field(weights, state, i)
	}
	return -total / 2 // the sum counts every pair twice, so it is even
}

// recall updates units one at a time until a whole sweep changes nothing. Returns the number of sweeps made.
func recall(weights [][]int, state []int, picture *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, maxSweeps int, prng *algoviz.Prng) int {
	units := len(state)
	cols := picture.Cols()
	updates := 0
	for sweep := 1; sweep <= maxSweeps; sweep++ {
		t.Set("sweep", sweep)
		var order []int
		for i := 0; i < units; i++ {
			order = append(order, i)
		}
		algoviz.Shuffle(prng, order) // asynchronous: a fresh random order every sweep
		flips := 0
		for _, i := range order {
			picture.Get(i/cols, i%cols)
			h := field(weights, state, i)
			wanted := state[i]
			if h > 0 {
				wanted = 1
			} else if h < 0 {
				wanted = -1 // an input of exactly 0 leaves the unit as it is
			}
			updates++
			if wanted != state[i] {
				state[i] = wanted
				picture.Mark(i/cols, i%cols, stateOf(wanted))
				flips++
				chart.Add("energy", float64(updates), float64(energy(weights, state)))
			}
		}
		t.Set("flips", flips)
		if flips == 0 {
			t.Note("A whole sweep changed nothing: the state is a minimum of the energy")
			return sweep
		}
	}
	return maxSweeps
}

// toUnits reads a picture of '#' (on, +1) and '.' (off, -1), row by row.
func toUnits(rows algoviz.JSON) []int {
	all := strings.Join(rows.Strs(), "")
	units := make([]int, len(all))
	for i := range units {
		if all[i] == '#' {
			units[i] = 1
		} else {
			units[i] = -1
		}
	}
	return units
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "On (+1)")
	t.Legend("visited", "Off (-1)")
	var patterns [][]int
	for _, rows := range input.Get("patterns").Items() {
		patterns = append(patterns, toUnits(rows))
	}
	start := input.Get("start")
	rows := start.Len()
	cols := len(start.At(0).Str())
	var lines []string
	for r := 0; r < rows; r++ {
		lines = append(lines, "\""+strings.Repeat(".", cols)+"\"")
	}
	blank := algoviz.MustParseJSON("{\"cells\": [" + strings.Join(lines, ", ") + "]}")
	for p := range patterns {
		shown := t.Grid("pattern "+strconv.Itoa(p+1), blank)
		for i := 0; i < rows*cols; i++ {
			if patterns[p][i] == 1 {
				shown.Mark(i/cols, i%cols, stateOf(1))
			}
		}
	}
	weights := store(patterns)
	t.Note("Stored " + strconv.Itoa(len(patterns)) + " patterns: each weight is the sum of x_i * x_j over them")

	state := toUnits(start)
	picture := t.Grid("state", blank)
	for i := 0; i < rows*cols; i++ {
		picture.Mark(i/cols, i%cols, stateOf(state[i]))
	}
	chart := t.Plot("energy", []string{"energy"}, "update", "energy")
	chart.Add("energy", 0, float64(energy(weights, state)))
	recall(weights, state, picture, chart, t, input.Get("max_sweeps").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))

	// Which stored pattern, if any, came back? A pattern's negative is a minimum too.
	for p := range patterns {
		overlap := 0
		for i := range state {
			overlap += state[i] * patterns[p][i]
		}
		t.Set("overlap "+strconv.Itoa(p+1), overlap)
		if overlap == len(state) {
			t.Note("Recalled pattern " + strconv.Itoa(p+1) + " exactly")
		} else if overlap == -len(state) {
			t.Note("Recalled the negative of pattern " + strconv.Itoa(p+1) + ": flipping every unit leaves the energy unchanged")
		}
	}
}
