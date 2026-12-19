// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
package gradientboosting

import (
	"slices"

	"algoviz"
)

// stump is a regression tree with one split: left for x below the threshold, right from it on.
type stump struct {
	threshold, left, right float64
}

func (s stump) predict(x float64) float64 {
	if x < s.threshold {
		return s.left
	}
	return s.right
}

// model is what boosting returns: the starting constant and the stumps, in the order they were added.
type model struct {
	base   float64
	stumps []stump
}

// sortedDistinct returns the values in increasing order, each once.
func sortedDistinct(values []float64) []float64 {
	sorted := slices.Clone(values)
	slices.Sort(sorted)
	return slices.Compact(sorted)
}

// fitStump returns the stump with the smallest squared error on the targets. False if every x is
// the same.
//
// Each side predicts the mean of its targets. A threshold is tried halfway between each two
// neighbouring x values; of equally good ones the first wins.
func fitStump(xs, targets []float64) (stump, bool) {
	values := sortedDistinct(xs)
	var best stump
	found := false
	bestError := 0.0
	for k := 0; k+1 < len(values); k++ {
		threshold := (values[k] + values[k+1]) / 2.0
		leftSum := 0.0
		leftCount := 0
		rightSum := 0.0
		rightCount := 0
		for i := range xs {
			if xs[i] < threshold {
				leftSum += targets[i]
				leftCount++
			} else {
				rightSum += targets[i]
				rightCount++
			}
		}
		s := stump{threshold, leftSum / float64(leftCount), rightSum / float64(rightCount)}
		e := 0.0
		for i := range xs {
			miss := targets[i] - s.predict(xs[i])
			e += miss * miss
		}
		if !found || e < bestError {
			best = s
			found = true
			bestError = e
		}
	}
	return best, found
}

// modelValue is what the boosted model predicts at x: the starting constant plus a fraction of
// every stump, in order.
func modelValue(base, rate float64, stumps []stump, x float64) float64 {
	value := base
	for _, s := range stumps {
		value += rate * s.predict(x)
	}
	return value
}

// modelLine draws the model as a staircase across the plane: flat between thresholds, a step at
// each one.
func modelLine(plane *algoviz.Plane, base, rate float64, stumps []stump) [][2]float64 {
	var all []float64
	for _, s := range stumps {
		all = append(all, s.threshold)
	}
	thresholds := sortedDistinct(all)
	var line [][2]float64
	start := plane.XMin()
	for _, threshold := range thresholds {
		step := modelValue(base, rate, stumps, start)
		line = append(line, [2]float64{start, step})
		line = append(line, [2]float64{threshold, step})
		start = threshold
	}
	value := modelValue(base, rate, stumps, start)
	line = append(line, [2]float64{start, value})
	line = append(line, [2]float64{plane.XMax(), value})
	return line
}

func stumpLine(plane *algoviz.Plane, s stump) [][2]float64 {
	return [][2]float64{
		{plane.XMin(), s.left}, {s.threshold, s.left},
		{s.threshold, s.right}, {plane.XMax(), s.right}}
}

func meanSquaredError(residuals []float64) float64 {
	total := 0.0
	for _, r := range residuals {
		total += r * r
	}
	return total / float64(len(residuals))
}

// gradientBoosting boosts stumps for squared error. Returns the starting constant and the stumps.
func gradientBoosting(data, errors *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, xs, ys []float64,
	rate float64, rounds int) model {
	// Start from the best constant: the mean.
	base := 0.0
	for _, y := range ys {
		base += y
	}
	base /= float64(len(ys))
	var stumps []stump
	data.Path("model", modelLine(data, base, rate, stumps), false, "path")

	// For squared error the negative gradient is the residual: what is still left to explain.
	var predictions, residuals []float64
	var points []int
	for i := range xs {
		predictions = append(predictions, base)
		residuals = append(residuals, ys[i]-base)
		points = append(points, errors.Add(xs[i], residuals[i]))
	}
	chart.Add("error", 0, meanSquaredError(residuals))

	for round := 1; round <= rounds; round++ {
		t.Set("round", round)
		s, ok := fitStump(xs, residuals)
		if !ok {
			t.Note("Every point has the same x, so no stump can split them: the mean is already the best model")
			break
		}
		errors.Path("stump", stumpLine(errors, s), false, "active")
		t.Set("threshold", s.threshold)
		stumps = append(stumps, s)
		// Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
		for i := range xs {
			predictions[i] = predictions[i] + rate*s.predict(xs[i])
			residuals[i] = ys[i] - predictions[i]
			errors.Move(points[i], xs[i], residuals[i])
		}
		data.Path("model", modelLine(data, base, rate, stumps), false, "path")
		chart.Add("error", float64(round), meanSquaredError(residuals))
	}
	return model{base, stumps}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Model")
	t.Legend("active", "Stump")
	data := t.Plane("data", input.Get("plane"))
	var xs, ys []float64
	for _, point := range input.Get("points").Items() {
		data.Add(point.At(0).Float(), point.At(1).Float())
		xs = append(xs, point.At(0).Float())
		ys = append(ys, point.At(1).Float())
	}
	errors := t.Plane("residuals", input.Get("residual_plane"))
	chart := t.Plot("error", []string{"error"}, "round", "mean squared error")
	rate := input.Get("learning_rate").Float()
	t.Set("learning rate", rate)
	gradientBoosting(data, errors, chart, t, xs, ys, rate, input.Get("rounds").Int())
}
