// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
package selfattention

import (
	"algoviz"
	"algoviz/fmath"
)

const scale = 0.5 // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

func markRow(table *algoviz.Grid, row int, state string) {
	for c := 0; c < table.Cols(); c++ {
		table.Mark(row, c, state)
	}
}

// attention fills output row by row: row i is the mix of the value rows, weighted by how well
// query i matches each key.
//
// With causal a token may only look at itself and the tokens before it, as in a model that writes text.
func attention(queries, keys, values, scores, weights, output *algoviz.Grid, t *algoviz.Tracer, causal bool) {
	n := queries.Rows()
	d := queries.Cols()
	for i := 0; i < n; i++ {
		markRow(queries, i, "active")
		seen := n
		if causal {
			seen = i + 1
		}

		// Scores: the dot product of query i with every key, scaled by 1/√d.
		for j := 0; j < n; j++ {
			if j >= seen {
				scores.Mark(i, j, "rejected") // a later token: masked out
				weights.Mark(i, j, "rejected")
				continue
			}
			dot := 0.0
			for c := 0; c < d; c++ {
				dot += queries.RealValue(i, c) * keys.RealValue(j, c)
			}
			scores.SetReal(i, j, dot*scale)
		}

		// Softmax along the row. Subtracting the largest score first keeps exp from overflowing
		// and changes nothing else: the common factor cancels when the row is divided by its sum.
		largest := scores.RealValue(i, 0)
		for j := 1; j < seen; j++ {
			largest = max(largest, scores.RealValue(i, j))
		}
		t.Set("largest score", largest)
		total := 0.0
		for j := 0; j < seen; j++ {
			raised := fmath.Exp(scores.GetReal(i, j) - largest)
			weights.SetReal(i, j, raised)
			total += raised
		}
		t.Set("row sum", total)
		for j := 0; j < seen; j++ {
			weights.SetReal(i, j, weights.RealValue(i, j)/total)
		}

		// The output for token i: each value row times its weight, added up.
		for c := 0; c < d; c++ {
			mixed := 0.0
			for j := 0; j < seen; j++ {
				mixed += weights.RealValue(i, j) * values.RealValue(j, c)
			}
			output.SetReal(i, c, mixed)
		}
		markRow(queries, i, "idle")
	}
	t.Set("largest score", nil)
	t.Set("row sum", nil)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	queries := t.Grid("queries", input.Get("queries"))
	keys := t.Grid("keys", input.Get("keys"))
	values := t.Grid("values", input.Get("values"))
	tokens := input.Get("queries").Get("row_labels").Strs()
	scores := t.Table("scores", tokens, tokens)
	weights := t.Table("weights", tokens, tokens)
	output := t.Table("output", tokens, input.Get("values").Get("col_labels").Strs())
	causal := input.Get("causal").Bool()
	t.Set("causal", causal)
	attention(queries, keys, values, scores, weights, output, t, causal)
}
