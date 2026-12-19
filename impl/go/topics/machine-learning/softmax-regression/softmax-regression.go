// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
package softmaxregression

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// colours: the colour of group k on the plane is the colour of state colours[k], so a region can match its points.
var colours = []string{"tree", "active", "done", "pivot"}

// scores returns each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b.
func scores(weights [][3]float64, x, y float64) []float64 {
	z := make([]float64, len(weights))
	for k := range weights {
		z[k] = weights[k][0]*x + weights[k][1]*y + weights[k][2]
	}
	return z
}

func largest(values []float64) float64 {
	top := values[0]
	for _, value := range values {
		if value > top {
			top = value
		}
	}
	return top
}

// probabilities is the softmax of the scores, shifted by the largest score so that no exponential overflows.
func probabilities(weights [][3]float64, x, y float64) []float64 {
	z := scores(weights, x, y)
	top := largest(z)
	p := make([]float64, len(z))
	for k := range z {
		p[k] = fmath.Exp(z[k] - top)
	}
	total := 0.0
	for _, value := range p {
		total += value
	}
	for k := range p {
		p[k] /= total
	}
	return p
}

// crossEntropy is the average of -log(probability given to the right class).
func crossEntropy(weights [][3]float64, xs, ys []float64, labels []int) float64 {
	total := 0.0
	for i := range xs {
		z := scores(weights, xs[i], ys[i])
		top := largest(z)
		spread := 0.0
		for _, score := range z {
			spread += fmath.Exp(score - top)
		}
		// -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
		total += top + fmath.Log(spread) - z[labels[i]]
	}
	return total / float64(len(xs))
}

// predict returns the class with the highest score; the earliest of several equal.
func predict(weights [][3]float64, x, y float64) int {
	z := scores(weights, x, y)
	best := 0
	for k := 1; k < len(z); k++ {
		if z[k] > z[best] {
			best = k
		}
	}
	return best
}

// clip returns the part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
func clip(polygon [][2]float64, a, b, c float64) [][2]float64 {
	var kept [][2]float64
	for k := range polygon {
		p := polygon[k]
		q := polygon[(k+1)%len(polygon)]
		pSide := a*p[0] + b*p[1] + c
		qSide := a*q[0] + b*q[1] + c
		if pSide >= 0.0 {
			kept = append(kept, p)
		}
		if (pSide >= 0.0) != (qSide >= 0.0) {
			share := pSide / (pSide - qSide)
			kept = append(kept, [2]float64{p[0] + share*(q[0]-p[0]), p[1] + share*(q[1]-p[1])})
		}
	}
	return kept
}

// region is where class k scores at least as high as every other class: the plane cut by one line per rival.
func region(plane *algoviz.Plane, weights [][3]float64, k int) [][2]float64 {
	polygon := [][2]float64{
		{plane.XMin(), plane.YMin()}, {plane.XMax(), plane.YMin()},
		{plane.XMax(), plane.YMax()}, {plane.XMin(), plane.YMax()}}
	for j := range weights {
		if j != k && len(polygon) > 0 {
			polygon = clip(polygon, weights[k][0]-weights[j][0], weights[k][1]-weights[j][1],
				weights[k][2]-weights[j][2])
		}
	}
	if len(polygon) >= 3 {
		return polygon
	}
	return nil
}

// softmaxRegression starts with every score zero and takes one step downhill per epoch. Returns the weights,
// one row per class.
func softmaxRegression(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	xs, ys []float64, labels []int, classes int, rate float64, epochs, every int) [][3]float64 {
	n := len(xs)
	weights := make([][3]float64, classes)
	for epoch := 1; epoch <= epochs; epoch++ {
		chart.Add("loss", float64(epoch-1), crossEntropy(weights, xs, ys, labels))
		// The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
		slopes := make([][3]float64, classes)
		for i := 0; i < n; i++ {
			p := probabilities(weights, xs[i], ys[i])
			for k := 0; k < classes; k++ {
				target := 0.0
				if labels[i] == k {
					target = 1.0
				}
				err := p[k] - target
				slopes[k][0] += err * xs[i]
				slopes[k][1] += err * ys[i]
				slopes[k][2] += err
			}
		}
		for k := 0; k < classes; k++ {
			for m := 0; m < 3; m++ {
				weights[k][m] -= rate * slopes[k][m] / float64(n)
			}
		}

		if epoch%every == 0 || epoch == epochs {
			t.Set("epoch", epoch)
			for k := 0; k < classes; k++ {
				for m := 0; m < 3; m++ {
					table.SetReal(k, m, weights[k][m])
				}
				plane.Path("class "+strconv.Itoa(k+1), region(plane, weights, k), true, colours[k])
			}
			wrong := 0
			for i := 0; i < n; i++ {
				if predict(weights, xs[i], ys[i]) != labels[i] {
					wrong++
				}
			}
			t.Set("mistakes", wrong)
		}
	}
	chart.Add("loss", float64(epochs), crossEntropy(weights, xs, ys, labels))
	return weights
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	classes := 0
	for _, item := range input.Get("points").Items() {
		classes = max(classes, item.At(2).Int()+1)
	}
	for k := 0; k < classes; k++ {
		t.Legend(colours[k], "Class "+strconv.Itoa(k+1))
	}
	plane := t.Plane("data", input.Get("plane"))
	var xs, ys []float64
	var labels []int
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, label)
		xs = append(xs, item.At(0).Float())
		ys = append(ys, item.At(1).Float())
		labels = append(labels, label)
	}
	names := []string{}
	for k := 0; k < classes; k++ {
		names = append(names, "class "+strconv.Itoa(k+1))
	}
	table := t.Table("weights", names, []string{"w_x", "w_y", "b"})
	chart := t.Plot("loss", []string{"loss"}, "epoch", "cross-entropy")
	softmaxRegression(plane, table, chart, t, xs, ys, labels, classes, input.Get("learning_rate").Float(),
		input.Get("epochs").Int(), input.Get("every").Int())
}
