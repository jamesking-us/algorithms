// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
package lowrankadaptation

import (
	"math"
	"strconv"

	"algoviz"
)

// times applies the matrix to a vector.
func times(matrix [][]float64, x []float64) []float64 {
	result := make([]float64, len(matrix))
	for i := range matrix {
		total := 0.0
		for j := range x {
			total += matrix[i][j] * x[j]
		}
		result[i] = total
	}
	return result
}

// product is the update B·A as a full matrix: every row of B against every column of A.
func product(b, a [][]float64) [][]float64 {
	result := newMatrix(len(b), len(a[0]))
	for i := range b {
		for j := 0; j < len(a[0]); j++ {
			total := 0.0
			for k := range a {
				total += b[i][k] * a[k][j]
			}
			result[i][j] = total
		}
	}
	return result
}

func newMatrix(rows, cols int) [][]float64 {
	m := make([][]float64, rows)
	for r := range m {
		m[r] = make([]float64, cols)
	}
	return m
}

// adapter holds the frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too.
type adapter struct {
	frozen [][]float64
	a      [][]float64
	b      [][]float64
}

func newAdapter(frozen [][]float64, rank int, prng *algoviz.Prng) *adapter {
	outputs := len(frozen)
	inputs := len(frozen[0])
	m := &adapter{frozen: frozen, a: newMatrix(rank, inputs), b: newMatrix(outputs, rank)}
	for k := 0; k < rank; k++ {
		for j := 0; j < inputs; j++ {
			m.a[k][j] = (prng.NextDouble() - 0.5) * 0.6
		}
	}
	return m
}

// forward returns the layer's output W·x + B·(A·x), and A·x, which the slopes need.
func (m *adapter) forward(x []float64) ([]float64, []float64) {
	squeezed := times(m.a, x)
	base := times(m.frozen, x)
	extra := times(m.b, squeezed)
	out := make([]float64, len(base))
	for i := range base {
		out[i] = base[i] + extra[i]
	}
	return out, squeezed
}

// loss is half the squared error, averaged over the examples.
func (m *adapter) loss(xs, ys [][]float64) float64 {
	total := 0.0
	for n := range xs {
		out, _ := m.forward(xs[n])
		for i := range out {
			total += (out[i] - ys[n][i]) * (out[i] - ys[n][i])
		}
	}
	return total / float64(2*len(xs))
}

// step makes one step of gradient descent on A and B. No slope is computed for W: it is frozen.
func (m *adapter) step(xs, ys [][]float64, rate float64) {
	rank := len(m.a)
	slopeA := newMatrix(rank, len(m.a[0]))
	slopeB := newMatrix(len(m.b), rank)
	for n := range xs {
		out, squeezed := m.forward(xs[n])
		e := make([]float64, len(out))
		for i := range e {
			e[i] = out[i] - ys[n][i]
		}
		for i := range e {
			for k := 0; k < rank; k++ {
				slopeB[i][k] += e[i] * squeezed[k]
			}
		}
		for k := 0; k < rank; k++ {
			back := 0.0 // the error as seen through column k of B
			for i := range e {
				back += m.b[i][k] * e[i]
			}
			for j := range xs[n] {
				slopeA[k][j] += back * xs[n][j]
			}
		}
	}
	for k := 0; k < rank; k++ {
		for j := range m.a[k] {
			m.a[k][j] -= rate * slopeA[k][j] / float64(len(xs))
		}
	}
	for i := range m.b {
		for k := 0; k < rank; k++ {
			m.b[i][k] -= rate * slopeB[i][k] / float64(len(xs))
		}
	}
}

// numbered gives the labels 1, 2, ... for the rows or columns of a table.
func numbered(count int) []string {
	var labels []string
	for k := 0; k < count; k++ {
		labels = append(labels, strconv.Itoa(k+1))
	}
	return labels
}

func show(table *algoviz.Grid, values [][]float64) {
	for r := range values {
		for c := range values[r] {
			table.SetReal(r, c, values[r][c])
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	frozenTable := t.Grid("W (frozen)", input.Get("frozen"))
	wantedTable := t.Grid("wanted change", input.Get("wanted"))
	outputs := frozenTable.Rows()
	inputs := frozenTable.Cols()
	frozen := newMatrix(outputs, inputs)
	wanted := newMatrix(outputs, inputs)
	goal := newMatrix(outputs, inputs) // the matrix the fine-tuning should reach: W + the wanted change
	for r := 0; r < outputs; r++ {
		for c := 0; c < inputs; c++ {
			frozen[r][c] = frozenTable.RealValue(r, c)
			wanted[r][c] = wantedTable.RealValue(r, c)
			goal[r][c] = frozen[r][c] + wanted[r][c]
		}
	}
	rank := input.Get("rank").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	model := newAdapter(frozen, rank, prng)

	// The task: examples whose targets come from the goal.
	var xs, ys [][]float64
	examples := input.Get("examples").Int()
	for n := 0; n < examples; n++ {
		x := make([]float64, inputs)
		for j := 0; j < inputs; j++ {
			x[j] = prng.NextDouble()*2.0 - 1.0
		}
		xs = append(xs, x)
		ys = append(ys, times(goal, x))
	}

	updateTable := t.Table("B·A", numbered(outputs), numbered(inputs))
	bTable := t.Table("B", numbered(outputs), numbered(rank))
	aTable := t.Table("A", numbered(rank), numbered(inputs))
	chart := t.Plot("loss", []string{"loss"}, "epoch", "half mean squared error")
	t.Set("numbers in W", outputs*inputs)
	t.Set("numbers trained", rank*(outputs+inputs))
	show(bTable, model.b)
	show(aTable, model.a)
	show(updateTable, product(model.b, model.a))

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	plotEvery := input.Get("plot_every").Int()
	rate := input.Get("learning_rate").Float()
	for epoch := 1; epoch <= epochs; epoch++ {
		if (epoch-1)%plotEvery == 0 {
			chart.Add("loss", float64(epoch-1), model.loss(xs, ys))
		}
		model.step(xs, ys, rate)
		if epoch%every == 0 || epoch == epochs {
			t.Set("epoch", epoch)
			show(bTable, model.b)
			show(aTable, model.a)
			show(updateTable, product(model.b, model.a))
		}
	}
	finalLoss := model.loss(xs, ys)
	chart.Add("loss", float64(epochs), finalLoss)
	t.Set("loss", finalLoss)
	gap := 0.0 // the largest difference between the learned update and the wanted change
	learned := product(model.b, model.a)
	for r := 0; r < outputs; r++ {
		for c := 0; c < inputs; c++ {
			gap = max(gap, math.Abs(learned[r][c]-wanted[r][c]))
		}
	}
	t.Set("largest gap", gap)
	if gap < 0.05 {
		t.Note("B·A matches the wanted change with " + strconv.Itoa(rank*(outputs+inputs)) + " trained numbers; W's " +
			strconv.Itoa(outputs*inputs) + " were never written")
	} else {
		t.Note("Rank " + strconv.Itoa(rank) + " cannot reach the wanted change: the loss has stopped falling above zero")
	}
}
