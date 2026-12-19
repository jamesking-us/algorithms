// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
package doubledescent

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// target is the curve the data are noisy samples of.
func target(x float64) float64 {
	return fmath.Sin(3.0 * x)
}

// legendre gives the first `count` Legendre polynomials at x, by their three-term recurrence.
func legendre(x float64, count int) []float64 {
	values := make([]float64, max(count, 2))
	values[0] = 1.0
	values[1] = x
	for k := 1; k < count-1; k++ {
		values[k+1] = (float64(2*k+1)*x*values[k] - float64(k)*values[k-1]) / float64(k+1)
	}
	if count >= 2 {
		return values
	}
	return []float64{1.0}
}

// solve solves a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten.
func solve(a [][]float64, b []float64) []float64 {
	n := len(b)
	for column := 0; column < n; column++ {
		pivot := column
		for row := column + 1; row < n; row++ {
			if math.Abs(a[row][column]) > math.Abs(a[pivot][column]) {
				pivot = row
			}
		}
		a[column], a[pivot] = a[pivot], a[column]
		b[column], b[pivot] = b[pivot], b[column]
		for row := column + 1; row < n; row++ {
			factor := a[row][column] / a[column][column]
			for k := column; k < n; k++ {
				a[row][k] -= factor * a[column][k]
			}
			b[row] -= factor * b[column]
		}
	}
	x := make([]float64, n)
	for row := n - 1; row >= 0; row-- {
		total := b[row]
		for k := row + 1; k < n; k++ {
			total -= a[row][k] * x[k]
		}
		x[row] = total / a[row][row]
	}
	return x
}

func square(n int) [][]float64 {
	m := make([][]float64, n)
	for i := range m {
		m[i] = make([]float64, n)
	}
	return m
}

// fit finds the weights w minimising |features·w - ys|² + ridge·|w|².
//
// As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
// points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
// (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
func fit(features [][]float64, ys []float64, ridge float64) []float64 {
	n := len(ys)
	p := len(features[0])
	if p <= n {
		gram := square(p)
		right := make([]float64, p)
		for i := 0; i < p; i++ {
			for j := 0; j < p; j++ {
				total := 0.0
				for k := 0; k < n; k++ {
					total += features[k][i] * features[k][j]
				}
				gram[i][j] = total
			}
			gram[i][i] += ridge
			total := 0.0
			for k := 0; k < n; k++ {
				total += features[k][i] * ys[k]
			}
			right[i] = total
		}
		return solve(gram, right)
	}
	gram := square(n)
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			total := 0.0
			for k := 0; k < p; k++ {
				total += features[i][k] * features[j][k]
			}
			gram[i][j] = total
		}
		gram[i][i] += ridge
	}
	a := solve(gram, slices.Clone(ys))
	weights := make([]float64, p)
	for k := 0; k < p; k++ {
		total := 0.0
		for i := 0; i < n; i++ {
			total += features[i][k] * a[i]
		}
		weights[k] = total
	}
	return weights
}

func predict(weights []float64, x float64) float64 {
	basis := legendre(x, len(weights))
	total := 0.0
	for k := range weights {
		total += weights[k] * basis[k]
	}
	return total
}

func meanSquaredError(weights, xs, ys []float64) float64 {
	total := 0.0
	for k := range xs {
		gap := predict(weights, xs[k]) - ys[k]
		total += gap * gap
	}
	return total / float64(len(xs))
}

// thousandths is an error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent.
func thousandths(x float64) int {
	return int(x*1000.0 + 0.5)
}

func clamp(value, low, high float64) float64 {
	if value < low {
		return low
	}
	if value > high {
		return high
	}
	return value
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	count := input.Get("points").Int()
	noise := input.Get("noise").Float()
	ridge := input.Get("ridge").Float()
	sizes := input.Get("sizes").Ints()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	// Training points evenly spaced, each a sample of the curve plus noise.
	xs := make([]float64, count)
	ys := make([]float64, count)
	for k := 0; k < count; k++ {
		x := 0.0
		if count > 1 {
			x = -0.95 + 1.9*float64(k)/float64(count-1)
		}
		bump := prng.NextGaussian()
		xs[k] = x
		ys[k] = target(x) + noise*bump
	}
	// Test points: the curve itself, on a fine grid.
	grid := input.Get("grid").Int()
	testXs := make([]float64, grid)
	testYs := make([]float64, grid)
	for k := 0; k < grid; k++ {
		testXs[k] = -1.0 + 2.0*float64(k)/float64(grid-1)
		testYs[k] = target(testXs[k])
	}

	t.Legend("done", "The true curve")
	t.Legend("target", "The fitted curve")
	plane := t.Plane("data", input.Get("plane"))
	low := plane.YMin()
	high := plane.YMax()
	var truth [][2]float64
	for k := 0; k < grid; k++ {
		truth = append(truth, [2]float64{testXs[k], testYs[k]})
	}
	plane.Path("truth", truth, false, "done")
	for k := 0; k < count; k++ {
		plane.Add(xs[k], clamp(ys[k], low, high))
	}
	chart := t.Plot("error", []string{"test", "train"}, "features", "mean squared error")
	t.Set("training points", count)

	worst := 0
	worstError := 0.0
	lastError := 0.0
	for index, p := range sizes {
		features := make([][]float64, count)
		for k := 0; k < count; k++ {
			features[k] = legendre(xs[k], p)
		}
		weights := fit(features, ys, ridge)
		trainError := meanSquaredError(weights, xs, ys)
		testError := meanSquaredError(weights, testXs, testYs)
		t.Set("features", p)
		// A fit that leaves the picture is drawn along its edge.
		var curve [][2]float64
		for _, x := range testXs {
			curve = append(curve, [2]float64{x, clamp(predict(weights, x), low, high)})
		}
		plane.Path("fit", curve, false, "target")
		chart.Add("train", float64(p), trainError)
		chart.Add("test", float64(p), testError)
		if p == count {
			lead := strconv.Itoa(p) + " features for " + strconv.Itoa(count) + " points: "
			if ridge > 1e-6 {
				t.Note(lead + "the fit could reach every point, but the ridge makes the weights that takes too costly")
			} else if noise == 0.0 {
				t.Note(lead + "one fit passes through them all, and with no noise in the points it lies on the curve")
			} else {
				t.Note(lead + "the fit must pass through every noisy point, and only one fit can")
			}
		}
		if index == 0 || testError > worstError {
			worst = p
			worstError = testError
		}
		lastError = testError
	}

	t.Set("worst test error at features", worst)
	t.Set("worst test error x 1000", thousandths(worstError))
	t.Set("last test error x 1000", thousandths(lastError))
	if worstError > 10.0*lastError && count-2 <= worst && worst <= count+2 {
		t.Note("Test error peaks at " + strconv.Itoa(worst) + " features, where the model can only just fit the " + strconv.Itoa(count) +
			" points, and falls again beyond")
	} else {
		t.Note("No peak stands out near " + strconv.Itoa(count) + " features in this sweep")
	}
}
