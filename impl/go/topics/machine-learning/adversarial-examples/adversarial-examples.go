// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
package adversarialexamples

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// data holds the training points and their classes (0 or 1).
type data struct {
	points [][]float64
	labels []int
}

// makeData makes the training points.
//
// "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at
// -shift, with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1
// inside a circle.
func makeData(prng *algoviz.Prng, spec algoviz.JSON, dim int) data {
	count := spec.Get("count").Int()
	points := make([][]float64, count)
	labels := make([]int, count)
	for k := 0; k < count; k++ {
		if spec.Get("kind").Str() == "ring" {
			radius := spec.Get("radius").Float()
			x := 2.0*prng.NextDouble() - 1.0
			y := 2.0*prng.NextDouble() - 1.0
			points[k] = []float64{x, y}
			if x*x+y*y < radius*radius {
				labels[k] = 1
			}
		} else {
			label := k % 2
			shift := spec.Get("shift").Float()
			centre := -shift
			if label == 1 {
				centre = shift
			}
			point := make([]float64, dim)
			for i := 0; i < dim; i++ {
				bump := prng.NextGaussian()
				point[i] = centre + spec.Get("spread").Float()*bump
			}
			points[k] = point
			labels[k] = label
		}
	}
	return data{points, labels}
}

// logSigmoid is log(sigmoid(x)), arranged so that neither tail overflows.
func logSigmoid(x float64) float64 {
	if x >= 0.0 {
		return -fmath.Log(1.0 + fmath.Exp(-x))
	}
	return x - fmath.Log(1.0+fmath.Exp(x))
}

// model is what the attack needs from a classifier: a score (above 0 means class 1), the slope of the
// loss with respect to the input, and a way to train it.
type model interface {
	score(x []float64) float64
	inputSlope(x []float64, label int) []float64
	step(points [][]float64, labels []int, rate float64)
}

// logistic is logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score).
type logistic struct {
	weights []float64
	bias    float64
}

func newLogistic(dim int) *logistic {
	return &logistic{weights: make([]float64, dim)}
}

func (m *logistic) score(x []float64) float64 {
	total := m.bias
	for i := range x {
		total += m.weights[i] * x[i]
	}
	return total
}

// inputSlope is the slope of the loss with respect to each coordinate of the input: (p - label)·w.
func (m *logistic) inputSlope(x []float64, label int) []float64 {
	errorTerm := fmath.Sigmoid(m.score(x)) - float64(label)
	slope := make([]float64, len(m.weights))
	for i := range slope {
		slope[i] = errorTerm * m.weights[i]
	}
	return slope
}

// step takes one step of gradient descent on the mean loss over all the points.
func (m *logistic) step(points [][]float64, labels []int, rate float64) {
	slope := make([]float64, len(m.weights))
	biasSlope := 0.0
	for k := range points {
		errorTerm := fmath.Sigmoid(m.score(points[k])) - float64(labels[k])
		for i := range slope {
			slope[i] += errorTerm * points[k][i]
		}
		biasSlope += errorTerm
	}
	count := float64(len(points))
	for i := range slope {
		m.weights[i] -= rate * slope[i] / count
	}
	m.bias -= rate * biasSlope / count
}

// network has one hidden layer of tanh units: score = v·tanh(W·x + c) + b.
type network struct {
	w    [][]float64
	c    []float64
	v    []float64
	bias float64
}

func newNetwork(dim, hidden int, prng *algoviz.Prng) *network {
	n := &network{w: make([][]float64, hidden)}
	for j := 0; j < hidden; j++ {
		n.w[j] = make([]float64, dim)
		for i := 0; i < dim; i++ {
			n.w[j][i] = prng.NextGaussian()
		}
	}
	n.c = make([]float64, hidden)
	n.v = make([]float64, hidden)
	for j := 0; j < hidden; j++ {
		n.v[j] = prng.NextGaussian() * 0.5
	}
	return n
}

func (n *network) hidden(x []float64) []float64 {
	values := make([]float64, len(n.c))
	for j := range n.c {
		total := n.c[j]
		for i := range x {
			total += n.w[j][i] * x[i]
		}
		values[j] = fmath.Tanh(total)
	}
	return values
}

