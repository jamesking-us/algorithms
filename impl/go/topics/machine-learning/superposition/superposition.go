// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
package superposition

import (
	"slices"
	"strconv"

	"algoviz"
)

func matrix(rows, cols int) [][]float64 {
	m := make([][]float64, rows)
	for r := range m {
		m[r] = make([]float64, cols)
	}
	return m
}

// makeExamples: each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1.
func makeExamples(prng *algoviz.Prng, count, features int, sparsity float64) [][]float64 {
	examples := matrix(count, features)
	for n := 0; n < count; n++ {
		for i := 0; i < features; i++ {
			value := prng.NextDouble()
			keep := prng.NextDouble()
			if keep >= sparsity {
				examples[n][i] = value
			}
		}
	}
	return examples
}

// toyModel: W has one row per hidden dimension and one column per feature; b has one bias per feature.
type toyModel struct {
	w         [][]float64
	b         []float64
	wVelocity [][]float64
	bVelocity []float64
}

func newToyModel(features, hidden int, prng *algoviz.Prng, scale float64) *toyModel {
	m := &toyModel{w: matrix(hidden, features)}
	for k := 0; k < hidden; k++ {
		for i := 0; i < features; i++ {
			m.w[k][i] = prng.NextGaussian() * scale
		}
	}
	m.b = make([]float64, features)
	m.wVelocity = matrix(hidden, features)
	m.bVelocity = make([]float64, features)
	return m
}

// squeeze is h = W·x: every feature present adds its own direction, scaled by its value.
func (m *toyModel) squeeze(x []float64) []float64 {
	h := make([]float64, len(m.w))
	for k := range m.w {
		total := 0.0
		for i := range x {
			total += m.w[k][i] * x[i]
		}
		h[k] = total
	}
	return h
}

// scores is Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias.
func (m *toyModel) scores(h []float64) []float64 {
	z := make([]float64, len(m.b))
	for i := range m.b {
		total := m.b[i]
		for k := range h {
			total += m.w[k][i] * h[k]
		}
		z[i] = total
	}
	return z
}

// rebuild is x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features.
func (m *toyModel) rebuild(x []float64) []float64 {
	y := m.scores(m.squeeze(x))
	for i := range y {
		if !(y[i] > 0.0) {
			y[i] = 0.0
		}
	}
	return y
}

// loss is the squared error of the rebuilt features, each weighted by its importance, averaged over examples.
func (m *toyModel) loss(examples [][]float64, importance []float64) float64 {
	total := 0.0
	for _, x := range examples {
		y := m.rebuild(x)
		for i := range x {
			total += importance[i] * (y[i] - x[i]) * (y[i] - x[i])
		}
	}
	return total / float64(len(examples))
}

// step takes one step of gradient descent with momentum on all the examples.
func (m *toyModel) step(examples [][]float64, importance []float64, rate, momentum float64) {
	features := len(m.b)
	hidden := len(m.w)
	wSlope := matrix(hidden, features)
	bSlope := make([]float64, features)
	delta := make([]float64, features)
	for _, x := range examples {
		h := m.squeeze(x)
		z := m.scores(h)
		// The slope of the loss at each output; a ReLU that is switched off passes nothing back.
		for i := 0; i < features; i++ {
			delta[i] = 0.0
			if z[i] > 0.0 {
				delta[i] = 2.0 * importance[i] * (z[i] - x[i])
			}
		}
		for i := 0; i < features; i++ {
			bSlope[i] += delta[i]
		}
		for k := 0; k < hidden; k++ {
			back := 0.0 // the error as seen from hidden dimension k
			for i := 0; i < features; i++ {
				back += m.w[k][i] * delta[i]
			}
			for i := 0; i < features; i++ {
				// W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
				wSlope[k][i] += h[k]*delta[i] + back*x[i]
			}
		}
	}
	count := float64(len(examples))
	for k := 0; k < hidden; k++ {
		for i := 0; i < features; i++ {
			m.wVelocity[k][i] = momentum*m.wVelocity[k][i] - rate*wSlope[k][i]/count
			m.w[k][i] += m.wVelocity[k][i]
		}
	}
	for i := 0; i < features; i++ {
		m.bVelocity[i] = momentum*m.bVelocity[i] - rate*bSlope[i]/count
		m.b[i] += m.bVelocity[i]
	}
}

