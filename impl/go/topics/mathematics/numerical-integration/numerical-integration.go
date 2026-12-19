// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
package numericalintegration

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// function is sin x, or a polynomial whose coefficients[k] multiplies x to the power k.
type function struct {
	kind         string
	coefficients []float64
}

func (f function) at(x float64) float64 {
	if f.kind == "sine" {
		return fmath.Sin(x)
	}
	total := 0.0
	for k := len(f.coefficients) - 1; k >= 0; k-- {
		total = total*x + f.coefficients[k]
	}
	return total
}

// exactIntegral is the area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's.
func (f function) exactIntegral(a, b float64) float64 {
	if f.kind == "sine" {
		return fmath.Cos(a) - fmath.Cos(b)
	}
	return f.antiderivative(b) - f.antiderivative(a)
}

func (f function) antiderivative(x float64) float64 {
	total := 0.0
	for k := len(f.coefficients) - 1; k >= 0; k-- {
		total = total*x + f.coefficients[k]/float64(k+1)
	}
	return total * x
}

// trapezoid is h times (half the first value, every value in between, half the last).
func trapezoid(ys []float64, h float64) float64 {
	total := (ys[0] + ys[len(ys)-1]) / 2
	for i := 1; i < len(ys)-1; i++ {
		total += ys[i]
	}
	return total * h
}

// simpson is h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels.
func simpson(ys []float64, h float64) float64 {
	total := ys[0] + ys[len(ys)-1]
	for i := 1; i < len(ys)-1; i++ {
		weight := 2.0
		if i%2 == 1 {
			weight = 4.0
		}
		total += weight * ys[i]
	}
	return total * h / 3
}

// logError is log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
func logError(estimate, exact float64) float64 {
	return fmath.Log(math.Max(math.Abs(estimate-exact), 1e-16)) / fmath.Log(10.0)
}

// trapezoidOutline is the panels as one closed line: up each side, along each straight top, and back along the axis.
func trapezoidOutline(xs, ys []float64) [][2]float64 {
	var outline [][2]float64
	outline = append(outline, [2]float64{xs[0], 0.0})
	outline = append(outline, [2]float64{xs[0], ys[0]})
	for i := 1; i < len(xs); i++ {
		outline = append(outline, [2]float64{xs[i], ys[i]})
		outline = append(outline, [2]float64{xs[i], 0.0})
		if i < len(xs)-1 {
			outline = append(outline, [2]float64{xs[i], ys[i]})
		}
	}
	return outline
}

// simpsonOutline is each pair of panels topped by the parabola through its three points, drawn as eight short pieces.
func simpsonOutline(xs, ys []float64, h float64) [][2]float64 {
	var outline [][2]float64
	outline = append(outline, [2]float64{xs[0], 0.0})
	outline = append(outline, [2]float64{xs[0], ys[0]})
	for i := 0; i < len(xs)-2; i += 2 {
		y0 := ys[i]
		y1 := ys[i+1]
		y2 := ys[i+2]
		for k := 1; k <= 8; k++ {
			s := float64(k) / 4.0 // how far along the pair, in panels: 0 at its left end, 2 at its right
			y := y0*(s-1)*(s-2)/2 - y1*s*(s-2) + y2*s*(s-1)/2
			outline = append(outline, [2]float64{xs[i] + s*h, y})
		}
		outline = append(outline, [2]float64{xs[i+2], 0.0})
		if i+2 < len(xs)-1 {
			outline = append(outline, [2]float64{xs[i+2], ys[i+2]})
		}
	}
	return outline
}

// integrate returns the trapezoid and Simpson estimates with maxPanels panels, after showing every halving on the way.
func integrate(f function, a, b float64, maxPanels int, plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot,
	t *algoviz.Tracer) [2]float64 {
	exact := f.exactIntegral(a, b)
	t.Set("exact area", exact)
	xs := []float64{a, b}
	ys := []float64{f.at(a), f.at(b)}
	plane.Add(a, ys[0])
	plane.Add(b, ys[1])
	panels := 1
	column := 0
	estimates := [2]float64{0.0, 0.0}
	for panels < maxPanels {
		panels *= 2
		h := (b - a) / float64(panels)
		// Keep the old points and evaluate f only at the midpoints between them.
		newXs := []float64{a}
		newYs := []float64{ys[0]}
		for i := 1; i <= panels; i++ {
			if i%2 == 0 {
				newXs = append(newXs, xs[i/2])
				newYs = append(newYs, ys[i/2])
			} else {
				x := a + float64(i)*h
				y := f.at(x)
				point := plane.Add(x, y)
				plane.Probe(point)
				newXs = append(newXs, x)
				newYs = append(newYs, y)
			}
		}
		xs = newXs
		ys = newYs
		t.Set("panels", panels)
		t.Set("evaluations of f", panels+1)
		byTrapezoid := trapezoid(ys, h)
		plane.Path("parabolas", nil, false, nil)
		plane.Path("trapezoids", trapezoidOutline(xs, ys), true, "frontier")
		table.SetReal(0, column, byTrapezoid)
		table.SetReal(1, column, math.Abs(byTrapezoid-exact))
		chart.Add("trapezoid", float64(panels), logError(byTrapezoid, exact))
		bySimpson := simpson(ys, h)
		plane.Path("parabolas", simpsonOutline(xs, ys, h), true, "path")
		table.SetReal(2, column, bySimpson)
		table.SetReal(3, column, math.Abs(bySimpson-exact))
		chart.Add("Simpson", float64(panels), logError(bySimpson, exact))
		estimates = [2]float64{byTrapezoid, bySimpson}
		column++
	}
	return estimates
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Trapezoids")
	t.Legend("path", "Simpson's parabolas")
	var coefficients []float64
	if input.Has("coefficients") {
		coefficients = input.Get("coefficients").Floats()
	}
	f := function{input.Get("function").Str(), coefficients}
	a := input.Get("a").Float()
	b := input.Get("b").Float()
	maxPanels := input.Get("max_panels").Int()
	plane := t.Plane("curve", input.Get("plane"))
	samples := 64
	var curve [][2]float64
	for k := 0; k <= samples; k++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/float64(samples)
		curve = append(curve, [2]float64{x, f.at(x)})
	}
	plane.Path("curve", curve, false, nil)
	plane.Path("axis", [][2]float64{{plane.XMin(), 0.0}, {plane.XMax(), 0.0}}, false, nil)
	columns := []string{}
	for panels := 2; panels <= maxPanels; panels *= 2 {
		columns = append(columns, strconv.Itoa(panels))
	}
	table := t.Table("estimates", []string{"trapezoid", "trapezoid error", "Simpson", "Simpson error"}, columns)
	chart := t.Plot("errors", []string{"trapezoid", "Simpson"}, "panels", "log10 error")
	integrate(f, a, b, maxPanels, plane, table, chart, t)
}
