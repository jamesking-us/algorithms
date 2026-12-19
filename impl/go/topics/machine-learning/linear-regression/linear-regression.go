// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
package linearregression

import (
	"slices"

	"algoviz"
)

// line is a line y = w·x + b.
type line struct {
	w, b float64
}

// meanSquaredError is the average of the squared vertical distances from the points to the line.
func meanSquaredError(xs, ys []float64, w, b float64) float64 {
	total := 0.0
	for i := range xs {
		residual := (w*xs[i] + b) - ys[i]
		total += residual * residual
	}
	return total / float64(len(xs))
}

// gradient is how fast the error grows as w grows, and as b grows.
func gradient(xs, ys []float64, w, b float64) line {
	sumW := 0.0
	sumB := 0.0
	for i := range xs {
		residual := (w*xs[i] + b) - ys[i]
		sumW += residual * xs[i]
		sumB += residual
	}
	return line{2.0 * sumW / float64(len(xs)), 2.0 * sumB / float64(len(xs))}
}

// closedForm is the least-squares line worked out directly: w = covariance(x, y) / variance(x).
func closedForm(xs, ys []float64) line {
	sumX := 0.0
	sumY := 0.0
	for i := range xs {
		sumX += xs[i]
		sumY += ys[i]
	}
	meanX := sumX / float64(len(xs))
	meanY := sumY / float64(len(xs))
	if slices.Min(xs) == slices.Max(xs) {
		return line{0.0, meanY} // every x is the same: no slope can be measured, so take the flat line
	}
	covariance := 0.0
	variance := 0.0
	for i := range xs {
		covariance += (xs[i] - meanX) * (ys[i] - meanY)
		variance += (xs[i] - meanX) * (xs[i] - meanX)
	}
	w := covariance / variance
	return line{w, meanY - w*meanX}
}

// ends returns the two ends of y = w·x + b at the left and right edges of the plane.
func ends(plane *algoviz.Plane, w, b float64) [][2]float64 {
	return [][2]float64{
		{plane.XMin(), w*plane.XMin() + b},
		{plane.XMax(), w*plane.XMax() + b}}
}

// linearRegression starts from a flat line and takes `steps` steps downhill on the error. Returns w
// and b.
func linearRegression(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, xs, ys []float64,
	rate float64, steps int) line {
	w := 0.0
	b := 0.0
	plane.Path("fit", ends(plane, w, b), false, nil)
	chart.Add("error", 0, meanSquaredError(xs, ys, w, b))
	for step := 1; step <= steps; step++ {
		slope := gradient(xs, ys, w, b)
		w -= rate * slope.w
		b -= rate * slope.b
		plane.Path("fit", ends(plane, w, b), false, nil)
		t.Set("w", w)
		t.Set("b", b)
		chart.Add("error", float64(step), meanSquaredError(xs, ys, w, b))
	}
	return line{w, b}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	points := input.Get("points").Items()
	xs := make([]float64, len(points))
	ys := make([]float64, len(points))
	for i := range xs {
		xs[i] = points[i].At(0).Float()
		ys[i] = points[i].At(1).Float()
	}
	for i := range xs {
		plane.Add(xs[i], ys[i])
	}
	chart := t.Plot("error", []string{"error"}, "step", "mean squared error")
	linearRegression(plane, chart, t, xs, ys, input.Get("learning_rate").Float(), input.Get("steps").Int())
	if input.Get("compare").Bool() {
		exact := closedForm(xs, ys)
		plane.Path("exact", ends(plane, exact.w, exact.b), false, "path")
		t.Set("exact w", exact.w)
		t.Set("exact b", exact.b)
		t.Note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit")
	}
}
