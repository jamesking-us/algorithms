// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
package bayesianoptimization

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// squareRoot is Newton's method, written out so that every language computes the same digits: start
// above the root and step down until the steps stop getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	root := 1.0
	if x > 1.0 {
		root = x
	}
	for {
		closer := 0.5 * (root + x/root)
		if closer >= root {
			return root
		}
		root = closer
	}
}

// objective is the function being optimised: a sum of bell-shaped bumps, each given as centre, width and
// height.
func objective(bumps [][3]float64, x float64) float64 {
	total := 0.0
	for _, bump := range bumps {
		z := (x - bump[0]) / bump[1]
		total += bump[2] * fmath.Exp(-z*z)
	}
	return total
}

// kernel says how strongly the values at two points are expected to agree: signal^2 when they coincide,
// falling off with distance on the scale of length.
func kernel(a, b, length, signal float64) float64 {
	d := (a - b) / length
	return signal * signal * fmath.Exp(-0.5*d*d)
}

func square(n int) [][]float64 {
	out := make([][]float64, n)
	for i := range out {
		out[i] = make([]float64, n)
	}
	return out
}

// cholesky is the lower triangle L with L times its transpose equal to a symmetric positive definite matrix.
func cholesky(matrix [][]float64) [][]float64 {
	n := len(matrix)
	lower := square(n)
	for i := 0; i < n; i++ {
		for j := 0; j <= i; j++ {
			total := matrix[i][j]
			for k := 0; k < j; k++ {
				total -= lower[i][k] * lower[j][k]
			}
			if i == j {
				lower[i][j] = squareRoot(total)
			} else {
				lower[i][j] = total / lower[j][j]
			}
		}
	}
	return lower
}

// solveLower solves L y = b from the top row down.
func solveLower(lower [][]float64, b []float64) []float64 {
	y := make([]float64, len(b))
	for i := range b {
		total := b[i]
		for k := 0; k < i; k++ {
			total -= lower[i][k] * y[k]
		}
		y[i] = total / lower[i][i]
	}
	return y
}

// solveUpper solves L^T x = y from the bottom row up.
func solveUpper(lower [][]float64, y []float64) []float64 {
	n := len(y)
	x := make([]float64, n)
	for i := n - 1; i >= 0; i-- {
		total := y[i]
		for k := i + 1; k < n; k++ {
			total -= lower[k][i] * x[k]
		}
		x[i] = total / lower[i][i]
	}
	return x
}

// surrogate is a Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive
// function that says, for any x, what the value probably is and how unsure that guess is.
type surrogate struct {
	xs      []float64
	length  float64
	signal  float64
	lower   [][]float64
	weights []float64
}

func newSurrogate(xs, ys []float64, length, signal, jitter float64) *surrogate {
	s := &surrogate{xs: slices.Clone(xs), length: length, signal: signal}
	n := len(xs)
	matrix := square(n)
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			matrix[i][j] = kernel(xs[i], xs[j], length, signal)
		}
	}
	for i := 0; i < n; i++ {
		matrix[i][i] += jitter // keeps the matrix safely positive definite
	}
	s.lower = cholesky(matrix)
	s.weights = solveUpper(s.lower, solveLower(s.lower, ys)) // K^-1 y
	return s
}

// predict gives the mean and the standard deviation of the value at x, given the evaluations.
func (s *surrogate) predict(x float64) (float64, float64) {
	near := make([]float64, len(s.xs))
	for i := range near {
		near[i] = kernel(x, s.xs[i], s.length, s.signal)
	}
	mean := 0.0
	for i := range near {
		mean += near[i] * s.weights[i]
	}
	v := solveLower(s.lower, near)
	variance := s.signal * s.signal
	for _, value := range v {
		variance -= value * value
	}
	return mean, squareRoot(variance)
}

// twoPlaces writes a number to two decimal places.
func twoPlaces(value float64) string {
	var hundredths int
	if value >= 0.0 {
		hundredths = int(value*100.0 + 0.5)
	} else {
		hundredths = int(-value*100.0 + 0.5)
	}
	sign := ""
	if value < 0.0 && hundredths > 0 {
		sign = "-"
	}
	return sign + strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths/10%10) + strconv.Itoa(hundredths%10)
}

// search holds the evaluations paid for so far, and the best of them.
type search struct {
	bumps      [][3]float64
	candidates []float64
	plane      *algoviz.Plane
	t          *algoviz.Tracer
	chart      *algoviz.Plot
	tried      []bool
	xs         []float64 // the first count entries are in use
	ys         []float64
	count      int
	bestPoint  int
	bestX      float64
	bestY      float64
}

