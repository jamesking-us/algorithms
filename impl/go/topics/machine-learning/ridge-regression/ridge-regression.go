// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
package ridgeregression

import (
	"math"
	"strconv"

	"algoviz"
)

const samples = 41

// features returns 1, x, x², ..., x^degree: a polynomial in x is a linear model in these.
func features(x float64, degree int) []float64 {
	row := make([]float64, degree+1)
	row[0] = 1.0
	for d := 1; d <= degree; d++ {
		row[d] = row[d-1] * x
	}
	return row
}

// powerOfTen is 10^exponent by repeated multiplication or division, the same way in every language.
func powerOfTen(exponent int) float64 {
	value := 1.0
	for k := 0; k < exponent; k++ {
		value *= 10.0
	}
	for k := 0; k < -exponent; k++ {
		value /= 10.0
	}
	return value
}

// solve solves a·w = b by Gaussian elimination with partial pivoting. a and b are overwritten.
func solve(a [][]float64, b []float64) []float64 {
	n := len(b)
	for col := 0; col < n; col++ {
		pivot := col
		for r := col + 1; r < n; r++ {
			if math.Abs(a[r][col]) > math.Abs(a[pivot][col]) {
				pivot = r
			}
		}
		a[col], a[pivot] = a[pivot], a[col]
		b[col], b[pivot] = b[pivot], b[col]
		for r := col + 1; r < n; r++ {
			factor := a[r][col] / a[col][col]
			for c := col; c < n; c++ {
				a[r][c] -= factor * a[col][c]
			}
			b[r] -= factor * b[col]
		}
	}
	w := make([]float64, n)
	for r := n - 1; r >= 0; r-- {
		total := b[r]
		for c := r + 1; c < n; c++ {
			total -= a[r][c] * w[c]
		}
		w[r] = total / a[r][r]
	}
	return w
}

// fitRidge minimises ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
// I' is the identity with a 0 for the intercept: the intercept is not shrunk.
func fitRidge(rows [][]float64, ys []float64, penalty float64) []float64 {
	size := len(rows[0])
	a := make([][]float64, size)
	for j := range a {
		a[j] = make([]float64, size)
	}
	b := make([]float64, size)
	for j := 0; j < size; j++ {
		for k := 0; k < size; k++ {
			for i := range rows {
				a[j][k] += rows[i][j] * rows[i][k]
			}
		}
		for i := range rows {
			b[j] += rows[i][j] * ys[i]
		}
		if j > 0 {
			a[j][j] += penalty
		}
	}
	return solve(a, b)
}

// softThreshold moves value towards zero by amount, stopping at zero.
func softThreshold(value, amount float64) float64 {
	if value > amount {
		return value - amount
	}
	if value < -amount {
		return value + amount
	}
	return 0.0
}

// fitLasso minimises ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
// Each coordinate in turn is set to its best value with the others held fixed; for the
// penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
// is small. Sweeps stop when no coefficient moves by more than 1e-12.
func fitLasso(rows [][]float64, ys []float64, penalty float64, sweeps int) []float64 {
	size := len(rows[0])
	w := make([]float64, size)
	residuals := make([]float64, len(ys)) // what the current coefficients leave unexplained
	copy(residuals, ys)
	for sweep := 0; sweep < sweeps; sweep++ {
		largest := 0.0
		for j := 0; j < size; j++ {
			// rho: how well column j explains what the other coefficients leave over.
			rho := 0.0
			norm := 0.0
			for i := range rows {
				rho += rows[i][j] * (residuals[i] + rows[i][j]*w[j])
				norm += rows[i][j] * rows[i][j]
			}
			if norm == 0.0 {
				continue
			}
			var updated float64
			if j == 0 {
				updated = rho / norm
			} else {
				updated = softThreshold(rho, penalty) / norm
			}
			change := updated - w[j]
			for i := range rows {
				residuals[i] -= rows[i][j] * change
			}
			largest = max(largest, math.Abs(change))
			w[j] = updated
		}
		if largest < 1e-12 {
			break
		}
	}
	return w
}

// evaluate is the polynomial at x, by Horner's rule.
func evaluate(w []float64, x float64) float64 {
	value := 0.0
	for j := len(w) - 1; j >= 0; j-- {
		value = value*x + w[j]
	}
	return value
}

func curve(plane *algoviz.Plane, w []float64) [][2]float64 {
	var line [][2]float64
	for s := 0; s < samples; s++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(s)/float64(samples-1)
		line = append(line, [2]float64{x, evaluate(w, x)})
	}
	return line
}

// regularisedFits fits once for each penalty 10^e, from the smallest. Returns the coefficients of every fit.
func regularisedFits(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	xs, ys []float64, degree int, kind string, exponents []int, sweeps int) [][]float64 {
	rows := make([][]float64, len(xs))
	for i := range xs {
		rows[i] = features(xs[i], degree)
	}
	var fits [][]float64
	for f := range exponents {
		penalty := powerOfTen(exponents[f])
		t.Set("lambda", penalty)
		var w []float64
		if kind == "ridge" {
			w = fitRidge(rows, ys, penalty)
		} else {
			w = fitLasso(rows, ys, penalty, sweeps)
		}
		fits = append(fits, w)
		for j := 0; j <= degree; j++ {
			table.SetReal(f, j, w[j])
		}
		for j := 1; j <= degree; j++ {
			chart.Add("w"+strconv.Itoa(j), float64(exponents[f]), w[j])
		}
		plane.Path("fit", curve(plane, w), false, "path")
		err := 0.0
		for i := range xs {
			miss := ys[i] - evaluate(w, xs[i])
			err += miss * miss
		}
		t.Set("training error", err/float64(len(xs)))
	}
	return fits
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Fit")
	plane := t.Plane("data", input.Get("plane"))
	var xs, ys []float64
	for _, item := range input.Get("points").Items() {
		plane.Add(item.At(0).Float(), item.At(1).Float())
		xs = append(xs, item.At(0).Float())
		ys = append(ys, item.At(1).Float())
	}
	degree := input.Get("degree").Int()
	var exponents []int
	for _, e := range input.Get("exponents").Items() {
		exponents = append(exponents, e.Int())
	}
	rowLabels := []string{}
	for _, e := range exponents {
		rowLabels = append(rowLabels, "10^"+strconv.Itoa(e))
	}
	colLabels := []string{}
	for j := 0; j <= degree; j++ {
		colLabels = append(colLabels, "w"+strconv.Itoa(j))
	}
	table := t.Table("coefficients", rowLabels, colLabels)
	series := []string{}
	for j := 1; j <= degree; j++ {
		series = append(series, "w"+strconv.Itoa(j))
	}
	chart := t.Plot("shrinkage", series, "log10 lambda", "coefficient")
	kind := input.Get("kind").Str()
	t.Set("penalty", kind)
	regularisedFits(plane, table, chart, t, xs, ys, degree, kind, exponents, input.Get("sweeps").Int())
}
