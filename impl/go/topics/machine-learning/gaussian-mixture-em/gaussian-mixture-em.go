// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
package gaussianmixtureem

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// The colour of group k on the plane is the colour of state colours[k], so a curve can match its points.
var colours = []string{"tree", "active", "done", "pivot"}

const samples = 51

var pi = fmath.Pi
var logTwoPi = fmath.Log(2.0 * pi)

// mixture is a weighted sum of one-dimensional normal distributions.
type mixture struct {
	means     []float64
	variances []float64
	weights   []float64
}

func (m *mixture) count() int {
	return len(m.means)
}

// logPart is log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the
// density at x.
func (m *mixture) logPart(k int, x float64) float64 {
	gap := x - m.means[k]
	return fmath.Log(m.weights[k]) - 0.5*logTwoPi - 0.5*fmath.Log(m.variances[k]) - gap*gap/(2.0*m.variances[k])
}

func (m *mixture) part(k int, x float64) float64 {
	return fmath.Exp(m.logPart(k, x))
}

// curve samples component k's weighted density across the plane. With k = -1, the whole mixture.
func curve(plane *algoviz.Plane, m *mixture, k int) [][2]float64 {
	var line [][2]float64
	for s := 0; s < samples; s++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(s)/float64(samples-1)
		y := 0.0
		if k >= 0 {
			y = m.part(k, x)
		} else {
			for j := 0; j < m.count(); j++ {
				y += m.part(j, x)
			}
		}
		line = append(line, [2]float64{x, y})
	}
	return line
}

// expectation is the E step: each component's responsibility for each point, and the
// log-likelihood of the data.
//
// The responsibility of component k for point i is its share of the density at x_i. The
// shares are worked out from logarithms, shifted by the largest, so that none underflows.
func expectation(xs []float64, m *mixture, shares *algoviz.Grid) ([][]float64, float64) {
	count := m.count()
	resp := make([][]float64, count)
	for k := range resp {
		resp[k] = make([]float64, len(xs))
	}
	logLikelihood := 0.0
	for i := range xs {
		logs := make([]float64, count)
		top := 0.0
		for k := 0; k < count; k++ {
			logs[k] = m.logPart(k, xs[i])
			if k == 0 || logs[k] > top {
				top = logs[k]
			}
		}
		total := 0.0
		for k := 0; k < count; k++ {
			resp[k][i] = fmath.Exp(logs[k] - top)
			total += resp[k][i]
		}
		for k := 0; k < count; k++ {
			resp[k][i] /= total
			shares.SetReal(k, i, resp[k][i])
		}
		logLikelihood += top + fmath.Log(total)
	}
	return resp, logLikelihood
}

// maximisation is the M step: refit every component to the points, each point counted by the
// component's responsibility for it.
func maximisation(xs []float64, resp [][]float64, m *mixture, floor float64) {
	for k := 0; k < m.count(); k++ {
		amount := 0.0
		weightedSum := 0.0
		for i := range xs {
			amount += resp[k][i]
			weightedSum += resp[k][i] * xs[i]
		}
		if amount < 1e-12 {
			continue // a component that explains nothing keeps its old parameters
		}
		mean := weightedSum / amount
		spread := 0.0
		for i := range xs {
			gap := xs[i] - mean
			spread += resp[k][i] * gap * gap
		}
		m.means[k] = mean
		// A component that shrinks onto one point would have zero variance and infinite density.
		m.variances[k] = max(spread/amount, floor)
		m.weights[k] = amount / float64(len(xs))
	}
}

