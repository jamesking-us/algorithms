// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
package lagrangeinterpolation

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// basis is L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j).
func basis(xs []float64, i int, x float64) float64 {
	product := 1.0
	for j := 0; j < len(xs); j++ {
		if j != i {
			product *= (x - xs[j]) / (xs[i] - xs[j])
		}
	}
	return product
}

// interpolate returns the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added.
func interpolate(xs, ys, samples []float64, plane *algoviz.Plane, nodes []int) []float64 {
	total := make([]float64, len(samples))
	for i := 0; i < len(xs); i++ {
		plane.Mark(nodes[i], "active")
		var term [][2]float64
		for k := 0; k < len(samples); k++ {
			height := ys[i] * basis(xs, i, samples[k])
			term = append(term, [2]float64{samples[k], height})
			total[k] += height
		}
		plane.Path("newest term", term, false, "frontier")
		var sum [][2]float64
		for k := 0; k < len(samples); k++ {
			sum = append(sum, [2]float64{samples[k], total[k]})
		}
		plane.Path("interpolant", sum, false, "path")
		plane.Mark(nodes[i], "done")
	}
	plane.Path("newest term", nil, false, nil)
	return total
}

// runge is Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points.
func runge(x float64) float64 {
	return 1.0 / (1.0 + 25.0*x*x)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "The newest term")
	t.Legend("path", "Interpolant")
	plane := t.Plane("plane", input.Get("plane"))
	var xs, ys []float64
	given := input.Has("points")
	if given {
		for _, point := range input.Get("points").Items() {
			xs = append(xs, point.At(0).Float())
			ys = append(ys, point.At(1).Float())
		}
	} else {
		// Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
		n := input.Get("nodes").Int()
		for k := 0; k < n; k++ {
			var x float64
			if input.Get("spacing").Str() == "chebyshev" {
				x = -fmath.Cos(float64(2*k+1) * fmath.Pi / float64(2*n)) // crowded towards the ends
			} else {
				x = -1.0 + 2.0*float64(k)/float64(n-1)
			}
			xs = append(xs, x)
			ys = append(ys, runge(x))
		}
	}
	count := 80
	var samples []float64
	for k := 0; k <= count; k++ {
		samples = append(samples, plane.XMin()+(plane.XMax()-plane.XMin())*float64(k)/float64(count))
	}
	if !given {
		var function [][2]float64
		for _, x := range samples {
			function = append(function, [2]float64{x, runge(x)})
		}
		plane.Path("Runge's function", function, false, nil)
	}
	var nodes []int
	for i := 0; i < len(xs); i++ {
		nodes = append(nodes, plane.AddPoint(xs[i], ys[i], "P"+strconv.Itoa(i), "dot"))
	}
	curve := interpolate(xs, ys, samples, plane, nodes)
	t.Set("degree", len(xs)-1)
	if !given {
		worst := 0.0 // how far the interpolant strays from the function between -1 and 1
		for k := 0; k < len(samples); k++ {
			if -1.0 <= samples[k] && samples[k] <= 1.0 {
				worst = math.Max(worst, math.Abs(curve[k]-runge(samples[k])))
			}
		}
		t.Set("largest error", worst)
	}
}