func (n *network) score(x []float64) float64 {
	h := n.hidden(x)
	total := n.bias
	for j := range h {
		total += n.v[j] * h[j]
	}
	return total
}

// inputSlope is backpropagation carried one step further than training needs: down to the input itself.
func (n *network) inputSlope(x []float64, label int) []float64 {
	h := n.hidden(x)
	total := n.bias
	for j := range h {
		total += n.v[j] * h[j]
	}
	errorTerm := fmath.Sigmoid(total) - float64(label)
	slope := make([]float64, len(x))
	for j := range h {
		back := errorTerm * n.v[j] * (1.0 - h[j]*h[j])
		for i := range x {
			slope[i] += back * n.w[j][i]
		}
	}
	return slope
}

// step takes one step of gradient descent on the mean loss over all the points.
func (n *network) step(points [][]float64, labels []int, rate float64) {
	hidden := len(n.c)
	dim := len(points[0])
	wSlope := make([][]float64, hidden)
	for j := range wSlope {
		wSlope[j] = make([]float64, dim)
	}
	cSlope := make([]float64, hidden)
	vSlope := make([]float64, hidden)
	biasSlope := 0.0
	for k := range points {
		h := n.hidden(points[k])
		total := n.bias
		for j := 0; j < hidden; j++ {
			total += n.v[j] * h[j]
		}
		errorTerm := fmath.Sigmoid(total) - float64(labels[k])
		biasSlope += errorTerm
		for j := 0; j < hidden; j++ {
			vSlope[j] += errorTerm * h[j]
			back := errorTerm * n.v[j] * (1.0 - h[j]*h[j])
			cSlope[j] += back
			for i := 0; i < dim; i++ {
				wSlope[j][i] += back * points[k][i]
			}
		}
	}
	count := float64(len(points))
	for j := 0; j < hidden; j++ {
		n.v[j] -= rate * vSlope[j] / count
		n.c[j] -= rate * cSlope[j] / count
		for i := 0; i < dim; i++ {
			n.w[j][i] -= rate * wSlope[j][i] / count
		}
	}
	n.bias -= rate * biasSlope / count
}

// meanLoss is the mean of -log(probability given to the true class).
func meanLoss(m model, d data) float64 {
	total := 0.0
	for k := range d.points {
		score := m.score(d.points[k])
		if d.labels[k] == 1 {
			total -= logSigmoid(score)
		} else {
			total -= logSigmoid(-score)
		}
	}
	return total / float64(len(d.points))
}

func predicts(m model, x []float64) int {
	if m.score(x) > 0.0 {
		return 1
	}
	return 0
}

// trueClassPercent is the probability the model gives to the point's true class, as a whole percentage.
func trueClassPercent(m model, x []float64, label int) int {
	score := m.score(x)
	if label != 1 {
		score = -score
	}
	return int(fmath.Sigmoid(score)*100.0 + 0.5)
}

// pickPoint finds a correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
//
// Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if
// the model gets every point wrong.
func pickPoint(m model, d data, rule string) int {
	points := d.points
	var ranked []int
	for k := range points {
		if predicts(m, points[k]) == d.labels[k] {
			ranked = append(ranked, k)
		}
	}
	for a := 1; a < len(ranked); a++ {
		b := a
		for b > 0 &&
			math.Abs(m.score(points[ranked[b]])) < math.Abs(m.score(points[ranked[b-1]])) {
			ranked[b], ranked[b-1] = ranked[b-1], ranked[b]
			b--
		}
	}
	if len(ranked) == 0 {
		return -1
	}
	switch rule {
	case "nearest":
		return ranked[0]
	case "surest":
		return ranked[len(ranked)-1]
	}
	return ranked[len(ranked)/2]
}

func sign(x float64) float64 {
	if x > 0.0 {
		return 1.0
	}
	if x < 0.0 {
		return -1.0
	}
	return 0.0
}

// moved is the point with every coordinate changed by `size` in its given direction (+1, -1 or 0).
func moved(x, directions []float64, size float64) []float64 {
	there := make([]float64, len(x))
	for i := range x {
		there[i] = x[i] + size*directions[i]
	}
	return there
}

// randomSigns picks up or down for each coordinate, by coin flip.
func randomSigns(prng *algoviz.Prng, dim int) []float64 {
	signs := make([]float64, dim)
	for i := 0; i < dim; i++ {
		if prng.NextInt(2) == 1 {
			signs[i] = 1.0
		} else {
			signs[i] = -1.0
		}
	}
	return signs
}

