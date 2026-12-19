// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
package crossvalidation

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// ridge is added to the diagonal so a fit with fewer points than coefficients still has one answer.
const ridge = 1e-6

// curvePoints: a fitted curve is drawn through this many points.
const curvePoints = 41

// solve is Gaussian elimination with partial pivoting (the first of equal pivots wins).
func solve(matrix [][]float64, right []float64) []float64 {
	n := len(right)
	a := make([][]float64, n)
	for r := 0; r < n; r++ {
		a[r] = make([]float64, n+1)
		copy(a[r], matrix[r][:n])
		a[r][n] = right[r]
	}
	for col := 0; col < n; col++ {
		pivot := col
		for r := col + 1; r < n; r++ {
			if math.Abs(a[r][col]) > math.Abs(a[pivot][col]) {
				pivot = r
			}
		}
		a[col], a[pivot] = a[pivot], a[col]
		for r := col + 1; r < n; r++ {
			factor := a[r][col] / a[col][col]
			for c := col; c <= n; c++ {
				a[r][c] -= factor * a[col][c]
			}
		}
	}
	solution := make([]float64, n)
	for r := n - 1; r >= 0; r-- {
		total := a[r][n]
		for c := r + 1; c < n; c++ {
			total -= a[r][c] * solution[c]
		}
		solution[r] = total / a[r][r]
	}
	return solution
}

// leastSquares gives the coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy.
func leastSquares(rows [][]float64, targets []float64) []float64 {
	size := len(rows[0])
	matrix := make([][]float64, size)
	for i := range matrix {
		matrix[i] = make([]float64, size)
	}
	right := make([]float64, size)
	for k, row := range rows {
		for i := 0; i < size; i++ {
			right[i] += row[i] * targets[k]
			for j := 0; j < size; j++ {
				matrix[i][j] += row[i] * row[j]
			}
		}
	}
	for i := 0; i < size; i++ {
		matrix[i][i] += ridge
	}
	return solve(matrix, right)
}

func powers(x float64, degree int) []float64 {
	row := make([]float64, degree+1)
	row[0] = 1.0
	for d := 1; d <= degree; d++ {
		row[d] = row[d-1] * x
	}
	return row
}

// evaluate uses Horner's rule.
func evaluate(coefficients []float64, x float64) float64 {
	total := 0.0
	for k := len(coefficients) - 1; k >= 0; k-- {
		total = total*x + coefficients[k]
	}
	return total
}

func squareError(coefficients, xs, ys []float64, members []int) float64 {
	total := 0.0
	for _, k := range members {
		miss := evaluate(coefficients, xs[k]) - ys[k]
		total += miss * miss
	}
	return total / float64(len(members))
}

func fit(xs, ys []float64, members []int, degree int) []float64 {
	var rows [][]float64
	var targets []float64
	for _, k := range members {
		rows = append(rows, powers(xs[k], degree))
		targets = append(targets, ys[k])
	}
	return leastSquares(rows, targets)
}

// deal shuffles the points, then deals them round the folds like cards: fold[k] is point k's fold.
func deal(prng *algoviz.Prng, count, folds int) []int {
	order := numbers(0, count)
	algoviz.Shuffle(prng, order)
	fold := make([]int, count)
	for position := 0; position < count; position++ {
		fold[order[position]] = position % folds
	}
	return fold
}

// curve is the fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture.
func curve(coefficients []float64, plane *algoviz.Plane) [][2]float64 {
	var line [][2]float64
	for s := 0; s < curvePoints; s++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(s)/float64(curvePoints-1)
		y := evaluate(coefficients, x)
		if y < plane.YMin() {
			y = plane.YMin()
		} else if y > plane.YMax() {
			y = plane.YMax()
		}
		line = append(line, [2]float64{x, y})
	}
	return line
}

func numbers(from, to int) []int {
	var out []int
	for k := from; k < to; k++ {
		out = append(out, k)
	}
	return out
}

func members(training, fold []int, f int, inside bool) []int {
	var out []int
	for _, k := range training {
		if (fold[k] == f) == inside {
			out = append(out, k)
		}
	}
	return out
}

