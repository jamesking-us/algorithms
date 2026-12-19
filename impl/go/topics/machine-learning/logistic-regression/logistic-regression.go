// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
package logisticregression

import (
	"math"

	"algoviz"
	"algoviz/fmath"
)

// weights is the learned line w1·x + w2·y + b = 0: the probability of class 1 is one half on it.
type weights struct {
	w1, w2, b float64
}

// logLoss is the average of -log(probability the model gave to the right class).
func logLoss(xs, ys []float64, labels []int, w1, w2, b float64) float64 {
	total := 0.0
	for i := range xs {
		z := w1*xs[i] + w2*ys[i] + b
		margin := -z
		if labels[i] == 1 {
			margin = z
		}
		// -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
		total += fmath.Log(1.0 + fmath.Exp(-margin))
	}
	return total / float64(len(xs))
}

// mistakes counts the points on the wrong side of the line where the probability is one half.
func mistakes(xs, ys []float64, labels []int, w1, w2, b float64) int {
	wrong := 0
	for i := range xs {
		predicted := 0
		if w1*xs[i]+w2*ys[i]+b > 0.0 {
			predicted = 1
		}
		if predicted != labels[i] {
			wrong++
		}
	}
	return wrong
}

// boundary returns two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane.
// None if there is no line.
func boundary(plane *algoviz.Plane, w1, w2, b float64) [][2]float64 {
	if w1 == 0.0 && w2 == 0.0 {
		return nil
	}
	if math.Abs(w2) >= math.Abs(w1) { // closer to horizontal: one end on the left edge, one on the right
		return [][2]float64{
			{plane.XMin(), -(w1*plane.XMin() + b) / w2},
			{plane.XMax(), -(w1*plane.XMax() + b) / w2}}
	}
	return [][2]float64{
		{-(w2*plane.YMin() + b) / w1, plane.YMin()},
		{-(w2*plane.YMax() + b) / w1, plane.YMax()}}
}

// logisticRegression starts with no line and takes one step downhill on the loss per epoch.
// Returns w1, w2 and b.
func logisticRegression(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, xs, ys []float64,
	labels []int, rate float64, epochs int) weights {
	w1 := 0.0
	w2 := 0.0
	b := 0.0
	n := float64(len(xs))
	wrong := mistakes(xs, ys, labels, w1, w2, b)
	t.Set("mistakes", wrong)
	chart.Add("loss", 0, logLoss(xs, ys, labels, w1, w2, b))
	for epoch := 1; epoch <= epochs; epoch++ {
		// The slope of the loss: each point pulls in proportion to how wrong its probability is.
		slope1 := 0.0
		slope2 := 0.0
		slopeB := 0.0
		for i := range xs {
			e := fmath.Sigmoid(w1*xs[i]+w2*ys[i]+b) - float64(labels[i])
			slope1 += e * xs[i]
			slope2 += e * ys[i]
			slopeB += e
		}
		w1 -= rate * slope1 / n
		w2 -= rate * slope2 / n
		b -= rate * slopeB / n
		plane.Path("boundary", boundary(plane, w1, w2, b), false, nil)
		stillWrong := mistakes(xs, ys, labels, w1, w2, b)
		if stillWrong != wrong {
			wrong = stillWrong
			t.Set("mistakes", wrong)
		}
		chart.Add("loss", float64(epoch), logLoss(xs, ys, labels, w1, w2, b))
	}
	return weights{w1, w2, b}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	items := input.Get("points").Items()
	xs := make([]float64, len(items))
	ys := make([]float64, len(items))
	labels := make([]int, len(items))
	for i, item := range items {
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, item.At(2).Int())
		xs[i] = item.At(0).Float()
		ys[i] = item.At(1).Float()
		labels[i] = item.At(2).Int()
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "log loss")
	logisticRegression(plane, chart, t, xs, ys, labels, input.Get("learning_rate").Float(), input.Get("epochs").Int())
}