// boundaryLine is where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture.
func boundaryLine(m *logistic, plane *algoviz.Plane) [][2]float64 {
	wx := m.weights[0]
	wy := m.weights[1]
	var ends [][2]float64
	if wy != 0.0 {
		for _, x := range []float64{plane.XMin(), plane.XMax()} {
			y := -(m.bias + wx*x) / wy
			if plane.YMin() <= y && y <= plane.YMax() {
				ends = append(ends, [2]float64{x, y})
			}
		}
	}
	if wx != 0.0 {
		for _, y := range []float64{plane.YMin(), plane.YMax()} {
			x := -(m.bias + wy*y) / wx
			if plane.XMin() < x && x < plane.XMax() {
				ends = append(ends, [2]float64{x, y})
			}
		}
	}
	if len(ends) > 2 {
		return ends[:2]
	}
	return ends
}

// hundredths writes a value in hundredths, rounded half away from zero, so that it can be drawn as a bar.
func hundredths(x float64) int {
	scaled := x * 100.0
	if scaled >= 0.0 {
		return int(scaled + 0.5)
	}
	return -int(-scaled + 0.5)
}

func allHundredths(values []float64) []int {
	bars := make([]int, len(values))
	for i := range values {
		bars[i] = hundredths(values[i])
	}
	return bars
}

func attackRow(table *algoviz.Grid, label string, size float64, percent int, flipped bool) {
	row := table.AddRow(label)
	table.SetReal(row, 0, size)
	table.Set(row, 1, percent)
	if flipped {
		table.SetText(row, 2, "yes")
		table.Mark(row, 2, "target")
	} else {
		table.SetText(row, 2, "no")
	}
}