func chooseDegree(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	count := input.Get("points").Int()
	testCount := input.Get("test").Int()
	noise := input.Get("noise").Float()
	xs := make([]float64, count+testCount)
	ys := make([]float64, count+testCount)
	for n := 0; n < count+testCount; n++ {
		x := prng.NextDouble()*2.0 - 1.0
		xs[n] = x
		wobble := prng.NextGaussian()
		ys[n] = fmath.Sin(3.0*x) + noise*wobble
	}
	training := numbers(0, count)
	test := numbers(count, count+testCount)
	folds := input.Get("folds").Int()
	repeats := input.Get("repeats").Int()
	degrees := input.Get("degrees").Int()
	detailed := repeats == 1 && folds <= 5
	t.Legend("active", "Held-out fold")
	t.Legend("done", "Chosen degree")
	t.Legend("target", "Lowest test error")

	plane := t.Plane("data", input.Get("plane"))
	dots := make([]int, count)
	for _, k := range training {
		dots[k] = plane.Add(xs[k], ys[k])
	}
	for _, k := range test {
		point := plane.AddPoint(xs[k], ys[k], nil, "diamond")
		plane.Mark(point, "visited")
	}
	var shuffles [][]int
	for r := 0; r < repeats; r++ {
		shuffles = append(shuffles, deal(prng, count, folds))
	}
	for _, k := range training {
		plane.Group(dots[k], shuffles[0][k])
	}
	var rowNames []string
	for d := 0; d <= degrees; d++ {
		rowNames = append(rowNames, "degree "+strconv.Itoa(d))
	}
	table := t.Table("errors", rowNames, []string{"training", "validation", "test"})
	names := []string{"training", "test"}
	for r := 0; r < repeats; r++ {
		if repeats > 1 {
			names = append(names, "validation "+strconv.Itoa(r+1))
		} else {
			names = append(names, "validation")
		}
	}
	chart := t.Plot("mean squared error", names, "degree", "mean squared error", algoviz.LogY())
	t.Set("folds", folds)

	validation := make([]float64, degrees+1)
	testErrors := make([]float64, degrees+1)
	for degree := 0; degree <= degrees; degree++ {
		everything := fit(xs, ys, training, degree)
		plane.Path("fit on all points", curve(everything, plane), false, "path")
		total := 0.0
		for r := 0; r < repeats; r++ {
			foldTotal := 0.0
			for f := 0; f < folds; f++ {
				held := members(training, shuffles[r], f, true)
				kept := members(training, shuffles[r], f, false)
				coefficients := fit(xs, ys, kept, degree)
				errorTerm := squareError(coefficients, xs, ys, held)
				foldTotal += errorTerm
				if detailed {
					var heldDots []int
					for _, k := range held {
						heldDots = append(heldDots, dots[k])
					}
					plane.MarkAll(heldDots, "active")
					plane.Path("fit without the fold", curve(coefficients, plane), false, "frontier")
					t.Set("fold error", errorTerm)
					plane.MarkAll(heldDots, "idle")
				}
			}
			chart.Add(names[2+r], float64(degree), foldTotal/float64(folds))
			total += foldTotal / float64(folds)
		}
		validation[degree] = total / float64(repeats)
		testErrors[degree] = squareError(everything, xs, ys, test)
		trainingError := squareError(everything, xs, ys, training)
		table.SetReal(degree, 0, trainingError)
		table.SetReal(degree, 1, validation[degree])
		table.SetReal(degree, 2, testErrors[degree])
		chart.Add("training", float64(degree), trainingError)
		chart.Add("test", float64(degree), testErrors[degree])
	}

	chosen := 0
	best := 0
	for degree := 1; degree <= degrees; degree++ {
		if validation[degree] < validation[chosen] {
			chosen = degree
		}
		if testErrors[degree] < testErrors[best] {
			best = degree
		}
	}
	table.Mark(chosen, 1, "done")
	table.Mark(best, 2, "target")
	plane.Path("fit on all points", curve(fit(xs, ys, training, chosen), plane), false, "path")
	t.Set("chosen degree", chosen)
	if chosen == best {
		t.Note("Cross-validation picks degree " + strconv.Itoa(chosen) + ", which is also the degree with the lowest error on the " +
			strconv.Itoa(len(test)) + " held-back points")
	} else {
		t.Note("Cross-validation picks degree " + strconv.Itoa(chosen) + "; on the " + strconv.Itoa(len(test)) + " held-back points degree " +
			strconv.Itoa(best) + " would have done best")
	}
	if folds == count {
		t.Note("Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the" +
			" pessimism of smaller training sets, and no shuffle can change it")
	} else if repeats > 1 {
		t.Note("With " + strconv.Itoa(folds) + " folds each model sees only " + strconv.Itoa(count-count/folds) + " of the " + strconv.Itoa(count) +
			" points, and each shuffle of the same points gives a different validation curve")
	}
}

// squareRoot is Newton's method for the square root: the same steps in every language.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	guess := 1.0
	if x > 1.0 {
		guess = x
	}
	for n := 0; n < 80; n++ {
		better := 0.5 * (guess + x/guess)
		if better >= guess {
			break
		}
		guess = better
	}
	return guess
}

// correlation is Pearson's correlation over the listed rows.
func correlation(xs, ys []float64, members []int) float64 {
	meanX := 0.0
	meanY := 0.0
	for _, k := range members {
		meanX += xs[k]
		meanY += ys[k]
	}
	meanX /= float64(len(members))
	meanY /= float64(len(members))
	cross := 0.0
	squareX := 0.0
	squareY := 0.0
	for _, k := range members {
		cross += (xs[k] - meanX) * (ys[k] - meanY)
		squareX += (xs[k] - meanX) * (xs[k] - meanX)
		squareY += (ys[k] - meanY) * (ys[k] - meanY)
	}
	spread := squareRoot(squareX * squareY)
	if spread > 0.0 {
		return cross / spread
	}
	return 0.0
}

