// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
package goldensectionsearch

import (
	"strconv"

	"algoviz"
)

// invPhi is 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
// which the interior point that survives a step sits exactly where the next step needs it.
const invPhi = 0.6180339887498949

// value is the polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule).
func value(coefficients []float64, x float64) float64 {
	total := 0.0
	for k := len(coefficients) - 1; k >= 0; k-- {
		total = total*x + coefficients[k]
	}
	return total
}

// goldenSectionSearch shrinks [a, b] until it is narrower than the tolerance. Returns its midpoint.
func goldenSectionSearch(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, coefficients []float64,
	a, b, tolerance float64, maxSteps int) float64 {
	baseline := plane.YMin()
	left := plane.AddPoint(a, baseline, "a", "diamond")
	right := plane.AddPoint(b, baseline, "b", "diamond")
	plane.Path("bracket", [][2]float64{{a, baseline}, {b, baseline}}, false, "frontier")
	// Two interior points, each the golden share of the bracket in from one end.
	c := b - invPhi*(b-a)
	d := a + invPhi*(b-a)
	fc := value(coefficients, c)
	fd := value(coefficients, d)
	innerC := plane.AddPoint(c, fc, "c", "dot")
	plane.Probe(innerC)
	innerD := plane.AddPoint(d, fd, "d", "dot")
	plane.Probe(innerD)
	evaluations := 2
	t.Set("evaluations", evaluations)
	chart.Add("width", 0, b-a)

	for step := 1; step <= maxSteps; step++ {
		if b-a < tolerance {
			break
		}
		t.Set("step", step)
		plane.Pair(innerC, innerD)
		if fc < fd {
			// The minimum cannot lie right of d: d becomes the new right end, c the new d.
			b = d
			plane.Move(right, b, baseline)
			d = c
			fd = fc
			plane.Move(innerD, d, fd)
			c = b - invPhi*(b-a)
			fc = value(coefficients, c)
			plane.Move(innerC, c, fc)
			plane.Probe(innerC)
		} else {
			// The minimum cannot lie left of c: c becomes the new left end, d the new c.
			a = c
			plane.Move(left, a, baseline)
			c = d
			fc = fd
			plane.Move(innerC, c, fc)
			d = a + invPhi*(b-a)
			fd = value(coefficients, d)
			plane.Move(innerD, d, fd)
			plane.Probe(innerD)
		}
		evaluations++
		t.Set("evaluations", evaluations)
		plane.Path("bracket", [][2]float64{{a, baseline}, {b, baseline}}, false, "frontier")
		chart.Add("width", float64(step), b-a)
	}

	if b-a >= tolerance {
		t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	}
	middle := (a + b) / 2.0
	answer := plane.AddPoint(middle, value(coefficients, middle), "minimum", "diamond")
	plane.Mark(answer, "path")
	t.Set("minimum at", middle)
	return middle
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	coefficients := input.Get("coefficients").Floats()
	plane := t.Plane("function", input.Get("plane"))
	a := input.Get("bracket").At(0).Float()
	b := input.Get("bracket").At(1).Float()
	// The curve itself, for the reader. The search sees only the values it asks for.
	samples := 48
	var curve [][2]float64
	for k := 0; k <= samples; k++ {
		x := a + (b-a)*float64(k)/float64(samples)
		curve = append(curve, [2]float64{x, value(coefficients, x)})
	}
	plane.Path("f(x)", curve, false, nil)
	chart := t.Plot("bracket", []string{"width"}, "step", "width of the bracket")
	goldenSectionSearch(plane, chart, t, coefficients, a, b, input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
