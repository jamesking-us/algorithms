// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
package integratedgradients

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// model is f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity
// or the sigmoid as the link. Small enough that its gradient can be written out by hand.
type model struct {
	bias    float64
	weights []float64
	members [][]int
	sigmoid bool
}

func newModel(spec algoviz.JSON) *model {
	m := &model{bias: spec.Get("bias").Float()}
	for _, term := range spec.Get("terms").Items() {
		m.weights = append(m.weights, term.Get("weight").Float())
		m.members = append(m.members, term.Get("of").Ints())
	}
	m.sigmoid = spec.Get("link").Str() == "sigmoid"
	return m
}

func (m *model) inner(x []float64) float64 {
	total := m.bias
	for k := range m.weights {
		product := m.weights[k]
		for _, i := range m.members[k] {
			product *= x[i]
		}
		total += product
	}
	return total
}

func (m *model) output(x []float64) float64 {
	z := m.inner(x)
	if m.sigmoid {
		return fmath.Sigmoid(z)
	}
	return z
}

// gradient is ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors.
func (m *model) gradient(x []float64) []float64 {
	slopes := make([]float64, len(x))
	for k := range m.weights {
		for _, i := range m.members[k] {
			product := m.weights[k]
			for _, other := range m.members[k] {
				if other != i {
					product *= x[other]
				}
			}
			slopes[i] += product
		}
	}
	if m.sigmoid {
		s := fmath.Sigmoid(m.inner(x))
		for i := range x {
			slopes[i] *= s * (1.0 - s)
		}
	}
	return slopes
}

// threePlaces writes a non-negative number as text with three decimals, the same in every language.
func threePlaces(x float64) string {
	thousandths := int(x*1000.0 + 0.5)
	return strconv.Itoa(thousandths/1000) + "." + strconv.Itoa(thousandths/100%10) + strconv.Itoa(thousandths/10%10) +
		strconv.Itoa(thousandths%10)
}

func factorial(n int) int {
	result := 1
	for k := 2; k <= n; k++ {
		result *= k
	}
	return result
}

// shapley gives exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison.
func shapley(m *model, point, baseline []float64) []float64 {
	n := len(point)
	outputs := make([]float64, 1<<n)
	for coalition := 0; coalition < (1 << n); coalition++ {
		mixed := make([]float64, n)
		for i := 0; i < n; i++ {
			if (coalition>>i)&1 == 1 {
				mixed[i] = point[i]
			} else {
				mixed[i] = baseline[i]
			}
		}
		outputs[coalition] = m.output(mixed)
	}
	values := make([]float64, n)
	for i := 0; i < n; i++ {
		for coalition := 0; coalition < (1 << n); coalition++ {
			if (coalition>>i)&1 == 1 {
				continue
			}
			size := 0
			for j := 0; j < n; j++ {
				size += (coalition >> j) & 1
			}
			share := float64(factorial(size)*factorial(n-size-1)) / float64(factorial(n))
			values[i] += share * (outputs[coalition|(1<<i)] - outputs[coalition])
		}
	}
	return values
}

// integratedGradients uses the midpoint rule: the gradient at the middle of each of m equal pieces of
// the path, alpha = 0.5/m, 1.5/m, ..., (m - 0.5)/m of the way from the baseline to the input.
func integratedGradients(m *model, point, baseline []float64, steps int, names []string,
	path *algoviz.Plot, pathSeries string, soFar *algoviz.Plot) []float64 {
	n := len(point)
	sums := make([]float64, n)
	for k := 1; k <= steps; k++ {
		alpha := (float64(k) - 0.5) / float64(steps)
		between := make([]float64, n)
		for i := 0; i < n; i++ {
			between[i] = baseline[i] + alpha*(point[i]-baseline[i])
		}
		slopes := m.gradient(between)
		path.Add(pathSeries, alpha, m.output(between))
		for i := 0; i < n; i++ {
			sums[i] += slopes[i]
			soFar.Add(names[i], alpha, (point[i]-baseline[i])*sums[i]/float64(steps))
		}
	}
	credits := make([]float64, n)
	for i := 0; i < n; i++ {
		credits[i] = (point[i] - baseline[i]) * sums[i] / float64(steps)
	}
	return credits
}

