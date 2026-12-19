// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
package lstm

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const gates = `["forget", "input", "candidate", "output"]`
const rows = `["x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"]`

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// gate is the weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row row.
func gate(weights *algoviz.Grid, row int, x, h float64) float64 {
	wX := weights.GetReal(row, 0)
	wH := weights.GetReal(row, 1)
	bias := weights.GetReal(row, 2)
	return wX*x + wH*h + bias
}

// step is step k of the sequence: from the input and the state before, the new cell state and output.
func step(weights, table *algoviz.Grid, k int, x, c, h float64) (float64, float64) {
	f := fmath.Sigmoid(gate(weights, 0, x, h))
	table.SetReal(1, k, f)
	i := fmath.Sigmoid(gate(weights, 1, x, h))
	table.SetReal(2, k, i)
	g := fmath.Tanh(gate(weights, 2, x, h))
	table.SetReal(3, k, g)
	o := fmath.Sigmoid(gate(weights, 3, x, h))
	table.SetReal(4, k, o)
	c = f*c + i*g // keep part of the old memory, write part of the candidate
	table.SetReal(5, k, c)
	h = o * fmath.Tanh(c) // show part of the memory
	table.SetReal(6, k, h)
	return c, h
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
	for r := 1; r < 7; r++ {
		values = append(values, "["+strings.Join(empty, ", ")+"]")
	}
	table := t.Grid("steps", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": "+
		rows+", \"col_labels\": ["+strings.Join(columns, ", ")+"]}"))
	chart := t.Plot("state", []string{"cell c", "hidden h"}, "step", "value")
	c := 0.0
	h := 0.0
	table.SetReal(5, 0, c)
	table.SetReal(6, 0, h)
	chart.Add("cell c", 0, c)
	chart.Add("hidden h", 0, h)
	for k := 1; k <= steps; k++ {
		x := table.GetReal(0, k)
		c, h = step(weights, table, k, x, c, h)
		chart.Add("cell c", float64(k), c)
		chart.Add("hidden h", float64(k), h)
	}
}