// strongest picks the `count` features most correlated with the target over these rows (by size; the
// first on a tie). Each feature's correlation is written into the table and the chosen ones are marked.
func strongest(columns [][]float64, ys []float64, members []int, count int, table *algoviz.Grid,
	column int) []int {
	scores := make([]float64, len(columns))
	for j := range columns {
		r := correlation(columns[j], ys, members)
		table.SetReal(j, column, r)
		scores[j] = r * r
	}
	var chosen []int
	for n := 0; n < count; n++ {
		best := -1
		for j := range columns {
			if !slices.Contains(chosen, j) && (best < 0 || scores[j] > scores[best]) {
				best = j
			}
		}
		chosen = append(chosen, best)
		table.Mark(best, column, "target")
	}
	slices.Sort(chosen)
	return chosen
}

// regressionError fits y = w0 + Σ w_j·feature_j on fitRows by least squares and returns the mean squared error on testRows.
func regressionError(columns [][]float64, ys []float64, chosen, fitRows, testRows []int) float64 {
	var rows [][]float64
	var targets []float64
	for _, k := range fitRows {
		row := make([]float64, len(chosen)+1)
		row[0] = 1.0
		for c := range chosen {
			row[c+1] = columns[chosen[c]][k]
		}
		rows = append(rows, row)
		targets = append(targets, ys[k])
	}
	weights := leastSquares(rows, targets)
	total := 0.0
	for _, k := range testRows {
		guess := weights[0]
		for c := range chosen {
			guess += weights[c+1] * columns[chosen[c]][k]
		}
		total += (guess - ys[k]) * (guess - ys[k])
	}
	return total / float64(len(testRows))
}

// leak uses pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined.
func leak(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	count := input.Get("points").Int()
	total := count + input.Get("test").Int()
	width := input.Get("features").Int()
	columns := make([][]float64, width)
	for j := 0; j < width; j++ {
		columns[j] = make([]float64, total)
		for k := 0; k < total; k++ {
			columns[j][k] = prng.NextGaussian()
		}
	}
	ys := make([]float64, total)
	for k := 0; k < total; k++ {
		ys[k] = prng.NextGaussian()
	}
	training := numbers(0, count)
	test := numbers(count, total)
	folds := input.Get("folds").Int()
	selected := input.Get("select").Int()
	fold := deal(prng, count, folds)
	t.Legend("target", "Selected feature")
	t.Legend("rejected", "Optimistic estimate")

	var features []string
	for j := 0; j < width; j++ {
		features = append(features, "x"+strconv.Itoa(j+1))
	}
	subsets := []string{"all points"}
	for f := 0; f < folds; f++ {
		subsets = append(subsets, "without fold "+strconv.Itoa(f+1))
	}
	table := t.Table("correlation with y", features, subsets)
	estimates := t.Table("estimates", []string{"leaky CV", "honest CV", "new points", "guess the mean"},
		[]string{"mean squared error"})
	chart := t.Plot("error per fold", []string{"leaky", "honest"}, "fold", "mean squared error")
	t.Note(strconv.Itoa(width) + " features of pure noise and a target of pure noise: no model can beat guessing the mean on new points")

	// Leaky: choose the features with every point, then cross-validate only the fitting.
	leaked := strongest(columns, ys, training, selected, table, 0)
	t.Note("Choose the " + strconv.Itoa(selected) + " features most correlated with y over all " + strconv.Itoa(count) + " points, before any split")
	leakyTotal := 0.0
	honestTotal := 0.0
	for f := 0; f < folds; f++ {
		held := members(training, fold, f, true)
		kept := members(training, fold, f, false)
		leaky := regressionError(columns, ys, leaked, kept, held)
		chart.Add("leaky", float64(f+1), leaky)
		leakyTotal += leaky
		// Honest: the choice of features is part of the model, so it is made again without the held-out fold.
		own := strongest(columns, ys, kept, selected, table, f+1)
		honest := regressionError(columns, ys, own, kept, held)
		chart.Add("honest", float64(f+1), honest)
		honestTotal += honest
	}
	estimates.SetReal(0, 0, leakyTotal/float64(folds))
	estimates.SetReal(1, 0, honestTotal/float64(folds))
	estimates.SetReal(2, 0, regressionError(columns, ys, leaked, training, test))
	mean := 0.0
	for _, k := range training {
		mean += ys[k]
	}
	mean /= float64(count)
	guess := 0.0
	for _, k := range test {
		guess += (ys[k] - mean) * (ys[k] - mean)
	}
	estimates.SetReal(3, 0, guess/float64(len(test)))
	if leakyTotal < honestTotal {
		estimates.Mark(0, 0, "rejected")
		t.Note("The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so" +
			" they were never really held out")
	} else {
		t.Note("Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in" +
			" every draw")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Get("mode").Str() == "selection" {
		leak(input, t)
	} else {
		chooseDegree(input, t)
	}
}