func magnitude(x float64) float64 {
	if x >= 0.0 {
		return x
	}
	return -x
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("features").Strs()
	n := len(names)
	m := newModel(input.Get("model"))
	point := input.Get("point").Floats()
	baselines := input.Get("baselines").Items()
	steps := input.Get("steps").Int()
	t.Legend("target", "Gradient near zero, feature still matters")

	columns := []string{"input", "gradient", "grad x input"}
	var series []string
	for _, b := range baselines {
		label := b.Get("name").Str()
		columns = append(columns, "baseline "+label, "IG from "+label, "Shapley from "+label)
		series = append(series, "from "+label)
	}
	table := t.Table("features", names, columns)
	slopes := m.gradient(point)
	plain := 0.0
	for i := 0; i < n; i++ {
		table.SetReal(i, 0, point[i])
		table.SetReal(i, 1, slopes[i])
		table.SetReal(i, 2, slopes[i]*point[i])
		plain += slopes[i] * point[i]
	}
	t.Set("sum of grad x input", plain)
	prediction := m.output(point)
	t.Set("f(input)", prediction)

	path := t.Plot("along the path", series, "alpha", "model output")
	path.Reference("f(input)", prediction)
	t.Note("Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at " +
		strconv.Itoa(steps) + " points on the straight path from a baseline")

	for c := range baselines {
		baseline := baselines[c].Get("values").Floats()
		name := baselines[c].Get("name").Str()
		column := 3 + 3*c
		for i := 0; i < n; i++ {
			table.SetReal(i, column, baseline[i])
		}
		start := m.output(baseline)
		path.Reference("f("+name+")", start)
		soFar := t.Plot("attribution from "+name, names, "alpha", "attribution so far")
		credits := integratedGradients(m, point, baseline, steps, names, path, "from "+name, soFar)
		values := shapley(m, point, baseline)
		total := 0.0
		for i := 0; i < n; i++ {
			table.SetReal(i, column+1, credits[i])
			table.SetReal(i, column+2, values[i])
			total += credits[i]
		}
		gap := prediction - start
		t.Set("f(input) - f("+name+")", gap)
		t.Set("sum of IG from "+name, total)
		errorTerm := gap - total
		if total >= gap {
			errorTerm = total - gap
		}
		if errorTerm <= 0.01*magnitude(gap)+1e-9 {
			t.Note("From " + name + ": the attributions add up to f(input) - f(" + name + "), as completeness promises")
		} else {
			t.Note("From " + name + ": the attributions miss f(input) - f(" + name + ") by " + threePlaces(errorTerm) + ": " +
				strconv.Itoa(steps) + " steps are too few for this path")
		}
		flat := 0
		for i := 0; i < n; i++ {
			change := slopes[i] * point[i]
			if magnitude(change) < 0.01 && magnitude(credits[i]) >= 0.05 {
				table.Mark(i, 2, "target")
				table.Mark(i, column+1, "target")
				flat++
			}
		}
		miss := gap - plain
		if plain >= gap {
			miss = plain - gap
		}
		if c == 0 && flat == 0 && miss > 0.01*magnitude(gap)+1e-9 {
			t.Note("Gradient times input adds up to something else than f(input) - f(" + name +
				"): it carries no such guarantee")
		}
		if flat > 0 {
			t.Note("The model is saturated at the input: the gradient is almost flat there, so gradient times input gives " +
				strconv.Itoa(flat) + " of the " + strconv.Itoa(n) +
				" features almost no credit, though the path shows the output climbing as they move")
		}
	}
}
