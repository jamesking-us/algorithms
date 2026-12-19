// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
package gaussseidel

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
)

const (
	jacobi      = 0 // the columns of the table of unknowns
	gaussSeidel = 1
)

var names = []string{"Jacobi", "Gauss-Seidel"}

// residual is the largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations.
func residual(a [][]float64, b, x []float64) float64 {
	worst := 0.0
	for i := 0; i < len(b); i++ {
		total := b[i]
		for j := 0; j < len(b); j++ {
			total -= a[i][j] * x[j]
		}
		worst = math.Max(worst, math.Abs(total))
	}
	return worst
}

// jacobiSweep is one Jacobi sweep: every new value is computed from the old ones, and only then are they all written.
func jacobiSweep(a [][]float64, b []float64, x *algoviz.Grid) []float64 {
	n := len(b)
	next := make([]float64, n)
	for i := 0; i < n; i++ {
		total := b[i]
		for j := 0; j < n; j++ {
			if j != i {
				known := x.GetReal(j, jacobi) // last sweep's value, even if x_j has a new one already
				total -= a[i][j] * known
			}
		}
		next[i] = total / a[i][i]
	}
	for i := 0; i < n; i++ {
		x.SetReal(i, jacobi, next[i])
	}
	return next
}

// gaussSeidelSweep is one Gauss-Seidel sweep: each new value is written at once, and the equations after it use it.
func gaussSeidelSweep(a [][]float64, b []float64, x *algoviz.Grid, plane *algoviz.Plane) []float64 {
	n := len(b)
	next := make([]float64, n)
	for i := 0; i < n; i++ {
		total := b[i]
		for j := 0; j < n; j++ {
			if j != i {
				known := x.GetReal(j, gaussSeidel) // the newest value of x_j
				total -= a[i][j] * known
			}
		}
		next[i] = total / a[i][i]
		x.SetReal(i, gaussSeidel, next[i])
		if plane != nil { // one unknown changes at a time: a step parallel to an axis
			plane.Extend("Gauss-Seidel", x.RealValue(0, gaussSeidel), x.RealValue(1, gaussSeidel))
		}
	}
	return next
}

// iterate runs both methods side by side from the values in x, until each satisfies every equation to within
// tolerance or maxIterations sweeps have been made. It returns the sweeps each needed, or −1 if it did not converge.
func iterate(a [][]float64, b []float64, x *algoviz.Grid, chart *algoviz.Plot, plane *algoviz.Plane,
	tolerance float64, maxIterations int, t *algoviz.Tracer) [2]int {
	n := len(b)
	values := [2][]float64{make([]float64, n), make([]float64, n)}
	for _, method := range []int{jacobi, gaussSeidel} {
		for i := 0; i < n; i++ {
			values[method][i] = x.RealValue(i, method)
		}
	}
	running := [2]bool{true, true}
	sweeps := [2]int{-1, -1}
	for _, method := range []int{jacobi, gaussSeidel} {
		chart.Add(names[method], 0, residual(a, b, values[method]))
	}
	for k := 1; k <= maxIterations; k++ {
		t.Set("iteration", k)
		for _, method := range []int{jacobi, gaussSeidel} {
			if !running[method] {
				continue
			}
			if method == jacobi {
				values[method] = jacobiSweep(a, b, x)
				if plane != nil { // every unknown changes at once: a diagonal step
					plane.Extend("Jacobi", values[method][0], values[method][1])
				}
			} else {
				values[method] = gaussSeidelSweep(a, b, x, plane)
			}
			errorSize := residual(a, b, values[method])
			chart.Add(names[method], float64(k), errorSize)
			if errorSize <= tolerance {
				running[method] = false
				sweeps[method] = k
				for i := 0; i < n; i++ {
					x.Mark(i, method, "done")
				}
				t.Note(names[method] + " satisfies every equation to within the tolerance after " + strconv.Itoa(k) + " sweeps")
			}
		}
		if !running[jacobi] && !running[gaussSeidel] {
			return sweeps
		}
	}
	for _, method := range []int{jacobi, gaussSeidel} {
		if running[method] {
			for i := 0; i < n; i++ {
				x.Mark(i, method, "rejected")
			}
			t.Note(names[method] + " has not converged after " + strconv.Itoa(maxIterations) + " sweeps")
		}
	}
	return sweeps
}

// equationLine is the two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes.
func equationLine(row []float64, rhs float64, plane *algoviz.Plane) [][2]float64 {
	if math.Abs(row[1]) >= math.Abs(row[0]) {
		return [][2]float64{{plane.XMin(), (rhs - row[0]*plane.XMin()) / row[1]},
			{plane.XMax(), (rhs - row[0]*plane.XMax()) / row[1]}}
	}
	return [][2]float64{{(rhs - row[1]*plane.YMin()) / row[0], plane.YMin()},
		{(rhs - row[1]*plane.YMax()) / row[0], plane.YMax()}}
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	matrix := input.Get("matrix")
	n := input.Get("b").Len()
	a := make([][]float64, n)
	b := make([]float64, n)
	var rows, unknowns, rowLabels, colLabels []string
	for i := 0; i < n; i++ {
		a[i] = make([]float64, n)
		var augmented []string
		for j := 0; j < n; j++ {
			a[i][j] = matrix.At(i).At(j).Float()
			augmented = append(augmented, number(a[i][j]))
		}
		b[i] = input.Get("b").At(i).Float()
		augmented = append(augmented, number(b[i]))
		rows = append(rows, "["+strings.Join(augmented, ", ")+"]")
		unknowns = append(unknowns, "x"+strconv.Itoa(i+1))
		rowLabels = append(rowLabels, "\""+strconv.Itoa(i+1)+"\"")
		colLabels = append(colLabels, "\"x"+strconv.Itoa(i+1)+"\"")
	}
	colLabels = append(colLabels, "\"b\"")
	t.Grid("equations", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+"], \"row_labels\": ["+
		strings.Join(rowLabels, ", ")+"], \"col_labels\": ["+strings.Join(colLabels, ", ")+"]}"))
	x := t.Table("x", unknowns, names)
	chart := t.Plot("residual", names, "sweep", "largest residual")
	start := input.Get("start")
	var plane *algoviz.Plane
	if n == 2 && input.Has("plane") {
		t.Legend("frontier", "Jacobi")
		t.Legend("path", "Gauss-Seidel")
		plane = t.Plane("iterates", input.Get("plane"))
		for i := 0; i < n; i++ {
			plane.Path("equation "+strconv.Itoa(i+1), equationLine(a[i], b[i], plane), false, nil)
		}
		plane.Path("Jacobi", [][2]float64{{start.At(0).Float(), start.At(1).Float()}}, false, "frontier")
		plane.Path("Gauss-Seidel", [][2]float64{{start.At(0).Float(), start.At(1).Float()}}, false, "path")
	}
	for i := 0; i < n; i++ {
		for _, method := range []int{jacobi, gaussSeidel} {
			x.SetReal(i, method, start.At(i).Float())
		}
	}
	iterate(a, b, x, chart, plane, input.Get("tolerance").Float(), input.Get("max_iterations").Int(), t)
}
