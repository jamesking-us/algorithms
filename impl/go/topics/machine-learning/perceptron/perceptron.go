// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
package perceptron

import (
	"math"
	"strconv"

	"algoviz"
)

// weights is the learned line w1·x + w2·y + b = 0, and whether an epoch passed without a mistake.
type weights struct {
	w1, w2, b float64
	converged bool
}

// predict gives class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise.
func predict(w1, w2, b, x, y float64) int {
	if w1*x+w2*y+b > 0.0 {
		return 1
	}
	return 0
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

// perceptron returns the weights w1, w2, b and whether an epoch passed without a mistake.
func perceptron(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, points, labels []int, maxEpochs int) weights {
	w1 := 0.0
	w2 := 0.0
	b := 0.0
	for epoch := 1; epoch <= maxEpochs; epoch++ {
		t.Set("epoch", epoch)
		mistakes := 0
		for i := range points {
			plane.Probe(points[i])
			x := plane.X(points[i])
			y := plane.Y(points[i])
			e := labels[i] - predict(w1, w2, b, x, y)
			if e != 0 {
				// The update rule: add the point to the weights if it should be on the
				// positive side, subtract it if it should be on the other.
				mistakes++
				plane.Mark(points[i], "active")
				w1 += float64(e) * x
				w2 += float64(e) * y
				b += float64(e)
				plane.Path("boundary", boundary(plane, w1, w2, b), false, nil)
				plane.Mark(points[i], "idle")
			}
		}
		chart.Add("mistakes", float64(epoch), float64(mistakes))
		if mistakes == 0 {
			plane.Path("boundary", boundary(plane, w1, w2, b), false, "path")
			return weights{w1, w2, b, true}
		}
	}
	t.Note("Stopped at the limit of " + strconv.Itoa(maxEpochs) + " epochs: the last one still made mistakes")
	return weights{w1, w2, b, false}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points, labels []int
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, label)
		points = append(points, point)
		labels = append(labels, label)
	}
	chart := t.Plot("mistakes", []string{"mistakes"}, "epoch", "mistakes")
	perceptron(plane, chart, t, points, labels, input.Get("max_epochs").Int())
}