func segment(from, to []float64) [][2]float64 {
	return [][2]float64{{from[0], from[1]}, {to[0], to[1]}}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	dim := input.Get("dim").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	d := makeData(prng, input.Get("data"), dim)
	points := d.points
	labels := d.labels
	isNetwork := input.Get("model").Str() == "network"
	var m model
	if isNetwork {
		m = newNetwork(dim, input.Get("hidden").Int(), prng)
	} else {
		m = newLogistic(dim)
	}
	t.Legend("target", "Flipped")
	t.Legend("pivot", "The point attacked")
	t.Legend("done", "Gradient-sign step")
	t.Legend("visited", "Random step")

	flat := dim == 2 // two inputs can be drawn as a picture; more are drawn as bars
	var plane *algoviz.Plane
	var dots []int
	if flat {
		plane = t.Plane("points", input.Get("plane"))
		for k := range points {
			shape := "dot"
			if labels[k] == 1 {
				shape = "diamond"
			}
			dots = append(dots, plane.AddPoint(points[k][0], points[k][1], nil, shape))
		}
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "training loss")
	chart.Add("loss", 0, meanLoss(m, d))
	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	rate := input.Get("rate").Float()
	for epoch := 1; epoch <= epochs; epoch++ {
		m.step(points, labels, rate)
		if epoch%every == 0 || epoch == epochs {
			chart.Add("loss", float64(epoch), meanLoss(m, d))
		}
	}
	right := 0
	for k := range points {
		if predicts(m, points[k]) == labels[k] {
			right++
		}
	}
	t.Set("training accuracy %", int(float64(right)*100.0/float64(len(points))+0.5))
	if flat {
		plane.SetField(33, 33, func(x, y float64) float64 { return fmath.Sigmoid(m.score([]float64{x, y})) }, false)
		if line, ok := m.(*logistic); ok {
			ends := boundaryLine(line, plane)
			if len(ends) == 2 {
				plane.Path("boundary", ends, false, nil)
			}
		}
	}

	target := pickPoint(m, d, input.Get("pick").Str())
	if target < 0 {
		t.Note("The classifier gets every point wrong: there is no correct answer to flip")
		return
	}
	point := points[target]
	label := labels[target]
	slope := m.inputSlope(point, label)
	directions := make([]float64, dim)
	for i := 0; i < dim; i++ {
		directions[i] = sign(slope[i])
	}
	table := t.Table("attack", []string{}, []string{"step size", "true class %", "flipped"})
	before := trueClassPercent(m, point, label)
	t.Set("true class % before", before)
	var inputs *algoviz.Array
	if flat {
		plane.Mark(dots[target], "pivot")
		t.Note("The point attacked is a class " + strconv.Itoa(label) + " point the classifier gives " + strconv.Itoa(before) +
			"% to; the loss rises fastest along the gradient's signs")
	} else {
		inputs = t.Array("input x 100", allHundredths(point))
		t.Note("A class " + strconv.Itoa(label) + " point with " + strconv.Itoa(dim) + " inputs, given " + strconv.Itoa(before) +
			"%; each bar is one input, in hundredths")
	}

	// Try steps of growing size along the signs of the gradient until the answer flips.
	found := 0.0
	foundHundredths := 0 // the step size as a whole number of hundredths, for the notes
	mark := -1
	for _, step := range input.Get("sizes").Ints() {
		size := float64(step) / 100.0
		there := moved(point, directions, size)
		flipped := predicts(m, there) != label
		attackRow(table, "sign step", size, trueClassPercent(m, there, label), flipped)
		if flat {
			if mark < 0 {
				shape := "dot"
				if label == 1 {
					shape = "diamond"
				}
				mark = plane.AddPoint(there[0], there[1], "moved", shape)
			} else {
				plane.Move(mark, there[0], there[1])
			}
			plane.Path("sign step", segment(point, there), false, "done")
		}
		if flipped {
			found = size
			foundHundredths = step
			if flat {
				plane.Mark(mark, "target")
			}
			break
		}
	}
	if foundHundredths == 0 {
		t.Note("None of these step sizes flips the answer: this point is too far from the boundary for them")
		return
	}
	t.Set("smallest step that flips", found)

	var walk *algoviz.Plot
	if !flat {
		// Change the inputs one at a time and watch the score: every change pushes it the same way.
		walk = t.Plot("score", []string{"sign step", "random step"}, "inputs changed", "score (below 0 is class 0)")
		current := slices.Clone(point)
		walk.Add("sign step", 0, m.score(current))
		for i := 0; i < dim; i++ {
			current[i] = point[i] + found*directions[i]
			inputs.Set(i, hundredths(current[i]))
			walk.Add("sign step", float64(i+1), m.score(current))
		}
	}

	tries := input.Get("random").Int()
	flips := 0
	for k := 0; k < tries; k++ {
		signs := randomSigns(prng, dim)
		there := moved(point, signs, found)
		flipped := predicts(m, there) != label
		if flipped {
			flips++
		}
		if flat {
			attackRow(table, "random "+strconv.Itoa(k+1), found, trueClassPercent(m, there, label), flipped)
			plane.Path("random "+strconv.Itoa(k+1), segment(point, there), false, "visited")
		} else if k == 0 {
			current := slices.Clone(point)
			walk.Add("random step", 0, m.score(current))
			for i := 0; i < dim; i++ {
				current[i] = there[i]
				walk.Add("random step", float64(i+1), m.score(current))
			}
		}
	}
	if tries > 0 {
		t.Set("random steps tried", tries)
		t.Set("random steps that flipped", flips)
	}
	switch {
	case !flat && tries > 0:
		t.Note("Each input moved by " + strconv.Itoa(foundHundredths) + " hundredths; all " + strconv.Itoa(dim) +
			" changes push the score the same way and add up. Of " + strconv.Itoa(tries) +
			" random steps of the same size, " + strconv.Itoa(flips) + " flipped the answer")
	case !flat:
		t.Note("Each input moved by " + strconv.Itoa(foundHundredths) + " hundredths; all " + strconv.Itoa(dim) +
			" changes push the score the same way and add up")
	case tries > 0 && flips == 0:
		t.Note("None of " + strconv.Itoa(tries) + " random steps of the same size flips the answer, though with only two" +
			" coordinates about one in four would by chance")
	case tries > 0:
		t.Note(strconv.Itoa(tries-flips) + " of " + strconv.Itoa(tries) + " random steps of the same size leave the answer alone; with only" +
			" two coordinates, one random choice of signs in four is the gradient's own")
	default:
		t.Note("A step of " + strconv.Itoa(foundHundredths) +
			" hundredths per coordinate is enough to carry the point across the boundary")
	}
}