// overlap is (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i.
func (m *toyModel) overlap(i, j int) float64 {
	total := 0.0
	for _, row := range m.w {
		total += row[i] * row[j]
	}
	return total
}

func fromOrigin(x, y float64) [][2]float64 {
	return [][2]float64{{0.0, 0.0}, {x, y}}
}

// draw shows each feature's direction as a point with a line from the origin.
func draw(m *toyModel, names []string, plane *algoviz.Plane, points []int) {
	for i := range points {
		x := m.w[0][i]
		y := m.w[1][i]
		plane.Move(points[i], x, y)
		plane.Path(names[i], fromOrigin(x, y), false, nil)
	}
}

// countKept counts features whose direction is at least half a unit long: the model rebuilds these.
func countKept(m *toyModel) int {
	kept := 0
	for i := range m.b {
		if m.overlap(i, i) >= 0.25 {
			kept++
		}
	}
	return kept
}

// twoDecimals is x rounded to two decimals, so that the table shows short numbers.
func twoDecimals(x float64) float64 {
	scaled := x * 100.0
	var whole int64
	if scaled >= 0.0 {
		whole = int64(scaled + 0.5)
	} else {
		whole = -int64(-scaled + 0.5)
	}
	return float64(whole) / 100.0
}

// showOverlap writes W transpose W, and the biases in a last column.
func showOverlap(m *toyModel, table *algoviz.Grid) {
	features := len(m.b)
	for i := 0; i < features; i++ {
		for j := 0; j < features; j++ {
			table.SetReal(i, j, twoDecimals(m.overlap(i, j)))
		}
		table.SetReal(i, features, twoDecimals(m.b[i]))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("names").Strs()
	features := len(names)
	importance := make([]float64, features)
	for i := 0; i < features; i++ {
		importance[i] = input.Get("importance").At(i).Float()
	}
	sparsity := input.Get("sparsity").Float()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	examples := makeExamples(prng, input.Get("examples").Int(), features, sparsity)
	m := newToyModel(features, 2, prng, input.Get("start").Float())

	plane := t.Plane("directions", input.Get("plane"))
	var points []int
	for i := 0; i < features; i++ {
		point := plane.AddPoint(m.w[0][i], m.w[1][i], names[i], "dot")
		plane.Group(point, i)
		plane.Path(names[i], fromOrigin(m.w[0][i], m.w[1][i]), false, nil)
		points = append(points, point)
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "weighted squared error")
	t.Set("sparsity", sparsity)
	t.Set("epoch", 0)
	chart.Add("loss", 0, m.loss(examples, importance))

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	rate := input.Get("rate").Float()
	momentum := input.Get("momentum").Float()
	for epoch := 1; epoch <= epochs; epoch++ {
		m.step(examples, importance, rate, momentum)
		if epoch%every == 0 || epoch == epochs {
			t.Set("epoch", epoch)
			draw(m, names, plane, points)
			chart.Add("loss", float64(epoch), m.loss(examples, importance))
		}
	}

	// W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
	columns := append(slices.Clone(names), "bias")
	table := t.Table("overlap", names, columns)
	showOverlap(m, table)
	kept := countKept(m)
	t.Set("features kept", kept)
	if kept > 2 {
		t.Note(strconv.Itoa(kept) + " features share 2 dimensions: they cannot all be at right angles, so some of them overlap")
	} else {
		t.Note(strconv.Itoa(kept) + " of " + strconv.Itoa(features) + " features keep a direction; the others are left with almost none")
	}
}