func newSearch(bumps [][3]float64, candidates []float64, plane *algoviz.Plane, t *algoviz.Tracer) *search {
	return &search{bumps: bumps, candidates: candidates, plane: plane, t: t,
		chart: t.Plot("progress", []string{"best value found"}, "evaluations", "value"),
		tried: make([]bool, len(candidates)), xs: make([]float64, len(candidates)),
		ys: make([]float64, len(candidates)), bestPoint: -1}
}

// evaluate pays for one evaluation of the function, at candidate k.
func (s *search) evaluate(k int) {
	value := objective(s.bumps, s.candidates[k])
	s.tried[k] = true
	s.xs[s.count] = s.candidates[k]
	s.ys[s.count] = value
	s.count++
	point := s.plane.Add(s.candidates[k], value)
	s.plane.Probe(point)
	s.plane.Mark(point, "done")
	if s.bestPoint == -1 || value > s.bestY {
		if s.bestPoint != -1 {
			s.plane.Mark(s.bestPoint, "done")
		}
		s.plane.Mark(point, "target")
		s.bestPoint = point
		s.bestX = s.candidates[k]
		s.bestY = value
	}
	s.t.Set("evaluations", s.count)
	s.chart.Add("best value found", float64(s.count), s.bestY)
}

// optimize evaluates the candidates in startAt, then chooses each next one by the upper confidence bound,
// up to evaluations in all. Candidates are grid evenly spaced values of x across the plane. Returns the
// best x found, its value and the number of evaluations made.
func optimize(bumps [][3]float64, startAt []int, grid, evaluations int, length, signal, jitter,
	exploration float64, plane *algoviz.Plane, t *algoviz.Tracer) (float64, float64, int) {
	candidates := make([]float64, grid)
	var hidden [][2]float64
	for k := 0; k < grid; k++ {
		candidates[k] = plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/float64(grid-1)
		hidden = append(hidden, [2]float64{candidates[k], objective(bumps, candidates[k])})
	}
	plane.Path("hidden function", hidden, false, "rejected")
	s := newSearch(bumps, candidates, plane, t)
	for _, k := range startAt {
		s.evaluate(k)
	}
	for s.count < evaluations && s.count < grid {
		model := newSurrogate(s.xs[:s.count], s.ys[:s.count], length, signal, jitter)
		var meanLine, upperLine, lowerLine [][2]float64
		choice := -1
		choiceBound := 0.0
		for k := 0; k < grid; k++ {
			mean, deviation := model.predict(candidates[k])
			bound := mean + exploration*deviation
			meanLine = append(meanLine, [2]float64{candidates[k], mean})
			upperLine = append(upperLine, [2]float64{candidates[k], bound})
			lowerLine = append(lowerLine, [2]float64{candidates[k], mean - exploration*deviation})
			if !s.tried[k] && (choice == -1 || bound > choiceBound) {
				choice = k
				choiceBound = bound
			}
		}
		plane.Path("mean", meanLine, false, "path")
		plane.Path("upper bound", upperLine, false, "visited")
		plane.Path("lower bound", lowerLine, false, "visited")
		s.evaluate(choice)
	}
	return s.bestX, s.bestY, s.count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Hidden function")
	t.Legend("path", "Surrogate mean")
	t.Legend("visited", "Mean plus and minus the weighted uncertainty")
	t.Legend("done", "Evaluated")
	t.Legend("target", "Best so far")
	plane := t.Plane("search", input.Get("plane"))
	given := input.Get("bumps").Items()
	bumps := make([][3]float64, len(given))
	for b := range bumps {
		for part := 0; part < 3; part++ {
			bumps[b][part] = given[b].At(part).Float()
		}
	}
	grid := input.Get("grid").Int()
	foundX, foundY, found := optimize(bumps, input.Get("start_at").Ints(), grid, input.Get("evaluations").Int(),
		input.Get("length").Float(), input.Get("signal").Float(), input.Get("jitter").Float(),
		input.Get("exploration").Float(), plane, t)
	// For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
	topX := plane.XMin()
	topY := objective(bumps, topX)
	for k := 1; k < grid; k++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/float64(grid-1)
		if objective(bumps, x) > topY {
			topX = x
			topY = objective(bumps, x)
		}
	}
	t.Note("Best found in " + strconv.Itoa(found) + " evaluations: f(" + twoPlaces(foundX) + ") = " +
		twoPlaces(foundY) + ". The highest of all " + strconv.Itoa(grid) + " candidates is f(" + twoPlaces(topX) +
		") = " + twoPlaces(topY))
}