// em alternates the two steps until the log-likelihood stops rising. Returns the last
// log-likelihood.
//
// The first `detailed` iterations show every responsibility; after that only the curves and
// the parameters are shown, and the responsibilities once more at the end.
func em(plane *algoviz.Plane, shares, parameters *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	points []int, m *mixture, floor float64, iterations int, tolerance float64, detailed int) float64 {
	xs := make([]float64, len(points))
	for i := range xs {
		xs[i] = plane.X(points[i])
	}
	count := m.count()
	var centres []int
	for k := 0; k < count; k++ {
		plane.Path("component "+strconv.Itoa(k+1), curve(plane, m, k), false, colours[k])
		centres = append(centres, plane.AddPoint(m.means[k], m.part(k, m.means[k]), "mean "+strconv.Itoa(k+1), "diamond"))
		plane.Group(centres[k], k)
	}
	plane.Path("mixture", curve(plane, m, -1), false, "frontier")
	owner := make([]int, len(xs))
	for i := range owner {
		owner[i] = -1
	}
	previous := 0.0
	logLikelihood := 0.0
	var resp [][]float64
	skipped := false
	for iteration := 1; iteration <= iterations; iteration++ {
		t.Set("iteration", iteration)
		if iteration == detailed+1 {
			t.Note("Skipping ahead: from here on the responsibilities are worked out without being shown")
		}
		if iteration > detailed {
			skipped = true
			t.Pause()
		}
		resp, logLikelihood = expectation(xs, m, shares)
		t.Resume()
		// Colour each point by the component most responsible for it.
		for i := range xs {
			best := 0
			for k := 1; k < count; k++ {
				if resp[k][i] > resp[best][i] {
					best = k
				}
			}
			if best != owner[i] {
				owner[i] = best
				plane.Group(points[i], best)
			}
		}
		chart.Add("log-likelihood", float64(iteration-1), logLikelihood)
		if iteration > 1 && logLikelihood-previous < tolerance {
			t.Note("The log-likelihood rose by less than the tolerance: converged")
			break
		}
		previous = logLikelihood

		maximisation(xs, resp, m, floor)
		for k := 0; k < count; k++ {
			parameters.SetReal(0, k, m.means[k])
			parameters.SetReal(1, k, m.variances[k])
			parameters.SetReal(2, k, m.weights[k])
			plane.Path("component "+strconv.Itoa(k+1), curve(plane, m, k), false, colours[k])
			plane.Move(centres[k], m.means[k], m.part(k, m.means[k]))
		}
		plane.Path("mixture", curve(plane, m, -1), false, "frontier")
	}
	if skipped {
		for i := range xs {
			for k := 0; k < count; k++ {
				shares.SetReal(k, i, resp[k][i])
			}
		}
	}
	return logLikelihood
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	means := input.Get("means").Floats()
	count := len(means)
	for k := 0; k < count; k++ {
		t.Legend(colours[k], "Component "+strconv.Itoa(k+1))
	}
	t.Legend("frontier", "Mixture")
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	var columns []string
	for _, x := range input.Get("points").Items() {
		points = append(points, plane.Add(x.Float(), 0.0))
		columns = append(columns, strconv.Itoa(len(points)))
	}
	var names []string
	for k := 0; k < count; k++ {
		names = append(names, strconv.Itoa(k+1))
	}
	shares := t.Table("responsibility", names, columns)
	parameters := t.Table("parameters", []string{"mean", "variance", "weight"}, names)
	variances := make([]float64, count)
	weights := make([]float64, count)
	for k := 0; k < count; k++ {
		variances[k] = input.Get("variance").Float()
		weights[k] = 1.0 / float64(count)
	}
	m := &mixture{means, variances, weights}
	for k := 0; k < count; k++ {
		parameters.SetReal(0, k, m.means[k])
		parameters.SetReal(1, k, m.variances[k])
		parameters.SetReal(2, k, m.weights[k])
	}
	chart := t.Plot("likelihood", []string{"log-likelihood"}, "iteration", "log-likelihood")
	em(plane, shares, parameters, chart, t, points, m, input.Get("min_variance").Float(),
		input.Get("iterations").Int(), input.Get("tolerance").Float(), input.Get("detailed").Int())
}
