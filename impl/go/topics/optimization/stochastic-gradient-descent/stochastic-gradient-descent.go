// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
// full-batch descent.
package stochasticgradientdescent

import (
	"slices"

	"algoviz"
)

// meanSquaredError is the average squared vertical distance from the points to the line y = w·x + b, over
// all the data.
func meanSquaredError(xs, ys []float64, w, b float64) float64 {
	total := 0.0
	for i := range xs {
		residual := (w*xs[i] + b) - ys[i]
		total += residual * residual
	}
	return total / float64(len(xs))
}

// gradient is the slope of the mean squared error over the points in batch only, along w and b: an
// estimate of the full slope.
func gradient(xs, ys []float64, batch []int, w, b float64) (float64, float64) {
	sumW := 0.0
	sumB := 0.0
	for _, i := range batch {
		residual := (w*xs[i] + b) - ys[i]
		sumW += residual * xs[i]
		sumB += residual
	}
	return 2.0 * sumW / float64(len(batch)), 2.0 * sumB / float64(len(batch))
}

// line gives the two ends of y = w·x + b at the left and right edges of the plane.
func line(plane *algoviz.Plane, w, b float64) [][2]float64 {
	return [][2]float64{{plane.XMin(), w*plane.XMin() + b}, {plane.XMax(), w*plane.XMax() + b}}
}

// train trains both fits for epochs passes over the data.
func train(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, xs, ys []float64, rate,
	decay float64, batchSize, epochs int, prng *algoviz.Prng) {
	n := len(xs)
	var every []int
	for i := 0; i < n; i++ {
		every = append(every, i)
	}
	w := 0.0 // the minibatch fit
	b := 0.0
	fullW := 0.0 // the full-batch fit
	fullB := 0.0
	plane.Path("minibatch fit", line(plane, w, b), false, "tree")
	plane.Path("full-batch fit", line(plane, fullW, fullB), false, "active")
	startError := meanSquaredError(xs, ys, w, b)
	chart.Add("minibatch", 0, startError)
	chart.Add("full batch", 0, startError)
	updates := 0

	for epoch := 0; epoch < epochs; epoch++ {
		t.Set("epoch", epoch+1)
		step := rate / (1.0 + decay*float64(epoch)) // the learning rate, shrinking each epoch if decay > 0
		t.Set("rate", step)
		// A fresh random order each epoch; consecutive slices of it are the batches.
		order := slices.Clone(every)
		algoviz.Shuffle(prng, order)
		for first := 0; first < n; first += batchSize {
			batch := slices.Clone(order[first:min(first+batchSize, n)])
			plane.MarkAll(batch, "frontier")
			slopeW, slopeB := gradient(xs, ys, batch, w, b)
			w -= step * slopeW
			b -= step * slopeB
			updates++
			plane.Path("minibatch fit", line(plane, w, b), false, "tree")
			chart.Add("minibatch", float64(epoch)+float64(first+len(batch))/float64(n), meanSquaredError(xs, ys, w, b))
			plane.MarkAll(batch, "idle")
		}
		t.Set("minibatch updates", updates)

		// Full-batch descent takes one step per pass, on the exact slope.
		slopeW, slopeB := gradient(xs, ys, every, fullW, fullB)
		fullW -= step * slopeW
		fullB -= step * slopeB
		plane.Path("full-batch fit", line(plane, fullW, fullB), false, "active")
		chart.Add("full batch", float64(epoch+1), meanSquaredError(xs, ys, fullW, fullB))
	}

	t.Set("w", w)
	t.Set("b", b)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	points := input.Get("points").Items()
	xs := make([]float64, len(points))
	ys := make([]float64, len(points))
	for i := range points {
		xs[i] = points[i].At(0).Float()
		ys[i] = points[i].At(1).Float()
	}
	for i := range xs {
		plane.Add(xs[i], ys[i])
	}
	t.Legend("frontier", "In this batch")
	t.Legend("tree", "Minibatch fit")
	t.Legend("active", "Full-batch fit")
	chart := t.Plot("error", []string{"minibatch", "full batch"}, "epoch", "mean squared error")
	train(plane, chart, t, xs, ys, input.Get("rate").Float(), input.Get("decay").Float(),
		input.Get("batch_size").Int(), input.Get("epochs").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
