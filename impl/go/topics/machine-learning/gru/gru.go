// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
package gru

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const gates = `["reset", "update", "candidate"]`
const rows = `["x", "reset r", "update z", "r * h", "candidate n", "hidden h"]`

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// weightedSum is w_x * x + w_h * h + bias, with the weights read from row row.
func weightedSum(weights *algoviz.Grid, row int, x, h float64) float64 {
	wX := weights.GetReal(row, 0)
	wH := weights.GetReal(row, 1)
	bias := weights.GetReal(row, 2)
	return wX*x + wH*h + bias
}

// step is step k of the sequence: from the input and the state before, the new state.
func step(weights, table *algoviz.Grid, k int, x, h float64) float64 {
	r := fmath.Sigmoid(weightedSum(weights, 0, x, h))
	table.SetReal(1, k, r)
	z := fmath.Sigmoid(weightedSum(weights, 1, x, h))
	table.SetReal(2, k, z)
	seen := r * h // the part of the old state the candidate is allowed to see
	table.SetReal(3, k, seen)
	n := fmath.Tanh(weightedSum(weights, 2, x, seen))
	table.SetReal(4, k, n)
	h = z*h + (1.0-z)*n // keep a fraction z of the old state, take the rest from the candidate
	table.SetReal(5, k, h)
	return h
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var weightRows []string
	for _, row := range input.Get("weights").Items() {
		var cells []string
		for _, w := range row.Floats() {
			cells = append(cells, number(w))
		}
		weightRows = append(weightRows, "["+strings.Join(cells, ", ")+"]")
	}
	weights := t.Grid("weights", algoviz.MustParseJSON("{\"values\": ["+strings.Join(weightRows, ", ")+
		"], \"row_labels\": "+gates+", \"col_labels\": [\"w_x\", \"w_h\", \"bias\"]}"))
	// One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
	xs := input.Get("sequence").Floats()
	steps := len(xs)
	inputs := []string{"null"}
	var empty []string
	var columns []string
	for k := 0; k <= steps; k++ {
		if k > 0 {
			inputs = append(inputs, number(xs[k-1]))
		}
		empty = append(empty, "null")
		columns = append(columns, "\""+strconv.Itoa(k)+"\"")
	}
	values := []string{"[" + strings.Join(inputs, ", ") + "]"}
	for r := 1; r < 6; r++ {
		values = append(values, "["+strings.Join(empty, ", ")+"]")
	}
	table := t.Grid("steps", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": "+
		rows+", \"col_labels\": ["+strings.Join(columns, ", ")+"]}"))
	chart := t.Plot("state", []string{"hidden h", "update z"}, "step", "value")
	h := 0.0
	table.SetReal(5, 0, h)
	chart.Add("hidden h", 0, h)
	for k := 1; k <= steps; k++ {
		x := table.GetReal(0, k)
		h = step(weights, table, k, x, h)
		chart.Add("hidden h", float64(k), h)
		chart.Add("update z", float64(k), table.RealValue(2, k))
	}
}
