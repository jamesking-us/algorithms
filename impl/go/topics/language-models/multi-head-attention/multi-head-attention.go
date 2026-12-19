// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
package multiheadattention

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const attended = 25 // a weight of this many percent or more is highlighted

// head is one attention head: its name and its three projection matrices.
type head struct {
	name              string
	query, key, value [][]float64
}

// project multiplies a projection matrix by an embedding.
func project(matrix [][]float64, vector []float64) []float64 {
	out := make([]float64, len(matrix))
	for r := range matrix {
		total := 0.0
		for c := range vector {
			total += matrix[r][c] * vector[c]
		}
		out[r] = total
	}
	return out
}

func percent(weight float64) int {
	return int(math.Floor(weight*100.0 + 0.5))
}

// rounded is the value to two decimal places, for display.
func rounded(value float64) float64 {
	return math.Floor(value*100.0+0.5) / 100.0
}

// attend runs one head. Row i of the weights table says how much token i takes from each token; the result is
// the mix of the tokens' value vectors by those weights.
func attend(x [][]float64, h head, causal bool, weights *algoviz.Grid) [][]float64 {
	n := len(x)
	keys := make([][]float64, n)
	values := make([][]float64, n)
	for i := 0; i < n; i++ {
		keys[i] = project(h.key, x[i])
		values[i] = project(h.value, x[i])
	}
	mixed := make([][]float64, n)
	for i := 0; i < n; i++ {
		query := project(h.query, x[i])
		seen := n
		if causal {
			seen = i + 1 // the causal mask: token i sees tokens 0..i only
		}

		// Scores are dot products of the query with each visible key; a softmax turns them into weights.
		scores := make([]float64, seen)
		for j := 0; j < seen; j++ {
			dot := 0.0
			for c := range query {
				dot += query[c] * keys[j][c]
			}
			scores[j] = dot
		}
		largest := scores[0]
		for _, score := range scores {
			largest = max(largest, score)
		}
		raised := make([]float64, seen)
		for j := 0; j < seen; j++ {
			raised[j] = fmath.Exp(scores[j] - largest)
		}
		total := 0.0
		for _, value := range raised {
			total += value
		}

		out := make([]float64, len(values[0]))
		for j := 0; j < seen; j++ {
			weight := raised[j] / total
			weights.Set(i, j, percent(weight))
			if percent(weight) >= attended {
				if j > i {
					weights.Mark(i, j, "frontier")
				} else {
					weights.Mark(i, j, "done")
				}
			}
			for c := range out {
				out[c] += weight * values[j][c]
			}
		}
		for j := seen; j < n; j++ {
			weights.Mark(i, j, "rejected")
		}
		mixed[i] = out
	}
	return mixed
}

func matrix(rows algoviz.JSON) [][]float64 {
	var m [][]float64
	for _, row := range rows.Items() {
		m = append(m, row.Floats())
	}
	return m
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Weight of "+strconv.Itoa(attended)+"% or more")
	t.Legend("rejected", "Masked: a later token")
	t.Legend("frontier", "Looks at a later token")
	tokens := input.Get("tokens").Strs()
	n := len(tokens)
	x := matrix(input.Get("embeddings")) // one vector per token: its position and what kind of word it is
	var heads []head
	for _, h := range input.Get("heads").Items() {
		heads = append(heads, head{h.Get("name").Str(), matrix(h.Get("query")), matrix(h.Get("key")),
			matrix(h.Get("value"))})
	}
	causal := input.Get("causal").Bool()
	t.Set("causal mask", causal)
	var tables []*algoviz.Grid
	for _, h := range heads {
		tables = append(tables, t.Table(h.name, tokens, tokens))
	}
	var columns []string
	for h := range heads {
		for c := range heads[h].value {
			columns = append(columns, strconv.Itoa(h+1)+"."+strconv.Itoa(c+1))
		}
	}
	output := t.Table("output", tokens, columns)

	// Every head works alone on the same embeddings; the layer's output puts their results side by side.
	first := 0
	for h := range heads {
		t.Set("head", heads[h].name)
		mixed := attend(x, heads[h], causal, tables[h])
		for i := 0; i < n; i++ {
			for c := range mixed[i] {
				output.SetReal(i, first+c, rounded(mixed[i][c]))
			}
		}
		first += len(heads[h].value)
	}
}
